#include "./DiagnosticConsole.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "../AutoForward.h"
#include "../BusScope.h"
#include "../ScreenFactory.h"
#include "../globals.h"
#include "./HardwareDetectionConsole.h"
#include "./MainMenu.h"
#include "Model1LowLevel.h"

constexpr uint16_t SETTLE_DELAY = 10;
constexpr uint16_t CONFIRM_DELAY = 1;
constexpr uint16_t CONFIRM_LOOPS = 200;

// How long a line is driven for one sample of the stuck-low test. A healthy
// line follows the pin within nanoseconds; this is generous.
constexpr uint16_t DRIVE_PULSE_US = 5;

// One sample of a suspected fault on one line; true when the sample shows it.
typedef bool (*FaultSample)(uint8_t line);

// A stuck verdict needs every one of CONFIRM_LOOPS samples, taken
// CONFIRM_DELAY ms apart, to show the fault. One clean sample clears the line.
static bool confirmedByEverySample(FaultSample sample, uint8_t line) {
  for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
    delay(CONFIRM_DELAY);
    if (!sample(line)) {
      return false;
    }
  }
  return true;
}

// Stuck-low samples. The line is driven HIGH only for the few microseconds
// it takes to read it back, then released. A line that cannot be pulled HIGH
// is shorted to ground or held low by another driver, and holding the pin
// HIGH against that for the whole confirmation (about 210 ms per line, at
// every boot) would keep it at its short-circuit current. Pulsed, the pin is
// driven for about half a percent of the time and the verdict is the same.
// Level before direction, so the pin never drives its old latch value.
static bool dataLineLowWhenDriven(uint8_t line) {
  const uint8_t mask = (uint8_t)(1 << line);
  Model1LowLevel::writeDataBus(mask);
  Model1LowLevel::configWriteDataBus(mask);
  delayMicroseconds(DRIVE_PULSE_US);
  const bool low = (Model1LowLevel::readDataBus() & mask) == 0;
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
  return low;
}

static bool addressLineLowWhenDriven(uint8_t line) {
  const uint16_t mask = (uint16_t)(1UL << line);
  Model1LowLevel::writeAddressBus(mask);
  Model1LowLevel::configWriteAddressBus(mask);
  delayMicroseconds(DRIVE_PULSE_US);
  const bool low = (Model1LowLevel::readAddressBus() & mask) == 0;
  Model1LowLevel::configWriteAddressBus(0x0000);
  Model1LowLevel::writeAddressBus(0x0000);
  return low;
}

// A diagnostic needs three outcomes, not two. "The test could not reach a
// verdict" is different information from "the hardware is good", and
// collapsing the two is how a timed-out reset-button test used to render as
// an overall PASS.
enum class TestOutcome : uint8_t { PASS, FAIL, INCONCLUSIVE };

DiagnosticConsole::DiagnosticConsole(bool launchedFromMenu) : ConsoleScreen() {
  _launchedFromMenu = launchedFromMenu;
  _aborted = false;

  setTitleF(F("Diagnostic"));
  setConsoleBackground(0x0000);
  setTextColor(0xFFFF, 0x0000);
  setTextSize(2);

  clearButtonItems();
}

void DiagnosticConsole::loop() {
  ConsoleScreen::loop();
  autoForwardIfDue(_autoForward, *this);  // may delete this screen: keep it last
}

bool DiagnosticConsole::open() {
  // Call parent implementation
  bool result = ConsoleScreen::open();

  // Stop Model1 to allow low-level access
  enterLowLevelMode();

  return result;
}

void DiagnosticConsole::close() {
  // Turn off any indicator for now
  M1Shield.setLEDColor(COLOR_OFF);

  // Restart Model1 when leaving diagnostic screen (never begin(2): see
  // exitLowLevelMode()).
  exitLowLevelMode();

  // Call parent implementation
  ConsoleScreen::close();
}

// --- Bus verification result structs ---
struct DataBusVerificationResult {
  uint8_t stuckHigh;
  uint8_t stuckLow;
  bool hasIssues;
};
struct AddressBusVerificationResult {
  uint16_t stuckHigh;
  uint16_t stuckLow;
  bool hasIssues;
};

struct ControlBusVerificationResult {
  uint16_t stuckHigh;  // Control signals stuck high
  uint16_t stuckLow;   // Control signals stuck low
  bool hasIssues;
};

struct UnifiedCrosstalkResult {
  uint64_t crosstalkMatrix[36];  // Detailed mapping: crosstalkMatrix[source] = destination_mask
  bool hasIssues;

  // Signal mapping for interpretation:
  // Bits 0-7:   Data bus (D0-D7)
  // Bits 8-23:  Address bus (A0-A15)
  // Bits 24-35: Control signals (RAS, MUX, CAS, RD, WR, IN, OUT, SYS_RES, INT_ACK, INT, TEST, WAIT)
  // Bits 36-63: Reserved for future expansion
};

struct ResetButtonTestResult {
  bool buttonPressed;  // Whether the reset button was pressed during test
  bool signalActive;   // Whether RST signal went active-low when pressed
  bool testCompleted;  // Whether the test completed (not timed out)
  bool hasIssues;      // Overall test result (false = pass, true = fail/inconclusive)
};

static DataBusVerificationResult verifyDataBus() {
  uint8_t stuckHigh = 0;
  uint8_t stuckLow = 0;
  bool issuesFound = false;

  // Note: TEST signal (BUSREQ) should already be activated at top level

  // Stuck-high test: float the bus and look for lines that read high anyway.
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
  delay(SETTLE_DELAY);

  // Snapshot once. The confirmation loop below must not write back into the
  // sample this outer loop is iterating over, or every bit after the first
  // flagged one gets tested against confirmation read #200 instead.
  const uint8_t snapshot = Model1LowLevel::readDataBus();
  for (uint8_t i = 0; i < 8; i++) {
    if ((snapshot & (1 << i)) > 0) {
      uint16_t bitIssue = 0;
      for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
        delay(CONFIRM_DELAY);
        if ((Model1LowLevel::readDataBus() & (1 << i)) > 0)
          bitIssue++;
      }
      if (bitIssue >= CONFIRM_LOOPS) {
        issuesFound = true;
        bitSet(stuckHigh, i);
      }
    }
  }

  // Stuck-low test: this used to write 0xFF with the port still configured
  // as input, which only enabled pull-ups - a pull-up test, not a drive
  // test - and had no confirmation loop, so one noisy sample on a floating
  // input reported a stuck bit.
  //
  // Drive ONE line at a time. Driving all eight into a line shorted to
  // ground would sink ~40mA per pin, ~320mA total, outside the ATmega2560
  // absolute maximum. Each sample is a short pulse that releases the line
  // again; see dataLineLowWhenDriven().
  for (uint8_t i = 0; i < 8; i++) {
    if (dataLineLowWhenDriven(i) && confirmedByEverySample(dataLineLowWhenDriven, i)) {
      issuesFound = true;
      bitSet(stuckLow, i);
    }
  }

  // Clean up
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
  delay(SETTLE_DELAY);

  DataBusVerificationResult result;
  result.stuckLow = stuckLow;
  result.stuckHigh = stuckHigh;
  result.hasIssues = issuesFound;
  return result;
}

