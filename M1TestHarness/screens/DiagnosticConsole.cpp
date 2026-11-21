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

// Stuck-high samples: the bus is floating, and the line reads HIGH anyway.
static bool dataLineReadsHigh(uint8_t line) {
  return (Model1LowLevel::readDataBus() & (uint8_t)(1 << line)) != 0;
}

static bool addressLineReadsHigh(uint8_t line) {
  return (Model1LowLevel::readAddressBus() & (uint16_t)(1UL << line)) != 0;
}

// The control lines, by the position each has in the result masks.
constexpr uint8_t CTRL_RAS = 0;
constexpr uint8_t CTRL_MUX = 1;
constexpr uint8_t CTRL_CAS = 2;
constexpr uint8_t CTRL_RD = 3;
constexpr uint8_t CTRL_WR = 4;
constexpr uint8_t CTRL_IN = 5;
constexpr uint8_t CTRL_OUT = 6;
// 7 is SYS_RES and 8 is INT_ACK: inputs only, not tested for stuck conditions.
constexpr uint8_t CTRL_INT = 9;
constexpr uint8_t CTRL_TEST = 10;
constexpr uint8_t CTRL_WAIT = 11;

static uint8_t readControlLine(uint8_t line) {
  switch (line) {
    case CTRL_RAS:
      return Model1LowLevel::readRAS();
    case CTRL_MUX:
      return Model1LowLevel::readMUX();
    case CTRL_CAS:
      return Model1LowLevel::readCAS();
    case CTRL_RD:
      return Model1LowLevel::readRD();
    case CTRL_WR:
      return Model1LowLevel::readWR();
    case CTRL_IN:
      return Model1LowLevel::readIN();
    case CTRL_OUT:
      return Model1LowLevel::readOUT();
    case CTRL_INT:
      return Model1LowLevel::readINT();
    case CTRL_TEST:
      return Model1LowLevel::readTEST();
    default:
      return Model1LowLevel::readWAIT();
  }
}

static bool controlLineReadsHigh(uint8_t line) {
  return readControlLine(line) == HIGH;
}

static bool controlLineReadsLow(uint8_t line) {
  return readControlLine(line) == LOW;
}