static AddressBusVerificationResult verifyAddressBus() {
  uint16_t stuckHigh = 0;
  uint16_t stuckLow = 0;
  bool issuesFound = false;

  // Note: TEST signal (BUSREQ) should already be activated at top level

  // Stuck-high test: float the bus and look for lines that read high anyway.
  Model1LowLevel::configWriteAddressBus(0x0000);
  Model1LowLevel::writeAddressBus(0x0000);
  delay(SETTLE_DELAY);

  // Snapshot once - see the note in verifyDataBus().
  const uint16_t snapshot = Model1LowLevel::readAddressBus();
  for (uint16_t i = 0; i < 16; i++) {
    const uint16_t mask = (uint16_t)(1UL << i);
    if ((snapshot & mask) > 0) {
      uint16_t bitIssue = 0;
      for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
        delay(CONFIRM_DELAY);
        if ((Model1LowLevel::readAddressBus() & mask) > 0)
          bitIssue++;
      }
      if (bitIssue >= CONFIRM_LOOPS) {
        issuesFound = true;
        bitSet(stuckHigh, i);
      }
    }
  }

  // Stuck-low test - drive ONE line at a time. See verifyDataBus() for why:
  // driving all sixteen into a short would be ~640mA.
  for (uint8_t i = 0; i < 16; i++) {
    if (addressLineLowWhenDriven(i) && confirmedByEverySample(addressLineLowWhenDriven, i)) {
      issuesFound = true;
      bitSet(stuckLow, i);
    }
  }

  // Clean up
  Model1LowLevel::configWriteAddressBus(0x0000);
  Model1LowLevel::writeAddressBus(0x0000);
  delay(SETTLE_DELAY);

  AddressBusVerificationResult result;
  result.stuckLow = stuckLow;
  result.stuckHigh = stuckHigh;
  result.hasIssues = issuesFound;
  return result;
}

static UnifiedCrosstalkResult verifyUnifiedCrosstalk() {
  UnifiedCrosstalkResult result = {0};
  // Initialize the crosstalk matrix
  for (int i = 0; i < 36; i++) {
    result.crosstalkMatrix[i] = 0;
  }
  bool issuesFound = false;

  // Signal bit positions in the 64-bit unified space
  const uint8_t DATA_BASE = 0;   // Data bus: bits 0-7
  const uint8_t ADDR_BASE = 8;   // Address bus: bits 8-23
  const uint8_t CTRL_BASE = 24;  // Control signals: bits 24-35

  // Note: TEST signal (BUSREQ) should already be activated at top level

  // Helper function to read all signals into a 64-bit value
  auto readAllSignals = []() -> uint64_t {
    uint64_t signals = 0;

    // Read data bus (bits 0-7)
    uint8_t dataValue = Model1LowLevel::readDataBus();
    signals |= (uint64_t)dataValue;

    // Read address bus (bits 8-23)
    uint16_t addrValue = Model1LowLevel::readAddressBus();
    signals |= ((uint64_t)addrValue << ADDR_BASE);

    // Read control signals (bits 24-35)
    uint16_t controlValue = 0;
    if (Model1LowLevel::readRAS())
      bitSet(controlValue, 0);  // RAS
    if (Model1LowLevel::readMUX())
      bitSet(controlValue, 1);  // MUX
    if (Model1LowLevel::readCAS())
      bitSet(controlValue, 2);  // CAS
    if (Model1LowLevel::readRD())
      bitSet(controlValue, 3);  // RD
    if (Model1LowLevel::readWR())
      bitSet(controlValue, 4);  // WR
    if (Model1LowLevel::readIN())
      bitSet(controlValue, 5);  // IN
    if (Model1LowLevel::readOUT())
      bitSet(controlValue, 6);  // OUT
    if (Model1LowLevel::readSYS_RES())
      bitSet(controlValue, 7);  // SYS_RES (read-only)
    if (Model1LowLevel::readINT_ACK())
      bitSet(controlValue, 8);  // INT_ACK (read-only)
    if (Model1LowLevel::readINT())
      bitSet(controlValue, 9);  // INT (write-only, but can read when set to input)
    if (Model1LowLevel::readTEST())
      bitSet(controlValue, 10);  // TEST (we know this is active)
    if (Model1LowLevel::readWAIT())
      bitSet(controlValue, 11);  // WAIT (write-only, but can read when set to input)
    signals |= ((uint64_t)controlValue << CTRL_BASE);

    return signals;
  };

  // Helper function to set a signal by bit position
  auto setSignal = [](uint8_t bitPos, bool value) {
    if (bitPos < DATA_BASE + 8) {
      // Data bus signal (read/write)
      uint8_t dataBit = bitPos - DATA_BASE;
      uint8_t currentConfig = 0;
      bitSet(currentConfig, dataBit);
      Model1LowLevel::configWriteDataBus(currentConfig);
      Model1LowLevel::writeDataBus(value ? ~currentConfig
                                         : currentConfig);  // Active low for testing
    } else if (bitPos < ADDR_BASE + 16) {
      // Address bus signal (read/write)
      uint8_t addrBit = bitPos - ADDR_BASE;
      uint16_t currentConfig = 0;
      bitSet(currentConfig, addrBit);
      Model1LowLevel::configWriteAddressBus(currentConfig);
      Model1LowLevel::writeAddressBus(value ? ~currentConfig
                                            : currentConfig);  // Active low for testing
    } else if (bitPos < CTRL_BASE + 12) {
      // Control signals
      uint8_t ctrlBit = bitPos - CTRL_BASE;
      switch (ctrlBit) {
        case 0:  // RAS (active low, read/write)
          Model1LowLevel::configWriteRAS(OUTPUT);
          Model1LowLevel::writeRAS(value ? LOW : HIGH);
          break;
        case 1:  // MUX (active low, read/write)
          Model1LowLevel::configWriteMUX(OUTPUT);
          Model1LowLevel::writeMUX(value ? LOW : HIGH);
          break;
        case 2:  // CAS (active low, read/write)
          Model1LowLevel::configWriteCAS(OUTPUT);
          Model1LowLevel::writeCAS(value ? LOW : HIGH);
          break;
        case 3:  // RD (active low, read/write)
          Model1LowLevel::configWriteRD(OUTPUT);
          Model1LowLevel::writeRD(value ? LOW : HIGH);
          break;
        case 4:  // WR (active low, read/write)
          Model1LowLevel::configWriteWR(OUTPUT);
          Model1LowLevel::writeWR(value ? LOW : HIGH);
          break;
        case 5:  // IN (active low, read/write)
          Model1LowLevel::configWriteIN(OUTPUT);
          Model1LowLevel::writeIN(value ? LOW : HIGH);
          break;
        case 6:  // OUT (active low, read/write)
          Model1LowLevel::configWriteOUT(OUTPUT);
          Model1LowLevel::writeOUT(value ? LOW : HIGH);
          break;
        case 9:  // INT (active low, write-only, but can test as input)
          Model1LowLevel::configWriteINT(OUTPUT);
          Model1LowLevel::writeINT(value ? LOW : HIGH);
          break;
        case 11:  // WAIT (active low, write-only, but can test as input)
          Model1LowLevel::configWriteWAIT(OUTPUT);
          Model1LowLevel::writeWAIT(value ? LOW : HIGH);
          break;
          // Skip SYS_RES (7) and INT_ACK (8) as they are read-only
          // Skip TEST (10) as we need it active for testing
      }
    }
  };

  // Helper function to reset a signal
  auto resetSignal = [](uint8_t bitPos) {
    if (bitPos < DATA_BASE + 8) {
      // Data bus - reset to tristate
      Model1LowLevel::configWriteDataBus(0x00);
      Model1LowLevel::writeDataBus(0x00);
    } else if (bitPos < ADDR_BASE + 16) {
      // Address bus - reset to tristate
      Model1LowLevel::configWriteAddressBus(0x0000);
      Model1LowLevel::writeAddressBus(0x0000);
    } else if (bitPos < CTRL_BASE + 12) {
      // Control signals - reset to inactive state
      uint8_t ctrlBit = bitPos - CTRL_BASE;
      switch (ctrlBit) {
        case 0:  // RAS
          Model1LowLevel::configWriteRAS(INPUT);
          Model1LowLevel::writeRAS(LOW);
          break;
        case 1:  // MUX
          Model1LowLevel::configWriteMUX(INPUT);
          Model1LowLevel::writeMUX(LOW);
          break;
        case 2:  // CAS
          Model1LowLevel::configWriteCAS(INPUT);
          Model1LowLevel::writeCAS(LOW);
          break;
        case 3:  // RD
          Model1LowLevel::configWriteRD(INPUT);
          Model1LowLevel::writeRD(LOW);
          break;
        case 4:  // WR
          Model1LowLevel::configWriteWR(INPUT);
          Model1LowLevel::writeWR(LOW);
          break;
        case 5:  // IN
          Model1LowLevel::configWriteIN(INPUT);
          Model1LowLevel::writeIN(LOW);
          break;
        case 6:  // OUT
          Model1LowLevel::configWriteOUT(INPUT);
          Model1LowLevel::writeOUT(LOW);
          break;
        case 9:  // INT
          Model1LowLevel::configWriteINT(INPUT);
          Model1LowLevel::writeINT(LOW);
          break;
        case 11:  // WAIT
          Model1LowLevel::configWriteWAIT(INPUT);
          Model1LowLevel::writeWAIT(LOW);
          break;
      }
    }
  };

  // Initialize all signals to known state
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
  Model1LowLevel::configWriteAddressBus(0x0000);
  Model1LowLevel::writeAddressBus(0x0000);

  // Set control signals to inactive state (INPUT mode, no pull-ups)
  Model1LowLevel::configWriteRAS(INPUT);
  Model1LowLevel::writeRAS(LOW);
  Model1LowLevel::configWriteMUX(INPUT);
  Model1LowLevel::writeMUX(LOW);
  Model1LowLevel::configWriteCAS(INPUT);
  Model1LowLevel::writeCAS(LOW);
  Model1LowLevel::configWriteRD(INPUT);
  Model1LowLevel::writeRD(LOW);
  Model1LowLevel::configWriteWR(INPUT);
  Model1LowLevel::writeWR(LOW);
  Model1LowLevel::configWriteIN(INPUT);
  Model1LowLevel::writeIN(LOW);
  Model1LowLevel::configWriteOUT(INPUT);
  Model1LowLevel::writeOUT(LOW);
  Model1LowLevel::configWriteINT(INPUT);
  Model1LowLevel::writeINT(LOW);
  Model1LowLevel::configWriteWAIT(INPUT);
  Model1LowLevel::writeWAIT(LOW);

  delay(SETTLE_DELAY);

  uint64_t baselineSignals = readAllSignals();

  // Test each signal as a potential crosstalk source
  for (uint8_t sourcePos = 0; sourcePos < 36; sourcePos++) {
    // Skip signals that cannot be tested as sources
    uint8_t ctrlBit = sourcePos - CTRL_BASE;
    if (sourcePos >= CTRL_BASE) {
      // Skip read-only signals and TEST signal
      if (ctrlBit == 7 || ctrlBit == 8 || ctrlBit == 10)
        continue;  // SYS_RES, INT_ACK, TEST
    }

    // Set the source signal
    setSignal(sourcePos, true);
    delay(SETTLE_DELAY);

    // Read all signals and check for unexpected changes
    uint64_t currentSignals = readAllSignals();
    uint64_t expectedMask = (1ULL << sourcePos);
    uint64_t unexpectedChanges = (currentSignals ^ baselineSignals) & ~expectedMask;

    if (unexpectedChanges != 0) {
      // Confirm the crosstalk with multiple readings
      uint16_t confirmedIssues = 0;
      for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
        delay(CONFIRM_DELAY);
        uint64_t confirmSignals = readAllSignals();
        uint64_t confirmChanges = (confirmSignals ^ baselineSignals) & ~expectedMask;
        if (confirmChanges != 0)
          confirmedIssues++;
      }

      if (confirmedIssues >= (CONFIRM_LOOPS * 0.8)) {
        issuesFound = true;
        // Store detailed source-to-destination mapping
        result.crosstalkMatrix[sourcePos] = unexpectedChanges;
      }
    }

    // Reset signal
    resetSignal(sourcePos);
    delay(SETTLE_DELAY);
  }

  // Clean up - reset all signals to safe state
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
  Model1LowLevel::configWriteAddressBus(0x0000);
  Model1LowLevel::writeAddressBus(0x0000);

  // Reset control signals to safe input state
  Model1LowLevel::configWriteRAS(INPUT);
  Model1LowLevel::writeRAS(LOW);
  Model1LowLevel::configWriteMUX(INPUT);
  Model1LowLevel::writeMUX(LOW);
  Model1LowLevel::configWriteCAS(INPUT);
  Model1LowLevel::writeCAS(LOW);
  Model1LowLevel::configWriteRD(INPUT);
  Model1LowLevel::writeRD(LOW);
  Model1LowLevel::configWriteWR(INPUT);
  Model1LowLevel::writeWR(LOW);
  Model1LowLevel::configWriteIN(INPUT);
  Model1LowLevel::writeIN(LOW);
  Model1LowLevel::configWriteOUT(INPUT);
  Model1LowLevel::writeOUT(LOW);
  Model1LowLevel::configWriteINT(INPUT);
  Model1LowLevel::writeINT(LOW);
  Model1LowLevel::configWriteWAIT(INPUT);
  Model1LowLevel::writeWAIT(LOW);

  delay(SETTLE_DELAY);

  result.hasIssues = issuesFound;
  return result;
}