// THE rule for calling a line stuck, used for every such verdict in this
// file: the first sample shows the fault and so does every confirmation
// sample after it. A line that is merely floating shows the fault on some
// samples and not on others, and is not reported. Before this rule was
// applied everywhere, some lines were condemned on a single read.
static bool isStuck(FaultSample sample, uint8_t line) {
  return sample(line) && confirmedByEverySample(sample, line);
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
  // INT* reads LOW. Not a fault by itself: with an Expansion Interface on the
  // bus it is the normal state while the harness holds the bus, because the
  // interface's clock requests an interrupt every 25 ms and nobody answers it
  // (docs/constraints.md, section 15). Reported as inconclusive.
  bool intLow;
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

// Three outcomes:
//   FAIL          hasIssues
//   INCONCLUSIVE  !hasIssues && !testCompleted  (nobody pressed RESET in time)
//   PASS          !hasIssues && testCompleted
struct ResetButtonTestResult {
  bool signalActive;   // A press was seen and SYS_RES* was still LOW 100 ms later
  bool testCompleted;  // SYS_RES* went LOW on the press and HIGH on release
  bool hasIssues;      // SYS_RES* LOW from the start, or never released
};

// How many lines a stuck mask names.
static uint8_t lineCount(uint16_t mask) {
  uint8_t count = 0;
  for (; mask != 0; mask >>= 1) {
    count += (uint8_t)(mask & 1);
  }
  return count;
}

static DataBusVerificationResult verifyDataBus() {
  uint8_t stuckHigh = 0;
  uint8_t stuckLow = 0;
  bool issuesFound = false;

  // Note: TEST signal (BUSREQ) should already be activated at top level

  // Stuck-high test: float the bus and look for lines that read high anyway.
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
  delay(SETTLE_DELAY);

  for (uint8_t i = 0; i < 8; i++) {
    if (isStuck(dataLineReadsHigh, i)) {
      issuesFound = true;
      bitSet(stuckHigh, i);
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
    if (isStuck(dataLineLowWhenDriven, i)) {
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

  for (uint8_t i = 0; i < 16; i++) {
    if (isStuck(addressLineReadsHigh, i)) {
      issuesFound = true;
      bitSet(stuckHigh, i);
    }
  }

  // Stuck-low test - drive ONE line at a time. See verifyDataBus() for why:
  // driving all sixteen into a short would be ~640mA.
  for (uint8_t i = 0; i < 16; i++) {
    if (isStuck(addressLineLowWhenDriven, i)) {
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
  uint16_t bitIssues[2] = {0};  // 0=stuck low, 1=stuck high
  bool issuesFound = false;
  bool intLow = false;

  // Note: TEST signal (BUSREQ) should already be activated at top level
  // Verify TEST signal is active as expected
  if (isStuck(controlLineReadsHigh, CTRL_TEST)) {
    // TEST is not active as expected - this is a problem
    bitSet(bitIssues[1], CTRL_TEST);  // TEST not properly activated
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
  // INT* held LOW is recorded, not failed: see ControlBusVerificationResult.
  intLow = isStuck(controlLineReadsLow, CTRL_INT);

  // Test WAIT signal
  Model1LowLevel::configWriteWAIT(INPUT);
  Model1LowLevel::writeWAIT(LOW);
  delay(SETTLE_DELAY);
  if (isStuck(controlLineReadsLow, CTRL_WAIT)) {
    bitSet(bitIssues[0], CTRL_WAIT);  // WAIT stuck low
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

  // Test for stuck-high conditions. The lines float here (TEST* is asserted
  // and there are no pull-ups), so only a line that reads HIGH on every
  // sample is being held there by something.
  for (uint8_t line = CTRL_RAS; line <= CTRL_OUT; line++) {
    if (isStuck(controlLineReadsHigh, line)) {
      issuesFound = true;
      bitSet(bitIssues[1], line);
    }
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

  // Check if any are stuck low: with the pull-up on, a line that still reads
  // LOW on every sample is being held there.
  for (uint8_t line = CTRL_RAS; line <= CTRL_OUT; line++) {
    if (isStuck(controlLineReadsLow, line)) {
      issuesFound = true;
      bitSet(bitIssues[0], line);
    }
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
  result.intLow = intLow;
  return result;
}

ResetButtonTestResult DiagnosticConsole::verifyResetButton() {
  ResetButtonTestResult result;
  result.signalActive = false;
  result.testCompleted = false;
  result.hasIssues = false;  // No fault seen yet; testCompleted false keeps it inconclusive

  // SYS_RES is read-only, so we just monitor it
  delay(SETTLE_DELAY);

  // Check initial state - SYS_RES should be inactive (HIGH) normally
  if (Model1LowLevel::readSYS_RES() == LOW) {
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
        break;
      }

      delay(100);  // Small delay to avoid excessive polling
    }

    if (!buttonReleased) {
      // Signal stuck low after 5 seconds - this is the failure case
      setTextColor(0xF800, 0x0000);  // Red
      println(F("ERROR: SYS_RES* stayed LOW"));
      println(F("for 5 seconds. RESET is held,"));
      println(F("or its switch/line is stuck."));
      result.hasIssues = true;
      return result;
    }

    println();  // Add some spacing before continuing
  }

  // Prompt user to press reset button
  setTextColor(0x07FF, 0x0000);  // Cyan
  println();
  println(F("Press and release RESET on"));
  println(F("the TRS-80 Model I..."));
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

    if (currentState == LOW) {
      // SYS_RES was HIGH when the wait began (or the function returned above),
      // so LOW now means it went from HIGH to LOW - the button was pressed.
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
        result.testCompleted = true;  // Test passed
      } else if (result.signalActive) {
        // The press was seen and SYS_RES stayed asserted, but the button was
        // never released. That is a stuck button or a stuck signal - a real
        // hardware issue, not the "operator did nothing" case. This used to
        // fall through with testCompleted false and hasIssues false, which is
        // indistinguishable from no press at all.
        setTextColor(0xF800, 0x0000);  // Red
        println(F("ERROR: RESET was not released"));
        println(F("within 5 seconds."));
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
    // Timed out: testCompleted and hasIssues both stay false, which is the
    // inconclusive result - not a hardware issue.
  }

  return result;
}

void DiagnosticConsole::_executeOnce() {
  // The end of both abort messages. After an abort the next screen is the
  // main menu (see actionTaken), where the diagnostic can be run again.
  auto printAbortTail = [this]() {
    println();
    setTextColor(0xF800, 0x0000);  // Red
    println(F("*** BUS TESTS ABORTED ***"));
    setTextColor(0xFFFF, 0x0000);  // White
    println(F("Fix, then run Bus Diagnostic"));
    println(F("from the main menu."));
    println();
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println(F("Press any button for the"));
    println(F("main menu."));
  };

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
    println(F("ABORTED: TEST* reads LOW"));
    println(F("before the harness drives it."));
    println(F("The bus cannot be taken."));
    println();
    setTextColor(0xFFFF, 0x0000);  // White
    println(F("Is the Model I on and the"));
    println(F("connector seated?"));
    println(F("Other causes:"));
    println(F("- Expansion device holds TEST*"));
    println(F("- TEST* shorted to GND"));
    printAbortTail();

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

  // Read the pin back. This is the harness reading its own output: it shows
  // that the pin went LOW, which a short to +5 V or a dead pin would prevent.
  // It cannot show that the line reaches the Z80 or that the Z80 let go of
  // the bus (BUSACK is not on the connector), and the text does not claim so.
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
    println(F("ABORTED: the TEST* pin does"));
    println(F("not read LOW when driven LOW."));
    println();
    setTextColor(0xFFFF, 0x0000);  // White
    println(F("Possible causes:"));
    println(F("- TEST* shorted to +5V"));
    println(F("- Mega pin 47 or shield trace"));
    printAbortTail();

    // See the note on the previous abort path. This one additionally has to
    // release TEST: it is reached with the pin driven LOW (BUSREQ asserted),
    // so spinning here held the Z80 off its own bus indefinitely.
    _autoForward.cancel();
    _aborted = true;
    Model1LowLevel::writeTEST(HIGH);
    Model1LowLevel::configWriteTEST(INPUT);
    return;
  }
  println(F(" OK (pin LOW)"));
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
    if (controlResult.intLow) {
      // Not part of the failure, but worth knowing next to it.
      setTextColor(0xFFE0, 0x0000);  // Yellow
      println(F("  INT* is LOW (normal with an"));
      println(F("  Expansion Interface)"));
    }
  } else if (controlResult.intLow) {
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println(F("  INCONCLUSIVE (INT* is LOW)"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  Normal with an Expansion"));
    println(F("  Interface attached. Without"));
    println(F("  one, INT* is held low."));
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
  if (resetResult.hasIssues && resetResult.signalActive) {
    // The press was seen, the release was not.
    setTextColor(0xF800, 0x0000);  // Red
    println(F("  FAIL (not released)"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  RESET held over 5 s, or"));
    println(F("  SYS_RES* is stuck. Re-run"));
    println(F("  and release promptly."));
  } else if (resetResult.hasIssues) {
    // SYS_RES* was LOW before the prompt and stayed LOW.
    setTextColor(0xF800, 0x0000);  // Red
    println(F("  FAIL (SYS_RES* LOW)"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  SYS_RES* was LOW before the"));
    println(F("  prompt and stayed LOW 5 s."));
  } else if (!resetResult.testCompleted) {
    // Inconclusive: timeout, but not a hardware issue
    setTextColor(0xFFE0, 0x0000);  // Yellow
    println(F("  INCONCLUSIVE (timeout)"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  RESET was not pressed"));
    println(F("  within 5 seconds."));
  } else {
    // Test completed successfully
    setTextColor(0x07E0, 0x0000);  // Green
    println(F("  PASS"));
    setTextColor(0xFFFF, 0x0000);
    println(F("  SYS_RES* went LOW on the"));
    println(F("  press, HIGH on release."));
  }

  // What this run did not check, so that a PASS is not read as more than it is.
  setTextColor(0xFFFF, 0x0000);  // White
  println(F("Not checked:"));
  println(F("  Crosstalk (test disabled)"));
  println(F("  TEST* release (not verified)"));

  // Overall summary
  println();
  setProgressValue(95);  // Final results processing

  // Three states, not two. A test that timed out has not been shown to be
  // good - it has not been shown to be anything. Folding that into PASS is
  // how this screen used to print "Hardware appears to be functioning
  // correctly" directly beneath its own "INCONCLUSIVE (timeout)" line.
  const bool anyFailed = dataResult.hasIssues || addrResult.hasIssues ||
                         controlResult.hasIssues || resetResult.hasIssues;
  // Two results can be inconclusive: the reset test, which needs an operator
  // to press a button within the timeout, and the control bus when INT* reads
  // LOW, which is normal with an Expansion Interface and a fault without one.
  const uint8_t inconclusiveCount =
      (uint8_t)(((!resetResult.hasIssues && !resetResult.testCompleted) ? 1 : 0) +
                ((!controlResult.hasIssues && controlResult.intLow) ? 1 : 0));

  const TestOutcome overall =
      anyFailed ? TestOutcome::FAIL
                : (inconclusiveCount > 0 ? TestOutcome::INCONCLUSIVE : TestOutcome::PASS);

  if (overall == TestOutcome::PASS) {
    M1Shield.setLEDColor(COLOR_GREEN);  // Success indicator
    setTextColor(0x07E0, 0x0000);       // Green
    println(F("=== OVERALL: PASS ==="));
    setTextColor(0xFFFF, 0x0000);
    println(F("No faults in the data,"));
    println(F("address, control and reset"));
    println(F("checks."));
  } else if (overall == TestOutcome::INCONCLUSIVE) {
    M1Shield.setLEDColor(COLOR_YELLOW);  // Amber: not verified either way
    setTextColor(0xFFE0, 0x0000);        // Yellow
    println(F("=== OVERALL: INCONCLUSIVE ==="));
    setTextColor(0xFFFF, 0x0000);
    println(F("No faults found;"));
    print(inconclusiveCount);
    println(inconclusiveCount == 1 ? F(" check inconclusive.") : F(" checks inconclusive."));
    println(F("See the INCONCLUSIVE entries"));
    println(F("above. To re-run: Bus"));
    println(F("Diagnostic in the main menu."));
  } else {
    M1Shield.setLEDColor(COLOR_RED);  // Real fault
    setTextColor(0xF800, 0x0000);     // Red
    println(F("=== OVERALL: FAIL ==="));
    setTextColor(0xFFFF, 0x0000);
    // The next step depends on how much is wrong: one line points at that
    // line, several at something they share.
    const uint8_t stuckLines =
        (uint8_t)(lineCount(dataResult.stuckHigh | dataResult.stuckLow) +
                  lineCount(addrResult.stuckHigh | addrResult.stuckLow) +
                  lineCount(controlResult.stuckHigh | controlResult.stuckLow));
    if (stuckLines > 1) {
      println(F("Several lines are stuck."));
      println(F("Is the Model I on and the"));
      println(F("connector seated? Then check"));
      println(F("the cable and the shield."));
    } else if (stuckLines == 1) {
      println(F("One line is stuck. Check its"));
      println(F("buffer and trace (see above)."));
    } else {
      println(F("See Reset Button Test above."));
    }
  }
  println();

  setProgressValue(100);  // All tests complete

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

  // A FAIL stays on screen until the operator has seen it. PASS and
  // INCONCLUSIVE move on by themselves: an unattended boot is normally
  // inconclusive, because nobody pressed RESET.
  if (overall == TestOutcome::FAIL) {
    return;
  }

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