static ControlBusVerificationResult verifyControlBus() {
  const int INDEX_RAS = 0;
  const int INDEX_MUX = 1;
  const int INDEX_CAS = 2;
  const int INDEX_RD = 3;
  const int INDEX_WR = 4;
  const int INDEX_IN = 5;
  const int INDEX_OUT = 6;
  // INDEX_SYS_RES = 7;     // Read-only signal, not tested for stuck conditions
  // INDEX_INT_ACK = 8;     // Read-only signal, not tested for stuck conditions
  const int INDEX_INT = 9;
  const int INDEX_TEST = 10;
  const int INDEX_WAIT = 11;

  uint16_t bitIssues[2] = {0};  // 0=stuck low, 1=stuck high
  bool issuesFound = false;

  // Note: TEST signal (BUSREQ) should already be activated at top level
  // Verify TEST signal is active as expected
  if (Model1LowLevel::readTEST() != LOW) {
    // TEST is not active as expected - this is a problem
    bitSet(bitIssues[1], INDEX_TEST);  // TEST not properly activated
    issuesFound = true;
  }

  // ========== Verify write-only output signals (INT, WAIT) ==========
  // Test by briefly setting them as inputs to check behavior

  // Test INT signal. Direction before level: written the other way round,
  // a pin still driving HIGH would pull the line LOW for a moment, which is
  // an interrupt request to the Z80.
  Model1LowLevel::configWriteINT(INPUT);
  Model1LowLevel::writeINT(LOW);
  delay(SETTLE_DELAY);
  if (Model1LowLevel::readINT() == LOW) {
    bitSet(bitIssues[0], INDEX_INT);  // INT stuck low
    issuesFound = true;
  }

  // Test WAIT signal
  Model1LowLevel::configWriteWAIT(INPUT);
  Model1LowLevel::writeWAIT(LOW);
  delay(SETTLE_DELAY);
  if (Model1LowLevel::readWAIT() == LOW) {
    bitSet(bitIssues[0], INDEX_WAIT);  // WAIT stuck low
    issuesFound = true;
  }

  // ========== Verify read-only input signals (SYS_RES, INT_ACK) ==========
  // These should normally be inactive (HIGH) - if they're stuck LOW, it's an issue
  if (Model1LowLevel::readSYS_RES() == LOW) {
    // Note: SYS_RES should normally be inactive, but if constantly active, it's unusual
    // We'll mark this as potentially problematic but it might be normal depending on CPU state
  }
  if (Model1LowLevel::readINT_ACK() == LOW) {
    // Similar to SYS_RES - normally inactive
  }

  // ========== Verify read/write control signals for stuck-high conditions ==========

  // Set all read/write control signals to input mode with no pull-ups
  Model1LowLevel::configWriteRAS(INPUT);
  Model1LowLevel::writeRAS(LOW);
  Model1LowLevel::configWriteMUX(INPUT);
  Model1LowLevel::writeMUX(LOW);
  Model1LowLevel::configWriteCAS(INPUT);
  Model1LowLevel::writeCAS(LOW);
  Model1LowLevel::configWriteRD(INPUT);
  Model1LowLevel::writeRD(LOW);
  Model1LowLevel::configWriteWR(INPUT);
  Model1LowLevel::writeWR(LOW);
  Model1LowLevel::configWriteIN(INPUT);
  Model1LowLevel::writeIN(LOW);
  Model1LowLevel::configWriteOUT(INPUT);
  Model1LowLevel::writeOUT(LOW);

  delay(SETTLE_DELAY);

  // Test for stuck-high conditions
  if (Model1LowLevel::readRAS() == HIGH) {
    uint16_t bitIssue = 0;
    for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
      delay(CONFIRM_DELAY);
      if (Model1LowLevel::readRAS() == HIGH)
        bitIssue++;
    }
    if (bitIssue >= CONFIRM_LOOPS) {
      issuesFound = true;
      bitSet(bitIssues[1], INDEX_RAS);  // RAS stuck high
    }
  }

  if (Model1LowLevel::readMUX() == HIGH) {
    uint16_t bitIssue = 0;
    for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
      delay(CONFIRM_DELAY);
      if (Model1LowLevel::readMUX() == HIGH)
        bitIssue++;
    }
    if (bitIssue >= CONFIRM_LOOPS) {
      issuesFound = true;
      bitSet(bitIssues[1], INDEX_MUX);  // MUX stuck high
    }
  }

  if (Model1LowLevel::readCAS() == HIGH) {
    uint16_t bitIssue = 0;
    for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
      delay(CONFIRM_DELAY);
      if (Model1LowLevel::readCAS() == HIGH)
        bitIssue++;
    }
    if (bitIssue >= CONFIRM_LOOPS) {
      issuesFound = true;
      bitSet(bitIssues[1], INDEX_CAS);  // CAS stuck high
    }
  }

  // Test other read/write control signals similarly
  if (Model1LowLevel::readRD() == HIGH) {
    issuesFound = true;
    bitSet(bitIssues[1], INDEX_RD);  // RD stuck high
  }
  if (Model1LowLevel::readWR() == HIGH) {
    issuesFound = true;
    bitSet(bitIssues[1], INDEX_WR);  // WR stuck high
  }
  if (Model1LowLevel::readIN() == HIGH) {
    issuesFound = true;
    bitSet(bitIssues[1], INDEX_IN);  // IN stuck high
  }
  if (Model1LowLevel::readOUT() == HIGH) {
    issuesFound = true;
    bitSet(bitIssues[1], INDEX_OUT);  // OUT stuck high
  }

  // ========== Test for stuck-low conditions ==========
  // Set signals as pull-ups to test for stuck-low
  Model1LowLevel::writeRAS(HIGH);
  Model1LowLevel::writeMUX(HIGH);
  Model1LowLevel::writeCAS(HIGH);
  Model1LowLevel::writeRD(HIGH);
  Model1LowLevel::writeWR(HIGH);
  Model1LowLevel::writeIN(HIGH);
  Model1LowLevel::writeOUT(HIGH);

  delay(SETTLE_DELAY);

  // Check if any are stuck low
  if (Model1LowLevel::readRAS() == LOW) {
    issuesFound = true;
    bitSet(bitIssues[0], INDEX_RAS);  // RAS stuck low
  }
  if (Model1LowLevel::readMUX() == LOW) {
    issuesFound = true;
    bitSet(bitIssues[0], INDEX_MUX);  // MUX stuck low
  }
  if (Model1LowLevel::readCAS() == LOW) {
    issuesFound = true;
    bitSet(bitIssues[0], INDEX_CAS);  // CAS stuck low
  }
  if (Model1LowLevel::readRD() == LOW) {
    issuesFound = true;
    bitSet(bitIssues[0], INDEX_RD);  // RD stuck low
  }
  if (Model1LowLevel::readWR() == LOW) {
    issuesFound = true;
    bitSet(bitIssues[0], INDEX_WR);  // WR stuck low
  }
  if (Model1LowLevel::readIN() == LOW) {
    issuesFound = true;
    bitSet(bitIssues[0], INDEX_IN);  // IN stuck low
  }
  if (Model1LowLevel::readOUT() == LOW) {
    issuesFound = true;
    bitSet(bitIssues[0], INDEX_OUT);  // OUT stuck low
  }

  // ========== Clean up ==========
  // Reset all control signals to safe state
  Model1LowLevel::configWriteRAS(INPUT);
  Model1LowLevel::writeRAS(LOW);
  Model1LowLevel::configWriteMUX(INPUT);
  Model1LowLevel::writeMUX(LOW);
  Model1LowLevel::configWriteCAS(INPUT);
  Model1LowLevel::writeCAS(LOW);
  Model1LowLevel::configWriteRD(INPUT);
  Model1LowLevel::writeRD(LOW);
  Model1LowLevel::configWriteWR(INPUT);
  Model1LowLevel::writeWR(LOW);
  Model1LowLevel::configWriteIN(INPUT);
  Model1LowLevel::writeIN(LOW);
  Model1LowLevel::configWriteOUT(INPUT);
  Model1LowLevel::writeOUT(LOW);
  Model1LowLevel::configWriteINT(INPUT);
  Model1LowLevel::writeINT(LOW);
  Model1LowLevel::configWriteWAIT(INPUT);
  Model1LowLevel::writeWAIT(LOW);

  delay(SETTLE_DELAY);

  ControlBusVerificationResult result;
  result.stuckLow = bitIssues[0];
  result.stuckHigh = bitIssues[1];
  result.hasIssues = issuesFound;
  return result;
}

ResetButtonTestResult DiagnosticConsole::verifyResetButton() {
  ResetButtonTestResult result;
  result.buttonPressed = false;
  result.signalActive = false;
  result.testCompleted = false;
  result.hasIssues = false;  // Default to inconclusive

  // SYS_RES is read-only, so we just monitor it
  delay(SETTLE_DELAY);

  // Check initial state - SYS_RES should be inactive (HIGH) normally
  bool initialState = Model1LowLevel::readSYS_RES();
  if (initialState == LOW) {
    // SYS_RES is already active - give user time to release button
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println();
    println(F("SYS_RES signal already active!"));
    println(F("Please release the reset button..."));
    println();

    // Wait up to 5 seconds for user to release button
    unsigned long releaseStartTime = millis();
    bool buttonReleased = false;

    while ((millis() - releaseStartTime) < 5000) {  // 5 second timeout
      if (Model1LowLevel::readSYS_RES() == HIGH) {
        setTextColor(0x07E0, 0x0000);  // Green
        println(F("Reset button released. Continuing..."));
        buttonReleased = true;
        initialState = HIGH;  // OK, continue with test
        break;
      }

      delay(100);  // Small delay to avoid excessive polling
    }

    if (!buttonReleased) {
      // Signal stuck low after 5 seconds - this is the failure case
      setTextColor(0xF800, 0x0000);  // Red
      println(F("ERROR: SYS_RES signal stuck LOW!"));
      println(F("Reset signal is permanently active."));
      println(F("Check hardware connections."));
      result.hasIssues = true;
      result.testCompleted = false;
      result.buttonPressed = false;
      result.signalActive = false;
      return result;
    }

    println();  // Add some spacing before continuing
  }

  // Prompt user to press reset button
  setTextColor(0x07FF, 0x0000);  // Cyan
  println();
  println(F("Please press and hold the RESET"));
  println(F("button on the TRS-80 Model 1..."));
  println();
  setTextColor(0xFFE0, 0x0000);  // Yellow
  println(F("Waiting for reset button press"));
  
  // Use notification instead of manual println for timeout message
  notifyF(F("timeout in 5 seconds"), 5000);

  // Wait up to 5 seconds for button press
  unsigned long startTime = millis();
  bool buttonDetected = false;

  while ((millis() - startTime) < 5000) {  // 5 second timeout
    bool currentState = Model1LowLevel::readSYS_RES();

    if (currentState == LOW && initialState == HIGH) {
      // SYS_RES signal went from HIGH to LOW - button was pressed!
      buttonDetected = true;

      setTextColor(0x07E0, 0x0000);  // Green
      print(F("Reset button detected!"));
      println();

      // Wait a moment to confirm the signal stays low
      delay(100);
      if (Model1LowLevel::readSYS_RES() == LOW) {
        result.signalActive = true;
      }

      // Ask user to release button
      setTextColor(0x07FF, 0x0000);  // Cyan
      println(F("Please release the reset button..."));

      // Wait for button release (signal goes back HIGH)
      unsigned long releaseStartTime = millis();
      bool released = false;
      while ((millis() - releaseStartTime) < 5000) {  // 5 second timeout for release
        if (Model1LowLevel::readSYS_RES() == HIGH) {
          setTextColor(0x07E0, 0x0000);  // Green
          println(F("Reset button released."));
          released = true;
          break;
        }
        delay(50);
      }

      if (released) {
        result.testCompleted = true;
        result.hasIssues = false;  // Test passed!
      } else if (result.signalActive) {
        // The press was seen and SYS_RES stayed asserted, but the button was
        // never released. That is a stuck button or a stuck signal - a real
        // hardware issue, not the "operator did nothing" case. This used to
        // fall through with testCompleted false and hasIssues false, which is
        // indistinguishable from no press at all.
        setTextColor(0xF800, 0x0000);  // Red
        println(F("ERROR: Reset button never released."));
        println(F("Button or SYS_RES may be stuck."));
        result.hasIssues = true;
      }
      break;
    }

    delay(100);  // Small delay to avoid excessive polling
  }

  if (!buttonDetected) {
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println();
    println(F("Timeout - no reset button press"));
    println(F("detected within 5 seconds."));
    result.testCompleted = false;  // Timed out
    result.hasIssues = false;      // Not a hardware issue, just inconclusive
  }

  result.buttonPressed = buttonDetected;
  return result;
}

void DiagnosticConsole::_executeOnce() {
  cls();
  setTextSize(1);
  setTextColor(0xFFFF, 0x0000);  // White
  println(F("Running bus verification..."));
  println(F("This may take a moment..."));
  println();

  setProgressValue(0);
  M1Shield.setLEDColor(COLOR_BLUE);  // Indicate test starting

  // ========== COMPREHENSIVE TEST SIGNAL VERIFICATION ==========
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Checking TEST signal state..."));

  // First, check if TEST signal is already active (it shouldn't be)
  Model1LowLevel::configWriteTEST(INPUT);
  Model1LowLevel::writeTEST(LOW);  // No pull-up
  delay(SETTLE_DELAY);

  // Confirm across many samples rather than deciding on one read. This is a
  // floating input when no Model I is attached, so a single sample makes the
  // outcome a coin toss.
  uint16_t testActiveConfirms = 0;
  for (uint16_t i = 0; i < CONFIRM_LOOPS; i++) {
    delay(CONFIRM_DELAY);
    if (Model1LowLevel::readTEST() == LOW)
      testActiveConfirms++;
  }

  if (testActiveConfirms >= CONFIRM_LOOPS) {
    M1Shield.setLEDColor(COLOR_RED);  // Critical failure
    setTextColor(0xF800, 0x0000);     // Red
    println(F(" FAILED"));
    println(F("ERROR: TEST signal already"));
    println(F("active! Cannot proceed with"));
    println(F("bus testing. The TEST signal"));
    println(F("should be inactive (HIGH) when"));
    println(F("not in use. This indicates a"));
    println(F("hardware fault or another"));
    println(F("process controlling the bus."));
    println();
    setTextColor(0xFFFF, 0x0000);  // White
    println(F("Possible causes:"));
    println(F("- Short circuit on TEST line"));
    println(F("- Z80 BUSREQ stuck active"));
    println(F("- Hardware fault"));
    println(F("- Another test in progress"));
    println();
    setTextColor(0xF800, 0x0000);  // Red
    println(F("*** BUS TESTS ABORTED ***"));
    println(F("Fix hardware before retrying"));
    println();
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println(F("Press any key to continue"));

    // Return instead of spinning in `while (true)`. That loop never called
    // M1Shield.loop(), so buttons were dead and only a power cycle got out of
    // it - and it was reachable with no user action at all, because
    // WelcomeConsole auto-forwards into this screen after 5 seconds.
    //
    // No auto-forward from here: it would show the error for five seconds
    // and then advance into HardwareDetectionConsole, which asserts TEST on
    // hardware that has just failed the TEST check. The timer is only armed
    // at the end of a completed run; cancelling states the intent.
    _autoForward.cancel();
    _aborted = true;
    M1Shield.setLEDColor(COLOR_RED);
    Model1LowLevel::configWriteTEST(INPUT);  // Leave TEST released
    return;
  }
  println(F(" OK (inactive)"));
  setProgressValue(2);

  // Now try to activate TEST signal
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Activating TEST signal..."));
  Model1LowLevel::configWriteTEST(OUTPUT);
  Model1LowLevel::writeTEST(LOW);  // Activate TEST signal (active low - BUSREQ)
  delay(SETTLE_DELAY);

  // Verify TEST signal activation with multiple confirmations
  bool testActivated = false;
  uint16_t activationConfirms = 0;
  for (uint16_t i = 0; i < CONFIRM_LOOPS; i++) {
    delay(CONFIRM_DELAY);
    if (Model1LowLevel::readTEST() == LOW) {
      activationConfirms++;
    }
  }

  if (activationConfirms >= (CONFIRM_LOOPS * 0.9)) {
    testActivated = true;
  }

  if (!testActivated) {
    M1Shield.setLEDColor(COLOR_RED);  // Critical failure
    setTextColor(0xF800, 0x0000);     // Red
    println(F(" FAILED"));
    println(F("ERROR: Cannot activate TEST"));
    println(F("signal (BUSREQ). Bus access"));
    println(F("not available. TEST signal"));
    println(F("is not responding to control"));
    println(F("commands."));
    println();
    setTextColor(0xFFFF, 0x0000);  // White
    println(F("Possible causes:"));
    println(F("- Disconnected TEST line"));
    println(F("- Z80 BUSREQ not connected"));
    println(F("- GPIO pin fault"));
    println(F("- Hardware damage"));
    println();
    setTextColor(0xF800, 0x0000);  // Red
    println(F("*** BUS TESTS ABORTED ***"));
    println(F("Fix hardware before retrying"));
    println();
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println(F("Press any key to continue"));

    // See the note on the previous abort path. This one additionally has to
    // release TEST: it is reached with the pin driven LOW (BUSREQ asserted),
    // so spinning here held the Z80 off its own bus indefinitely.
    _autoForward.cancel();
    _aborted = true;
    M1Shield.setLEDColor(COLOR_RED);
    Model1LowLevel::writeTEST(HIGH);
    Model1LowLevel::configWriteTEST(INPUT);
    return;
  }
  println(F(" OK (active)"));
  setProgressValue(5);
  M1Shield.setLEDColor(COLOR_CYAN);  // Test in progress

  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Testing data bus..."));
  setProgressValue(10);                 // Starting data bus test
  M1Shield.setLEDColor(COLOR_MAGENTA);  // Switch to magenta for data bus
  auto dataResult = verifyDataBus();
  println(F(" done"));
  setProgressValue(25);

  print(F("Testing address bus..."));
  setProgressValue(30);              // Starting address bus test
  M1Shield.setLEDColor(COLOR_CYAN);  // Switch to cyan for address bus
  auto addrResult = verifyAddressBus();
  println(F(" done"));
  setProgressValue(45);

  print(F("Testing control signals..."));
  setProgressValue(50);                 // Starting control signal test
  M1Shield.setLEDColor(COLOR_MAGENTA);  // Switch to magenta for control signals
  auto controlResult = verifyControlBus();
  println(F(" done"));
  setProgressValue(65);

  // print(F("Testing unified crosstalk..."));
  // setProgressValue(70);              // Starting unified crosstalk test
  // M1Shield.setLEDColor(COLOR_CYAN);  // Switch to cyan for crosstalk
  // auto crosstalkResult = verifyUnifiedCrosstalk();
  // println(F(" done"));
  // setProgressValue(85);

  // ========== COMPREHENSIVE TEST SIGNAL DEACTIVATION ==========
  // The bus tests are done, so the bus goes back to the Z80 here - before
  // everything that waits on the operator. The reset-button test only
  // reads SYS_RES*, which needs no bus, and with the bus released a press
  // of RESET restarts the Model I instead of acting on a halted Z80. The
  // results that follow can wait at a paging prompt for as long as they
  // like. DRAM is not refreshed while this screen holds the bus.
  print(F("Deactivating TEST signal..."));
  Model1LowLevel::configWriteTEST(OUTPUT);
  Model1LowLevel::writeTEST(HIGH);  // Deactivate TEST signal (release BUSREQ)
  delay(SETTLE_DELAY);
  println(F(" done"));

  // TODO: Something isn't working
  // Verify signal is deactivated
  // Model1LowLevel::configWriteTEST(INPUT);
  // Model1LowLevel::writeTEST(LOW);  // No pull-up
  // delay(SETTLE_DELAY);

  // // Verify TEST signal deactivation with multiple confirmations
  // bool testDeactivated = false;
  // uint16_t deactivationConfirms = 0;
  // for (uint16_t i = 0; i < CONFIRM_LOOPS; i++) {
  //   delay(CONFIRM_DELAY);
  //   if (Model1LowLevel::readTEST() == HIGH) {
  //     deactivationConfirms++;
  //   }
  // }

  // if (deactivationConfirms >= (CONFIRM_LOOPS * 0.9)) {
  //   testDeactivated = true;
  // }

  // if (!testDeactivated) {
  //   M1Shield.setLEDColor(COLOR_RED);  // Critical failure
  //   setTextColor(0xF800, 0x0000);     // Red
  //   println(F(" FAILED"));
  //   println(F("ERROR: Cannot deactivate TEST"));
  //   println(F("signal! The TEST signal is"));
  //   println(F("stuck active (LOW). This"));
  //   println(F("prevents normal system"));
  //   println(F("operation and menu navigation."));
  //   println(F("The Z80 bus remains under"));
  //   println(F("external control."));
  //   println();
  //   setTextColor(0xFFFF, 0x0000);  // White
  //   println(F("Possible causes:"));
  //   println(F("- Short circuit on TEST line"));
  //   println(F("- GPIO pin stuck low"));
  //   println(F("- Z80 BUSACK not releasing"));
  //   println(F("- Hardware fault"));
  //   println();
  //   setTextColor(0xF800, 0x0000);  // Red
  //   println(F("*** SYSTEM HALTED ***"));
  //   println(F("Fix hardware before retrying"));
  //   println(F("Test Harness will not work!"));
  //   println();
  //   setTextColor(0xFFE0, 0x0000);  // Yellow
  //   println(F("Press RESET to restart"));

  //   // Block progression - endless loop with pulsing red LED
  //   // Menu system won't work with TEST stuck active
  //   while (true) {
  //     M1Shield.setLEDColor(COLOR_RED);
  //     delay(500);
  //     M1Shield.setLEDColor(COLOR_OFF);
  //     delay(500);
  //   }
  // }
  // println(F(" OK (inactive)"));

  // setTextColor(0x07E0, 0x0000);  // Green
  // println(F("TEST signal verification"));
  // println(F("completed successfully."));

  print(F("Testing reset button..."));
  setProgressValue(87);                // Starting reset button test
  M1Shield.setLEDColor(COLOR_YELLOW);  // Switch to yellow for reset test
  auto resetResult = verifyResetButton();
  setProgressValue(90);
  println();

  setProgressValue(90);  // All tests complete, starting results
  cls();

  setTextColor(0xFFFF, 0x0000);  // White
  println(F("Data Bus Results:"));
  if (dataResult.hasIssues) {
    setTextColor(0xF800, 0x0000);  // Red
    if (dataResult.stuckHigh) {
      print(F("  Stuck HIGH bits: D"));
      for (uint8_t i = 0; i < 8; i++) {
        if (dataResult.stuckHigh & (1 << i)) {
          print(i);
          print(F(" "));
        }
      }
      println();
    }
    if (dataResult.stuckLow) {
      print(F("  Stuck LOW bits: D"));
      for (uint8_t i = 0; i < 8; i++) {
        if (dataResult.stuckLow & (1 << i)) {
          print(i);
          print(F(" "));
        }
      }
      println();
    }
  } else {
    setTextColor(0x07E0, 0x0000);  // Green
    println(F("  PASS"));
  }

  setTextColor(0xFFFF, 0x0000);  // White
  println(F("Address Bus Results:"));
  if (addrResult.hasIssues) {
    setTextColor(0xF800, 0x0000);  // Red
    if (addrResult.stuckHigh) {
      print(F("  Stuck HIGH bits: A"));
      for (uint16_t i = 0; i < 16; i++) {
        if (addrResult.stuckHigh & (1 << i)) {
          print(i);
          print(F(" "));
        }
      }
      println();
    }
    if (addrResult.stuckLow) {
      print(F("  Stuck LOW bits: A"));
      for (uint16_t i = 0; i < 16; i++) {
        if (addrResult.stuckLow & (1 << i)) {
          print(i);
          print(F(" "));
        }
      }
      println();
    }
  } else {
    setTextColor(0x07E0, 0x0000);  // Green
    println(F("  PASS"));
  }

  setTextColor(0xFFFF, 0x0000);  // White
  println(F("Control Bus Results:"));
  if (controlResult.hasIssues) {
    setTextColor(0xF800, 0x0000);  // Red

    // Helper function to get control signal name
    auto getControlSignalName = [](int bitIndex) -> String {
      const char* names[] = {"RAS", "MUX",     "CAS",     "RD",  "WR",   "IN",
                             "OUT", "SYS_RES", "INT_ACK", "INT", "TEST", "WAIT"};
      if (bitIndex >= 0 && bitIndex < 12) {
        return String(names[bitIndex]);
      }
      return "UNK" + String(bitIndex);
    };

    if (controlResult.stuckLow) {
      print(F("  Stuck LOW signals: "));
      bool first = true;
      for (int i = 0; i < 12; i++) {
        if (bitRead(controlResult.stuckLow, i)) {
          if (!first)
            print(F(", "));
          print(getControlSignalName(i));
          first = false;
        }
      }
      println();
    }
    if (controlResult.stuckHigh) {
      print(F("  Stuck HIGH signals: "));
      bool first = true;
      for (int i = 0; i < 12; i++) {
        if (bitRead(controlResult.stuckHigh, i)) {
          if (!first)
            print(F(", "));
          print(getControlSignalName(i));
          first = false;
        }
      }
      println();
    }
  } else {
    setTextColor(0x07E0, 0x0000);  // Green
    println(F("  PASS"));
  }

  // TODO: Too many issues. There is something wrong here
  // setTextColor(0xFFFF, 0x0000);  // White
  // println(F("Crosstalk Results:"));
  // if (crosstalkResult.hasIssues) {
  //   setTextColor(0xF800, 0x0000);  // Red
  //   // Helper function to get signal name
  //   auto getSignalName = [](uint8_t bitPos) -> String {
  //     if (bitPos < 8)
  //       return "D" + String(bitPos);  // Data bus
  //     else if (bitPos < 24)
  //       return "A" + String(bitPos - 8);  // Address bus
  //     else if (bitPos < 36) {             // Control signals
  //       const char* names[] = {"RAS", "MUX",     "CAS",     "RD",  "WR",   "IN",
  //                              "OUT", "SYS_RES", "INT_ACK", "INT", "TEST", "WAIT"};
  //       uint8_t ctrlIndex = bitPos - 24;
  //       if (ctrlIndex < 12)
  //         return String(names[ctrlIndex]);
  //     }
  //     return "UNK" + String(bitPos);
  //   };

  //   // Display detailed source-to-destination mappings
  //   println(F("  Detailed crosstalk analysis:"));
  //   for (uint8_t sourcePos = 0; sourcePos < 36; sourcePos++) {
  //     if (crosstalkResult.crosstalkMatrix[sourcePos] != 0) {
  //       setTextColor(0xFFE0, 0x0000);  // Yellow
  //       print(F("    "));
  //       print(getSignalName(sourcePos));
  //       print(F(" -> "));

  //       setTextColor(0xF800, 0x0000);  // Red
  //       bool firstDest = true;
  //       for (uint8_t destPos = 0; destPos < 36; destPos++) {
  //         if (crosstalkResult.crosstalkMatrix[sourcePos] & (1ULL << destPos)) {
  //           if (!firstDest)
  //             print(F(", "));
  //           print(getSignalName(destPos));
  //           firstDest = false;
  //         }
  //       }
  //       println();
  //     }
  //   }

  //   // Display summary
  //   setTextColor(0xF800, 0x0000);  // Red
  //   print(F("  Summary - Source signals: "));
  //   bool firstSource = true;
  //   for (uint8_t i = 0; i < 36; i++) {
  //     if (crosstalkResult.crosstalkMatrix[i] != 0) {
  //       if (!firstSource)
  //         print(F(", "));
  //       print(getSignalName(i));
  //       firstSource = false;
  //     }
  //   }
  //   if (firstSource)
  //     print(F("None"));
  //   println();

  //   print(F("  Summary - Affected signals: "));
  //   bool firstDest = true;
  //   for (uint8_t i = 0; i < 36; i++) {
  //     // Check if this signal is affected by any source
  //     bool isAffected = false;
  //     for (uint8_t sourcePos = 0; sourcePos < 36; sourcePos++) {
  //       if (crosstalkResult.crosstalkMatrix[sourcePos] & (1ULL << i)) {
  //         isAffected = true;
  //         break;
  //       }
  //     }
  //     if (isAffected) {
  //       if (!firstDest)
  //         print(F(", "));
  //       print(getSignalName(i));
  //       firstDest = false;
  //     }
  //   }
  //   if (firstDest)
  //     print(F("None"));
  //   println();
  // } else {
  //   setTextColor(0x07E0, 0x0000);  // Green
  //   println(F("  PASS"));
  // }

  setTextColor(0xFFFF, 0x0000);  // White
  println(F("Reset Button Test:"));
  if (resetResult.hasIssues) {
    // Only real hardware issue: signal stuck low
    setTextColor(0xF800, 0x0000);  // Red
    println(F("  FAIL (signal stuck)"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  SYS_RES signal stuck LOW."));
    println(F("  Reset circuit malfunction."));
  } else if (!resetResult.testCompleted) {
    // Inconclusive: timeout, but not a hardware issue
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println(F("  INCONCLUSIVE (timeout)"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  User did not press reset"));
    println(F("  button within 5 seconds."));
  } else {
    // Test completed successfully
    setTextColor(0x07E0, 0x0000);  // Green
    println(F("  PASS"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  Reset button works correctly."));
    println(F("  SYS_RES signal detected."));
  }

  // Overall summary
  println();
  setProgressValue(95);  // Final results processing

  // Three states, not two. A test that timed out has not been shown to be
  // good - it has not been shown to be anything. Folding that into PASS is
  // how this screen used to print "Hardware appears to be functioning
  // correctly" directly beneath its own "INCONCLUSIVE (timeout)" line.
  const bool anyFailed = dataResult.hasIssues || addrResult.hasIssues ||
                         controlResult.hasIssues || resetResult.hasIssues;
  // The reset test is the only one that can currently be inconclusive: it
  // needs an operator to press a button within the timeout.
  const uint8_t inconclusiveCount =
      (!resetResult.hasIssues && !resetResult.testCompleted) ? 1 : 0;

  const TestOutcome overall =
      anyFailed ? TestOutcome::FAIL
                : (inconclusiveCount > 0 ? TestOutcome::INCONCLUSIVE : TestOutcome::PASS);

  if (overall == TestOutcome::PASS) {
    M1Shield.setLEDColor(COLOR_GREEN);  // Success indicator
    setTextColor(0x07E0, 0x0000);       // Green
    println(F("=== OVERALL: PASS ==="));
    setTextColor(0xFFFF, 0x0000);
    println(F("All bus tests completed"));
    println(F("successfully. Hardware"));
    println(F("appears to be functioning"));
    println(F("correctly."));
  } else if (overall == TestOutcome::INCONCLUSIVE) {
    M1Shield.setLEDColor(COLOR_YELLOW);  // Amber: not verified either way
    setTextColor(0xFFE0, 0x0000);        // Yellow
    print(F("=== OVERALL: PASS ("));
    print(inconclusiveCount);
    println(F(" INCONCLUSIVE) ==="));
    setTextColor(0xFFFF, 0x0000);
    println(F("No faults found, but not"));
    println(F("every test reached a verdict."));
    println(F("See the INCONCLUSIVE entries"));
    println(F("above and re-run them."));
  } else {
    M1Shield.setLEDColor(COLOR_RED);  // Real fault
    setTextColor(0xF800, 0x0000);     // Red
    println(F("=== OVERALL: ISSUES FOUND ==="));
    setTextColor(0xFFFF, 0x0000);
    println(F("One or more tests failed."));
    println(F("Check connections and"));
    println(F("hardware for problems."));
  }
  println();

  setProgressValue(100);  // All tests complete

  // Final LED status indication - same three states as the banner above
  if (overall == TestOutcome::PASS) {
    M1Shield.setLEDColor(COLOR_GREEN);
  } else if (overall == TestOutcome::INCONCLUSIVE) {
    M1Shield.setLEDColor(COLOR_YELLOW);
  } else {
    M1Shield.setLEDColor(COLOR_RED);
  }

  setTextColor(0x07E0, 0x0000);  // Green
  if (_launchedFromMenu) {
    // Run on request: the result stays until the operator leaves.
    println(F("Press any key to return to"));
    println(F("the main menu."));
    println();
    return;
  }
  println(F("Press any key to continue to"));
  println(F("hardware detection."));
  println();

  // Use notification instead of manual println for auto-forward message
  notifyF(F("Auto-forward in 5 seconds"), BOOT_AUTO_FORWARD_MS);
  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

Screen* DiagnosticConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & (BUTTON_ANY | BUTTON_MENU)) {
    // After an abort the bus is not usable, and hardware detection would
    // take it straight away and store what it read. Go to the menu instead;
    // nothing is locked, and the diagnostic can be run again from there.
    if (_aborted || _launchedFromMenu) {
      return makeScreen<MainMenu>();
    }
    return makeScreen<HardwareDetectionConsole>();
  }

  return nullptr;
}
