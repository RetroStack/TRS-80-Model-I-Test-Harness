#include "./DiagnosticConsole.h"

#include <Arduino.h>
#include <Model1LowLevel.h>

#include "../AutoForward.h"
#include "../BusScope.h"
#include "../ConsoleStyle.h"
#include "../ControlLines.h"
#include "../Crosstalk.h"
#include "../LineList.h"
#include "../Presence.h"
#include "../ProbeEvidence.h"
#include "../RevisionHints.h"
#include "../ScreenFactory.h"
#include "../SeenWorking.h"
#include "../StatusLed.h"
#include "../Texts.h"
#include "../config.h"
#include "../globals.h"
#include "../test_types.h"
#include "./HardwareDetectionConsole.h"
#include "./MainMenu.h"
#include "./diagnosis/DiagnosisConsole.h"

// The checks themselves, and what they measure with. They are in a namespace
// of their own because the Arduino IDE compiles every screen as one
// translation unit, where a file-scope name is visible to every screen after
// it (docs/constraints.md, section 11).
namespace BusChecks {

// After a pin changes direction or level, before it is read (ms). Far longer
// than a TTL line needs; it covers the shield's and the cable's capacitance.
constexpr uint16_t SETTLE_DELAY = 10;

// A stuck verdict is confirmed with CONFIRM_LOOPS samples, CONFIRM_DELAY ms
// apart: 200 ms in all, long enough for a line that merely floats to show
// both levels.
constexpr uint16_t CONFIRM_DELAY = 1;
constexpr uint16_t CONFIRM_LOOPS = 200;

// How many of the CONFIRM_LOOPS samples must read LOW for the TEST* pin to
// count as driven LOW: nine in ten. The pin is the harness's own output, so a
// healthy one gives all of them; the margin is kept from the original check.
constexpr uint16_t TEST_ACTIVE_SAMPLES = CONFIRM_LOOPS / 10 * 9;
static_assert(TEST_ACTIVE_SAMPLES == 180, "nine in ten of the confirmation samples");

// How long the reset-button test waits at each of its three steps: for a
// button that is already down to be let go, for the press, and for the
// release. The texts of this file that name the time say "5 s"; change them
// together with this value.
constexpr unsigned long RESET_WAIT_MS = 5000;
static_assert(RESET_WAIT_MS == 5000, "the reset-button texts say 5 s");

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

// Control lines are sampled by their position in ControlLine (ControlLines.h).
static bool controlLineReadsHigh(uint8_t line) {
  return ControlLines::read((ControlLine)line) == HIGH;
}

static bool controlLineReadsLow(uint8_t line) {
  return ControlLines::read((ControlLine)line) == LOW;
}

// The stuck-low sample of a control line the harness drives, as for the data
// and the address bus: driven HIGH for a moment, the line reads LOW. HIGH is
// the level at which the six strobes are inactive, so the pulse starts no bus
// cycle. MUX is active HIGH, but it only selects which half of an address the
// DRAM is given, and moves nothing while RAS* and CAS* are inactive.
static bool controlLineLowWhenDriven(uint8_t line) {
  const ControlLine controlLine = (ControlLine)line;
  ControlLines::write(controlLine, HIGH);  // level before direction
  ControlLines::config(controlLine, OUTPUT);
  delayMicroseconds(DRIVE_PULSE_US);
  const bool low = ControlLines::read(controlLine) == LOW;
  ControlLines::release(controlLine);
  return low;
}

static uint8_t controlLineName(uint8_t line, char* out) {
  strcpy_P(out, (PGM_P)ControlLines::name((ControlLine)line));
  return (uint8_t)strlen(out);
}

// THE rule for calling a line stuck, used for every such verdict in this
// file: the first sample shows the fault and so does every confirmation
// sample after it. A line that is merely floating shows the fault on some
// samples and not on others, and is not reported. Before this rule was
// applied everywhere, some lines were condemned on a single read.
static bool isStuck(FaultSample sample, uint8_t line) {
  return sample(line) && confirmedByEverySample(sample, line);
}

// How many of CONFIRM_LOOPS samples of the TEST* pin, CONFIRM_DELAY ms apart,
// read LOW.
static uint16_t testLowSamples() {
  uint16_t low = 0;
  for (uint16_t i = 0; i < CONFIRM_LOOPS; i++) {
    delay(CONFIRM_DELAY);
    if (Model1LowLevel::readTEST() == LOW) {
      low++;
    }
  }
  return low;
}

// The lines of one bus found stuck: bit n is set for line n.
struct StuckLines {
  uint16_t stuckHigh;
  uint16_t stuckLow;

  bool any() const {
    return (stuckHigh | stuckLow) != 0;
  }
};

struct ControlBusVerificationResult {
  StuckLines lines;  // by ControlLine
  // INT* reads LOW. Not a fault by itself: with an Expansion Interface on the
  // bus it is the normal state while the harness holds the bus, because the
  // interface's clock requests an interrupt every 25 ms and nobody answers it
  // (docs/constraints.md, section 15). Reported as inconclusive.
  bool intLow;
  // INT_ACK* reads LOW. The Model I always drives this line: it is IORQ* or
  // M1*, from a gate that TEST* does not switch off (Z73 on the US boards).
  // With the Z80 off its bus M1* is HIGH, and so is the line; LOW on every
  // sample is a fault of that gate or of the line. Reported as inconclusive
  // until the check has been seen on more than the netlists.
  bool intAckLow;

  // What the control bus adds to the verdict of the run.
  TestOutcome outcome() const {
    if (lines.any()) {
      return TestOutcome::FAIL;
    }
    return intLow || intAckLow ? TestOutcome::INCONCLUSIVE : TestOutcome::PASS;
  }
};

struct ResetButtonTestResult {
  // PASS: SYS_RES* went LOW on the press and HIGH on release.
  // FAIL: SYS_RES* was LOW from the start, or the release never came.
  // INCONCLUSIVE: nobody pressed RESET in time.
  TestOutcome outcome;
  bool pressSeen;  // a press was seen and SYS_RES* was still LOW 100 ms later
};

// How many lines a stuck mask names.
static uint8_t lineCount(uint16_t mask) {
  uint8_t count = 0;
  for (; mask != 0; mask >>= 1) {
    count += (uint8_t)(mask & 1);
  }
  return count;
}

// The data and the address bus are checked the same way. This is what
// differs between them.
struct BusUnderTest {
  uint8_t width;
  void (*floatBus)();         // every line an input, pull-ups off
  FaultSample readsHigh;      // with the bus floating, the line reads HIGH anyway
  FaultSample lowWhenDriven;  // driven HIGH for a moment, the line reads LOW
};

static void floatDataBus() {
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
}

static void floatAddressBus() {
  Model1LowLevel::configWriteAddressBus(0x0000);
  Model1LowLevel::writeAddressBus(0x0000);
}

// Finds the stuck lines of one bus. TEST* is asserted by the caller.
static StuckLines verifyBus(const BusUnderTest& bus) {
  StuckLines result = {0, 0};

  // Stuck-high test: float the bus and look for lines that read high anyway.
  bus.floatBus();
  delay(SETTLE_DELAY);

  for (uint8_t i = 0; i < bus.width; i++) {
    if (isStuck(bus.readsHigh, i)) {
      result.stuckHigh |= (uint16_t)(1U << i);
    }
  }

  // Stuck-low test: drive ONE line at a time. If something holds several
  // lines LOW, driving a whole bus HIGH would source about 40 mA per pin -
  // 320 mA for the data bus, 640 mA for the address bus - far beyond what the
  // ATmega2560 may carry in total. One line that is shorted still takes the
  // limit of its own pin, so each sample is a short pulse that releases the
  // line again; see dataLineLowWhenDriven().
  for (uint8_t i = 0; i < bus.width; i++) {
    if (isStuck(bus.lowWhenDriven, i)) {
      result.stuckLow |= (uint16_t)(1U << i);
    }
  }

  // Clean up
  bus.floatBus();
  delay(SETTLE_DELAY);
  return result;
}

static StuckLines verifyDataBus() {
  const BusUnderTest bus = {8, floatDataBus, dataLineReadsHigh, dataLineLowWhenDriven};
  return verifyBus(bus);
}

static StuckLines verifyAddressBus() {
  const BusUnderTest bus = {16, floatAddressBus, addressLineReadsHigh, addressLineLowWhenDriven};
  return verifyBus(bus);
}

// Lets go of every control line this file drives: RAS to OUT, INT and WAIT.
static void releaseDrivenControlLines() {
  ControlLines::releaseBusControl();
  ControlLines::release(ControlLine::INT);
  ControlLines::release(ControlLine::WAIT);
}

// ---------------------------------------------------------------------------
// Lines that follow each other (Crosstalk.h), on the pins
// ---------------------------------------------------------------------------

// ProbeEvidence.h has the bits of the control lines without ControlLines.h.
static_assert(ProbeEvidence::BUS_CONTROL_LINES == ControlLines::BUS_CONTROL_COUNT &&
                  ProbeEvidence::TEST_BIT == (uint8_t)ControlLine::TEST &&
                  ProbeEvidence::WAIT_BIT == (uint8_t)ControlLine::WAIT &&
                  (uint8_t)ControlLine::RAS == 0 && (uint8_t)ControlLine::MUX == 1 &&
                  (uint8_t)ControlLine::CAS == 2 && (uint8_t)ControlLine::RD == 3 &&
                  (uint8_t)ControlLine::WR == 4 && (uint8_t)ControlLine::IN == 5 &&
                  (uint8_t)ControlLine::OUT == 6,
              "ProbeEvidence.h and Probes.h number the control lines as ControlLine does");

static_assert(Crosstalk::RAS == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::RAS &&
                  Crosstalk::MUX == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::MUX &&
                  Crosstalk::CAS == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::CAS &&
                  Crosstalk::RD == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::RD &&
                  Crosstalk::WR == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::WR &&
                  Crosstalk::IN == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::IN &&
                  Crosstalk::OUT == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::OUT &&
                  Crosstalk::SYS_RES == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::SYS_RES &&
                  Crosstalk::INT_ACK == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::INT_ACK &&
                  Crosstalk::INT == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::INT &&
                  Crosstalk::TEST == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::TEST &&
                  Crosstalk::WAIT == Crosstalk::CONTROL_FIRST + (uint8_t)ControlLine::WAIT &&
                  Crosstalk::LINE_COUNT == Crosstalk::CONTROL_FIRST + ControlLines::COUNT,
              "Crosstalk.h numbers the control lines as ControlLine does");

// How long a line is held LOW before the bus is read, and how long the
// pull-ups are given to bring everything back up once it is let go. A pull-up
// of 20 to 50 kOhm against the capacitance of the bus and the cable has a
// time constant of some 15 microseconds; a driven line follows its pin within
// nanoseconds.
constexpr uint16_t CROSSTALK_PULL_US = 20;
constexpr uint16_t CROSSTALK_RELEASE_US = 300;

// The bus as Crosstalk::run() uses it. TEST* is asserted by the caller.
//
// While it runs, the address and data lines read all ones except for the one
// line that is pulled, and WR* and OUT* are HIGH: no address near the floppy
// controller can come about, and nothing is written. Unless a write strobe
// is bridged to the line being pulled - then the fault writes, once, what the
// pull-ups hold on the bus.
struct CrosstalkBus {
  void prepare() {
    Model1LowLevel::configWriteDataBus(0x00);
    Model1LowLevel::writeDataBus(0xFF);
    Model1LowLevel::configWriteAddressBus(0x0000);
    Model1LowLevel::writeAddressBus(0xFFFF);
    // Every control line but TEST*. For SYS_RES* and INT_ACK*, which the
    // harness only reads, the two calls do nothing (ControlLines.h).
    for (uint8_t i = 0; i < ControlLines::COUNT; i++) {
      const ControlLine line = (ControlLine)i;
      if (line != ControlLine::TEST) {
        ControlLines::config(line, INPUT);
        ControlLines::write(line, HIGH);
      }
    }
    delay(SETTLE_DELAY);
  }

  Crosstalk::Levels read() const {
    Crosstalk::Levels levels;
    levels.data = Model1LowLevel::readDataBus();
    levels.address = Model1LowLevel::readAddressBus();
    levels.control = 0;
    for (uint8_t i = 0; i < ControlLines::COUNT; i++) {
      if (ControlLines::read((ControlLine)i) == HIGH) {
        levels.control |= (uint16_t)(1U << i);
      }
    }
    return levels;
  }

  // Level before direction: the line's pull-up goes off and then the pin
  // drives LOW. The pull-ups of the other lines stay on.
  void pull(uint8_t line) {
    if (line < Crosstalk::ADDRESS_FIRST) {
      const uint8_t mask = (uint8_t)(1U << line);
      Model1LowLevel::writeDataBus((uint8_t)~mask);
      Model1LowLevel::configWriteDataBus(mask);
    } else if (line < Crosstalk::CONTROL_FIRST) {
      const uint16_t mask = (uint16_t)(1U << (line - Crosstalk::ADDRESS_FIRST));
      Model1LowLevel::writeAddressBus((uint16_t)~mask);
      Model1LowLevel::configWriteAddressBus(mask);
    } else {
      const ControlLine controlLine = (ControlLine)(line - Crosstalk::CONTROL_FIRST);
      ControlLines::write(controlLine, LOW);
      ControlLines::config(controlLine, OUTPUT);
    }
    delayMicroseconds(CROSSTALK_PULL_US);
  }

  // Direction before level: the pin lets go, then its pull-up comes on. It
  // never drives HIGH.
  void release(uint8_t line) {
    if (line < Crosstalk::ADDRESS_FIRST) {
      Model1LowLevel::configWriteDataBus(0x00);
      Model1LowLevel::writeDataBus(0xFF);
    } else if (line < Crosstalk::CONTROL_FIRST) {
      Model1LowLevel::configWriteAddressBus(0x0000);
      Model1LowLevel::writeAddressBus(0xFFFF);
    } else {
      const ControlLine controlLine = (ControlLine)(line - Crosstalk::CONTROL_FIRST);
      ControlLines::config(controlLine, INPUT);
      ControlLines::write(controlLine, HIGH);
    }
    delayMicroseconds(CROSSTALK_RELEASE_US);
  }

  void finish() {
    floatDataBus();
    floatAddressBus();
    releaseDrivenControlLines();
    delay(SETTLE_DELAY);
  }
};

static void verifyCrosstalk(Crosstalk::Result& result) {
  CrosstalkBus bus;
  // Rev A keeps driving RAS*, CAS* and MUX: they are not pulled there.
  Crosstalk::run(bus, Globals.getBoardRevision() == BoardRevision::REV_A, result);
}

// The name of a line by its number in Crosstalk.h.
static uint8_t crosstalkLineName(uint8_t line, char* out) {
  if (line < Crosstalk::ADDRESS_FIRST) {
    return LineList::dataLineName(line, out);
  }
  if (line < Crosstalk::CONTROL_FIRST) {
    return LineList::addressLineName((uint8_t)(line - Crosstalk::ADDRESS_FIRST), out);
  }
  return controlLineName((uint8_t)(line - Crosstalk::CONTROL_FIRST), out);
}

// Lets a shared line go: direction first. Without a main board its pull-up
// is missing, and the Mega's own is switched on in its place.
static void releaseSharedLine(ControlLine line, bool ownPullUp) {
  ControlLines::release(line);
  if (ownPullUp) {
    ControlLines::write(line, HIGH);  // the pin is an input: this is its pull-up
  }
}

static ControlBusVerificationResult verifyControlBus(const Target::BusCheckPlan& plan) {
  ControlBusVerificationResult result = {{0, 0}, false, false};

  // Note: TEST signal (BUSREQ) should already be activated at top level

  // Verify TEST signal is active as expected
  if (isStuck(controlLineReadsHigh, (uint8_t)ControlLine::TEST)) {
    // TEST is not active as expected - this is a problem
    result.lines.stuckHigh |= ControlLines::maskOf(ControlLine::TEST);
  }

  // ========== Verify write-only output signals (INT, WAIT) ==========
  // Test by briefly setting them as inputs to check behavior

  // Test INT signal. Released direction first: written the other way round,
  // a pin still driving HIGH would pull the line LOW for a moment, which is
  // an interrupt request to the Z80.
  releaseSharedLine(ControlLine::INT, plan.sharedPullUps);
  delay(SETTLE_DELAY);
  // INT* held LOW is recorded, not failed: see ControlBusVerificationResult.
  result.intLow = isStuck(controlLineReadsLow, (uint8_t)ControlLine::INT);

  // Test WAIT signal
  releaseSharedLine(ControlLine::WAIT, plan.sharedPullUps);
  delay(SETTLE_DELAY);
  if (isStuck(controlLineReadsLow, (uint8_t)ControlLine::WAIT)) {
    result.lines.stuckLow |= ControlLines::maskOf(ControlLine::WAIT);
  }

  // The two lines the harness only reads. SYS_RES* is not judged here: the
  // reset-button test finds it stuck LOW, and tells that from a button that
  // is held. INT_ACK* is: see ControlBusVerificationResult.
  // Without a main board nothing drives it, and LOW says nothing.
  result.intAckLow =
      plan.judgeIntAck && isStuck(controlLineReadsLow, (uint8_t)ControlLine::INT_ACK);

  // ========== Verify read/write control signals for stuck-high conditions ==========
  // Set all read/write control signals to input mode with no pull-ups
  ControlLines::releaseBusControl();
  delay(SETTLE_DELAY);

  // Test for stuck-high conditions. The lines float here (TEST* is asserted
  // and there are no pull-ups), so only a line that reads HIGH on every
  // sample is being held there by something.
  for (uint8_t line = 0; line < ControlLines::BUS_CONTROL_COUNT; line++) {
    if (isStuck(controlLineReadsHigh, line)) {
      result.lines.stuckHigh |= (uint16_t)(1U << line);
    }
  }

  // ========== Test for stuck-low conditions ==========
  // One line at a time is driven HIGH for a moment and read back, as on the
  // data and the address bus. A line that cannot be raised is held LOW by
  // something. This used the pull-ups of the pins instead, all seven at once:
  // a pull-up of some 35k cannot raise a line against a weak load that any
  // driver on the Model I overcomes, and such a line was called stuck.
  for (uint8_t line = 0; line < ControlLines::BUS_CONTROL_COUNT; line++) {
    if (isStuck(controlLineLowWhenDriven, line)) {
      result.lines.stuckLow |= (uint16_t)(1U << line);
    }
  }

  // ========== Clean up ==========
  // Reset all control signals to safe state
  releaseDrivenControlLines();
  delay(SETTLE_DELAY);

  return result;
}

// Polls SYS_RES* every pollMs until it reads `level`; gives up after
// timeoutMs. True when the level was seen.
//
// With `countdown`, the seconds that are left are printed there as they
// pass, on one line: "5 4 3 2 1". A notification is not drawn on the
// smallest panels and does not count; this is text, and it does.
static bool waitForSysRes(uint8_t level, unsigned long timeoutMs, uint8_t pollMs,
                          Print* countdown = nullptr) {
  const unsigned long start = millis();
  unsigned long printedSeconds = 0;  // how many seconds have been counted off
  while ((millis() - start) < timeoutMs) {
    if (Model1LowLevel::readSYS_RES() == level) {
      return true;
    }
    const unsigned long elapsed = millis() - start;
    if (countdown != nullptr && elapsed >= printedSeconds * 1000UL) {
      countdown->print((timeoutMs - printedSeconds * 1000UL + 999) / 1000);
      countdown->print(' ');
      printedSeconds++;
    }
    delay(pollMs);
  }
  return false;
}

// Asks the operator to press RESET and watches SYS_RES*. It only reads the
// line, so it needs no bus; `console` is where it prompts and reports.
static ResetButtonTestResult verifyResetButton(ConsoleScreen& console) {
  ResetButtonTestResult result;
  result.outcome = TestOutcome::INCONCLUSIVE;  // until a press is seen through to its release
  result.pressSeen = false;

  // SYS_RES is read-only, so we just monitor it
  delay(SETTLE_DELAY);

  // Check initial state - SYS_RES should be inactive (HIGH) normally
  if (Model1LowLevel::readSYS_RES() == LOW) {
    // SYS_RES is already active - give user time to release button
    setInk(console, Ink::WARN);
    console.println();
    printWrapped(console, F("SYS_RES* is already LOW. Release the RESET button."));
    console.println();

    if (!waitForSysRes(HIGH, RESET_WAIT_MS, 100)) {
      // Signal stuck low after 5 seconds - this is the failure case
      setInk(console, Ink::FAIL);
      printWrapped(console, F("SYS_RES* stuck LOW."));
      result.outcome = TestOutcome::FAIL;
      return result;
    }
    setInk(console, Ink::PASS);
    printWrapped(console, F("RESET released."));

    console.println();  // Add some spacing before continuing
  }

  // Prompt user to press reset button
  setInk(console, Ink::PROMPT);
  console.println();
  printWrapped(console, F("Press and release RESET on the Model I."));
  console.println();
  setInk(console, Ink::YELLOW);
  console.print(F("Waiting for RESET: "));

  // SYS_RES was HIGH when this wait begins (or the function returned above),
  // so LOW now means it went from HIGH to LOW - the button was pressed.
  const bool pressed = waitForSysRes(LOW, RESET_WAIT_MS, 100, &console);
  console.println();
  if (!pressed) {
    setInk(console, Ink::WARN);
    console.println();
    printWrapped(console, F("RESET: timeout."));
    // Timed out: the outcome stays INCONCLUSIVE - not a hardware issue.
    return result;
  }

  setInk(console, Ink::PASS);
  console.print(F("RESET pressed."));
  console.println();

  // Wait a moment to confirm the signal stays low
  delay(100);
  if (Model1LowLevel::readSYS_RES() == LOW) {
    result.pressSeen = true;
  }

  // Ask user to release button
  setInk(console, Ink::PROMPT);
  printWrapped(console, F("Release the RESET button."));

  // Wait for button release (signal goes back HIGH)
  if (waitForSysRes(HIGH, RESET_WAIT_MS, 50)) {
    setInk(console, Ink::PASS);
    printWrapped(console, F("RESET released."));
    result.outcome = TestOutcome::PASS;
  } else if (result.pressSeen) {
    // The press was seen and SYS_RES stayed asserted, but the button was
    // never released. That is a stuck button or a stuck signal - a real
    // hardware issue, not the "operator did nothing" case.
    setInk(console, Ink::FAIL);
    printWrapped(console, F("RESET not released."));
    result.outcome = TestOutcome::FAIL;
  }

  return result;
}

}  // namespace BusChecks

// What one run found.
struct DiagnosticConsole::Results {
  BusChecks::StuckLines data;
  BusChecks::StuckLines address;
  BusChecks::ControlBusVerificationResult control;
  BusChecks::ResetButtonTestResult reset;
  bool resetRun;  // false with an Expansion Interface alone: `reset` is then a filler

  // The control lines as they were read, before what a Rev A holds by
  // design was taken out of `control` (RevisionHints.h): for the evidence,
  // which is about what the lines do and not about what is forgiven.
  BusChecks::StuckLines controlAsRead;
  bool heldAsRevA;     // the board is set to Rev A and holds RAS*, CAS* or MUX: not counted
  bool looksLikeRevA;  // it is not set to Rev A and holds exactly those three

  // Whether TEST* read HIGH once the harness had let go of it, and how many
  // of the CONFIRM_LOOPS samples read LOW.
  TestOutcome testRelease;
  uint16_t releaseLowSamples;

  // Lines that follow each other (Crosstalk.h). OFF: the check is not in this
  // build. SKIPPED: lines are stuck, and a stuck line follows nothing or
  // everything. `crosstalk` is valid when DONE.
  enum class CrosstalkRun : uint8_t { OFF, SKIPPED, DONE };
  CrosstalkRun crosstalkRun;
  Crosstalk::Result crosstalk;

  // The two states a build without the check never has. Asked this way,
  // such a build carries none of the code that reports them.
  bool crosstalkDone() const {
    return HARNESS_EXPERIMENTAL != 0 && crosstalkRun == CrosstalkRun::DONE;
  }
  bool crosstalkSkipped() const {
    return HARNESS_EXPERIMENTAL != 0 && crosstalkRun == CrosstalkRun::SKIPPED;
  }

  // Pairs of lines were found. The check is experimental (config.h): that is
  // INCONCLUSIVE, not FAIL, until it has been confirmed on a machine that is
  // known to be good.
  TestOutcome crosstalkOutcome() const {
    return crosstalkDone() && crosstalk.count > 0 ? TestOutcome::INCONCLUSIVE : TestOutcome::PASS;
  }
};

DiagnosticConsole::DiagnosticConsole(bool launchedFromMenu) : ConsoleScreen() {
  _launchedFromMenu = launchedFromMenu;
  _ready = false;
  _aborted = false;
  _testHeldLow = false;
  _modelRunning = false;
  _plan = Target::busCheckPlan(Target::Kind::UNKNOWN);
  _failed = false;

  setTitleF(F("Bus Check"));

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
  StatusLed::off();

  // Restart Model1 when leaving diagnostic screen (never begin(2): see
  // exitLowLevelMode()).
  exitLowLevelMode();
  // The library has just made TEST* an output driving HIGH. Against a line
  // that something holds LOW that is a short: let it go again. The bus stays
  // refused (BusScope.h) until a Bus Check finds the line free.
  if (_testHeldLow) {
    Model1LowLevel::configWriteTEST(INPUT);
    Model1LowLevel::writeTEST(LOW);
  }

  // Call parent implementation
  ConsoleScreen::close();
}

// The end of a run that could not take the bus: the message's last lines, no
// automatic continuation, and TEST* let go.
//
// Returning to the screen loop matters. An endless loop here once left the
// buttons dead with only a power cycle as the way out, and it was reachable
// without any action, because the welcome screen forwards here by itself. The
// auto-forward timer is not armed either: it would show the error for five
// seconds and then move on to hardware detection, which takes the bus that
// has just failed its check. After an abort the next screen is the main menu
// (see actionTaken), where the diagnostic can be run again.
//
// testWasDriven: the pin is an output driving LOW, so the Z80 is held off its
// bus until it is driven HIGH and released.
// lowSamples: how many of the CONFIRM_LOOPS samples of the pin read LOW, for
// the log.
// The start of an abort, before its text: TEST* is let go - driven HIGH
// first if the harness drives it, so the Z80 is not held off its bus while
// the text prints - and the text begins a clean page, which waits for a
// button: printed in the run's auto-clear, its first lines were cleared on
// a panel of twelve lines or fewer.
void DiagnosticConsole::_beginAbort(bool testWasDriven) {
  if (testWasDriven) {
    Model1LowLevel::writeTEST(HIGH);
  }
  Model1LowLevel::configWriteTEST(INPUT);
  Paging::newPage(*this);
  setPagingMode(PAGING_WAIT_BUTTON);
}

void DiagnosticConsole::_abortBusTests(bool testWasDriven, uint16_t lowSamples) {
  println();
  setInk(*this, Ink::FAIL);
  println(F("*** BUS TESTS ABORTED ***"));
  setInk(*this, Ink::TEXT);
  printWrapped(*this, F("Fix, then run Bus Check from the main menu."));
  println();
  setInk(*this, Ink::YELLOW);
  printWrapped(*this, Text::pressForMainMenu());

  _autoForward.cancel();
  _aborted = true;
  _testHeldLow = !testWasDriven;  // TEST* was let go in _beginAbort()

  Globals.logger.errF(testWasDriven
                          ? F("Diag: TEST* pin does not read LOW when driven (%u of %u LOW)")
                          : F("Diag: TEST* LOW before the harness drives it (%u of %u LOW)"),
                      lowSamples, BusChecks::CONFIRM_LOOPS);
  Globals.logger.errF(F("Diag: RESULT ABORTED"));
  Globals.setLastOutcome(TestArea::BUS_CHECK, TestOutcome::FAIL);  // as the LED shows it

  // For the diagnosis: which of the two it was. Nothing else was asked.
  Probes::Findings findings;
  findings.clear();
  ProbeEvidence::ofTestAtRest(!testWasDriven, findings);
  if (testWasDriven) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH), false);
  }
  Globals.recordEvidence(findings, F("bus check"), TestArea::BUS_CHECK);
}

namespace BusChecks {

// One bus in the log: its masks, and when a line is stuck the names of the
// lines, as the screen shows them.
static void logStuckLines(const __FlashStringHelper* bus, const StuckLines& lines, uint8_t width,
                          LineList::Namer namer) {
  if (!lines.any()) {
    Globals.logger.infoF(F("Diag: %S stuckHigh=0000 stuckLow=0000"), bus);
    return;
  }
  Globals.logger.errF(F("Diag: %S stuckHigh=%04X stuckLow=%04X"), bus, lines.stuckHigh,
                      lines.stuckLow);

  const uint8_t columns = 60;
  char text[columns + LineList::MAX_NAME_LENGTH + 2];
  for (uint8_t level = 0; level < 2; level++) {
    const uint16_t mask = level == 0 ? lines.stuckHigh : lines.stuckLow;
    for (uint8_t from = 0; mask != 0 && from < width;) {
      from = LineList::format(namer, mask, width, from, columns, text);
      Globals.logger.errF(F("Diag: %S stuck %S: %s"), bus, level == 0 ? F("HIGH") : F("LOW"), text);
    }
  }
}

}  // namespace BusChecks

// What the three bus checks found, for the log. Called with the bus given
// back. A bus is one line when nothing is stuck, and names its lines when
// something is - the names the screen shows.
void DiagnosticConsole::_logBusResults(const Results& results) {
  BusChecks::logStuckLines(F("data"), results.data, 8, LineList::dataLineName);
  BusChecks::logStuckLines(F("address"), results.address, 16, LineList::addressLineName);
  BusChecks::logStuckLines(F("control"), results.control.lines, ControlLines::COUNT,
                           BusChecks::controlLineName);
  if (results.heldAsRevA) {
    // The masks above are what is counted, without the three; these are
    // what was read, which the ledger keeps.
    Globals.logger.infoF(F("Diag: RAS*, CAS*, MUX held by the board, as a Rev A does - not "
                           "counted (read stuckHigh=%04X stuckLow=%04X)"),
                         results.controlAsRead.stuckHigh, results.controlAsRead.stuckLow);
  }
  if (results.looksLikeRevA) {
    Globals.logger.warnF(F(
        "Diag: RAS*, CAS* HIGH and MUX LOW is what a Rev A holds - set Board Rev if this is one"));
  }
  if (results.control.intLow) {
    Globals.logger.warnF(F("Diag: INT* reads LOW - %S"),
                         Globals.getTarget() == Target::Kind::MODEL_I
                             ? F("held, and Target has no Expansion Interface")
                             : F("normal with an Expansion Interface"));
  }
  if (results.control.intAckLow) {
    Globals.logger.warnF(F("Diag: INT_ACK* reads LOW while the bus is held - expected HIGH"));
  }

  // The pairs of lines that follow each other, by name as on the screen.
  if (results.crosstalkSkipped()) {
    Globals.logger.warnF(F("Diag: crosstalk not run, lines are stuck"));
  } else if (results.crosstalkDone()) {
    const Crosstalk::Result& crosstalk = results.crosstalk;
    for (uint8_t i = 0; i < crosstalk.count; i++) {
      char a[LineList::MAX_NAME_LENGTH + 1];
      char b[LineList::MAX_NAME_LENGTH + 1];
      BusChecks::crosstalkLineName(crosstalk.pairs[i].a, a);
      BusChecks::crosstalkLineName(crosstalk.pairs[i].b, b);
      Globals.logger.warnF(F("Diag: crosstalk %s - %s"), a, b);
    }
    const __FlashStringHelper* summary =
        F("Diag: crosstalk pairs=%u more=%S notJudged data=%02X address=%04X control=%03X");
    const __FlashStringHelper* more = crosstalk.more ? F("Yes") : F("No");
    if (crosstalk.count == 0) {
      Globals.logger.infoF(summary, crosstalk.count, more, crosstalk.idleLow.data,
                           crosstalk.idleLow.address, crosstalk.idleLow.control);
    } else {
      Globals.logger.warnF(summary, crosstalk.count, more, crosstalk.idleLow.data,
                           crosstalk.idleLow.address, crosstalk.idleLow.control);
    }
  }

  // Whether the bus went back to the Z80, with what was read.
  const __FlashStringHelper* format = F("Diag: TEST* release %S (%u of %u LOW)");
  const __FlashStringHelper* verdict = Text::outcomeWord(results.testRelease);
  if (results.testRelease == TestOutcome::PASS) {
    Globals.logger.infoF(format, verdict, results.releaseLowSamples, BusChecks::CONFIRM_LOOPS);
  } else if (results.testRelease == TestOutcome::INCONCLUSIVE) {
    Globals.logger.warnF(format, verdict, results.releaseLowSamples, BusChecks::CONFIRM_LOOPS);
  } else {
    Globals.logger.errF(format, verdict, results.releaseLowSamples, BusChecks::CONFIRM_LOOPS);
  }
}

// One step of the run on screen: its label, then " done" when it returns.
void DiagnosticConsole::_beginStep(const __FlashStringHelper* label, uint8_t progress) {
  print(label);
  setProgressValue(progress);
}

void DiagnosticConsole::_endStep(uint8_t progress) {
  println(F(" done"));
  setProgressValue(progress);
}

void DiagnosticConsole::_printSectionTitle(const __FlashStringHelper* title) {
  setInk(*this, Ink::TEXT);
  println(title);
}

void DiagnosticConsole::_printPass() {
  setInk(*this, Ink::PASS);
  println(F("  PASS"));
}

// Prints `label` and the names of the lines in `mask`, each with its own
// name ("A1, A2, A12"). A list too long for the display continues on indented
// lines and is cut between names. Prints nothing for an empty mask.
void DiagnosticConsole::_printLineList(const __FlashStringHelper* label, uint16_t mask,
                                       uint8_t width, LineList::Namer namer) {
  if (mask == 0) {
    return;
  }
  // Characters per display line, and the room the buffer has for one.
  const uint8_t maxColumns = 60;
  char text[maxColumns + LineList::MAX_NAME_LENGTH + 2];
  const uint16_t displayColumns = _getContentWidth() / 6;
  const uint8_t columns = displayColumns < maxColumns ? (uint8_t)displayColumns : maxColumns;
  const uint8_t indent = 4;
  const uint8_t labelLength = (uint8_t)strlen_P((PGM_P)label);

  print(label);
  uint8_t room = columns > labelLength ? (uint8_t)(columns - labelLength) : 0;
  uint8_t from = 0;
  while (from < width) {
    from = LineList::format(namer, mask, width, from, room, text);
    println(text);
    if (from < width) {
      print(F("    "));
      room = columns > indent ? (uint8_t)(columns - indent) : 0;
    }
  }
}

// Buttons count once the run has said what it found: a press before it,
// in the moment before the screen has said what it is, would skip it.
void DiagnosticConsole::_executeOnce() {
  _run();
  _ready = true;
}

void DiagnosticConsole::_run() {
  cls();
  setTextSize(1);
  setInk(*this, Ink::TEXT);
  println(F("Running Bus Check..."));
  printWrapped(*this, F("Then: press RESET on the Model I when asked to."));
  println();

  setProgressValue(0);
  if (busMustNotBeTaken(F("bus check"))) {
    // Every step of this check drives a line.
    setInk(*this, Ink::FAIL);
    printWrapped(*this, F("Not run: the target is the outward connector of an Expansion "
                          "Interface, where the harness must not drive the bus. Target in the "
                          "main menu says what is on the cable."));
    println();
    setInk(*this, Ink::YELLOW);
    printWrapped(*this, Text::pressForMainMenu());
    Globals.logger.errF(F("Diag: RESULT SKIPPED bus must not be taken"));
    Globals.clearLastOutcome(TestArea::BUS_CHECK);
    _aborted = true;  // the next screen is the main menu
    return;
  }
  StatusLed::working();
  Globals.logger.infoF(F("Diag: START from=%S target=%S board=%S"),
                       _launchedFromMenu ? F("menu") : F("boot"), Globals.getTargetString(),
                       Globals.getBoardRevisionString());

  // While the checks run, a full page is cleared and the run goes on: this
  // screen holds the Model I's bus without DRAM refresh and must not stop
  // there for a button.
  const ConsolePagingMode pagingAtEntry = getPagingMode();
  setAutoClearPaging(*this);

  _plan = Target::busCheckPlan(Globals.getTarget());
  if (_plan.listenForZ80) {
    _listenForModel1();
  } else {
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("Expansion Interface alone: no Z80 to listen for, no RESET to "
                          "press; INT*, WAIT* and TEST* are read with the harness's pull-ups."));
    Globals.logger.infoF(F("Diag: target %S, without the Model I's steps"),
                         Globals.getTargetString());
  }
  if (!_checkTestInactive() || !_activateTest()) {
    return;  // aborted: the reason is on screen and in the log, TEST* is let go
  }

  // DRAM is not refreshed while this screen holds the bus, so nothing is
  // logged in between: what the checks found is logged once the bus is back.
  Results results;
  _runBusChecks(results);
  _releaseTest(results);
  _logBusResults(results);
  _recordHeldLines(results);
  _runResetButtonCheck(results);

  // The results are read, not watched. Run from the menu, a full page waits
  // for a button. At boot it waits as long as the boot chain allows, and
  // moves on by itself - unless something failed: then it waits for a
  // button there too.
  setPagingMode(_launchedFromMenu || _overallOf(results) == TestOutcome::FAIL ? PAGING_WAIT_BUTTON
                                                                              : pagingAtEntry);
  _recordEvidence(results);
  // The verdict before the pages - LED, menu mark and the RESULT line: a
  // full page waits for a button, and they would wait with it. Nothing is
  // logged while the results print, so the log's order is as it was.
  const TestOutcome overall = _announceOverall(results);
  _printResults(results);
  _printOverall(results, overall);
  _finish(overall);
}

// The lines found held, for the screens that would drive them (HeldLines.h).
// What a Rev A holds is left out, set or not: `control` no longer has it when
// the board is set to Rev A, and looksLikeRevA says it is exactly those three.
void DiagnosticConsole::_recordHeldLines(const Results& results) {
  Globals.setHeldLines(HeldLines::of(
      results.address.stuckHigh, results.address.stuckLow, (uint8_t)results.data.stuckHigh,
      (uint8_t)results.data.stuckLow, results.control.lines.stuckHigh,
      results.control.lines.stuckLow, results.looksLikeRevA));
}

// Whether the start goes on to hardware detection from here: not after an
// abort, not where Target says so, and not when Bus Check found a line held
// that detection would drive for as long as it runs.
bool DiagnosticConsole::_detectionFollows() const {
  return !_launchedFromMenu && !_aborted &&
         Target::hardwareDetectionFollows(Globals.getTarget(), _failed) &&
         HeldLines::drivenHeld(Globals.getHeldLines(), false).bus == HeldLines::Bus::NONE;
}

// What INT* low means here. With an Expansion Interface it asks for its
// clock's interrupt; Target saying there is none makes it a line held low,
// which Diagnosis counts (_recordEvidence).
const __FlashStringHelper* DiagnosticConsole::_intLowText() const {
  return Globals.getTarget() == Target::Kind::MODEL_I
             ? F("INT* is LOW and Target says there is no Expansion Interface: held low, and "
                 "Diagnosis counts it.")
             : F("INT* is LOW: normal with an Expansion Interface attached. Without one, it is "
                 "held low.");
}

// What the run found, line by line, for the diagnosis.
void DiagnosticConsole::_recordEvidence(const Results& results) {
  Probes::Findings findings;
  findings.clear();
  ProbeEvidence::ofTestAtRest(false, findings);  // or the run would have been aborted
  const ProbeEvidence::BusCheck found = {(uint8_t)results.data.stuckHigh,
                                         (uint8_t)results.data.stuckLow,
                                         results.address.stuckHigh,
                                         results.address.stuckLow,
                                         results.controlAsRead.stuckHigh,
                                         results.controlAsRead.stuckLow,
                                         results.control.intLow,
                                         results.control.intAckLow,
                                         false,
                                         _plan.judgeIntAck};
  // INT* low is held against the machine only where Target says there is
  // no Expansion Interface: an interface that asks reads the same. The
  // Rev G table, the one for a Model I alone, has a class for it (J4). A
  // target not set stays as before: it may be either.
  ProbeEvidence::ofBusCheck(found, Globals.getTarget() == Target::Kind::MODEL_I, findings);
  // SYS_RES* low from the start, with no press seen, is a line held low.
  if (results.resetRun) {
    ProbeEvidence::ofSysRes(results.reset.outcome == TestOutcome::FAIL && !results.reset.pressSeen,
                            findings);
  }
  Globals.recordEvidence(findings, F("bus check"), TestArea::BUS_CHECK);
}

// TEST* must not be asserted before the harness asserts it. False when it
// is: the run has been aborted.
namespace {

// RAS*, RD* and the address lines, read and nothing else.
struct BusListener {
  bool ras() {
    return Model1LowLevel::readRAS() != 0;
  }
  bool rd() {
    return Model1LowLevel::readRD() != 0;
  }
  uint16_t address() {
    return Model1LowLevel::readAddressBus();
  }
};

}  // namespace

// Before anything is driven: is a Model I running at the other end? The two
// lines are inputs here - open() has stopped the library - and stay inputs.
// The answer does not decide what is tested. It is what the texts further
// down start from when lines are stuck: a machine that is off reads like a
// board full of faults.
void DiagnosticConsole::_listenForModel1() {
  setInk(*this, Ink::STEP);
  print(F("Listening for the Model I..."));

  ControlLines::release(ControlLine::RAS);
  ControlLines::release(ControlLine::RD);
  BusListener listener;
  const Presence::Activity activity = Presence::listen(listener, Presence::SAMPLES);
  _modelRunning = Presence::running(activity);

  const __FlashStringHelper* format =
      F("Diag: Model I %S (RAS* edges=%u RD* edges=%u in %u samples)");
  if (_modelRunning) {
    println(F(" running"));
    Globals.logger.infoF(format, F("running"), activity.rasEdges, activity.rdEdges,
                         activity.samples);
    // Lines that move are not a CPU that works. The ROM's keyboard scan is:
    // for the diagnosis, which has nothing else to say about the Z80.
    const SeenWorking::Scan scan =
        SeenWorking::listenForKeyboardScan(listener, SeenWorking::SCAN_SAMPLES);
    Globals.logger.infoF(F("Diag: keyboard scan %S (reads=%u elsewhere=%u in %u samples)"),
                         SeenWorking::romScansKeyboard(scan) ? F("heard") : F("not heard"),
                         scan.reads, scan.strays, SeenWorking::SCAN_SAMPLES);
    if (SeenWorking::romScansKeyboard(scan)) {
      Globals.noteMachineRan(F("keyboard scan on the bus"));
    }
    return;
  }
  setInk(*this, Ink::WARN);
  println(F(" no activity"));
  printWrapped(*this,
               F("Nothing moves on RAS* or RD*: the Model I is off, not connected, held in "
                 "reset, or its CPU does not run. The checks go on."),
               2);
  Globals.logger.warnF(format, F("not seen"), activity.rasEdges, activity.rdEdges,
                       activity.samples);
}

bool DiagnosticConsole::_checkTestInactive() {
  setInk(*this, Ink::STEP);
  print(F("Checking TEST*..."));

  // First, check if TEST signal is already active (it shouldn't be). The
  // line's pull-up is on the main board; without one the Mega's own stands
  // in, or the line would read whatever it likes.
  Model1LowLevel::configWriteTEST(INPUT);
  Model1LowLevel::writeTEST(_plan.sharedPullUps ? HIGH : LOW);
  delay(BusChecks::SETTLE_DELAY);

  // Confirm across many samples rather than deciding on one read. This is a
  // floating input when no Model I is attached, so a single sample makes the
  // outcome a coin toss.
  const uint16_t lowSamples = BusChecks::testLowSamples();
  if (lowSamples >= BusChecks::CONFIRM_LOOPS) {
    StatusLed::show(TestOutcome::FAIL);
    setInk(*this, Ink::FAIL);
    println(F(" FAILED"));
    _beginAbort(false);
    setInk(*this, Ink::FAIL);
    printWrapped(
        *this,
        F("ABORTED: TEST* reads LOW before the harness drives it. The bus cannot be taken."));
    println();
    setInk(*this, Ink::TEXT);
    if (_modelRunning) {
      // With TEST* LOW at the Model I its CPU would be off the bus and
      // nothing would have moved: the LOW is on the harness's side.
      printWrapped(*this, F("The Model I runs, so its own TEST* is not LOW: the harness's pin "
                            "does not reach it. Check TEST* on the cable and the shield."));
    } else {
      printWrapped(*this, Text::isModelIOn());
      println(F("Other causes:"));
      printWrapped(*this, F("- Expansion device holds TEST*"));
      printWrapped(*this, F("- TEST* shorted to GND"));
    }
    _abortBusTests(false, lowSamples);  // the pin was never driven
    return false;
  }
  println(F(" OK (HIGH)"));
  setProgressValue(2);
  return true;
}

// Asserts TEST* and reads the pin back. False when it does not read LOW: the
// run has been aborted. On true the harness holds the bus.
bool DiagnosticConsole::_activateTest() {
  setInk(*this, Ink::STEP);
  print(F("Taking the bus (TEST* LOW)..."));
  Model1LowLevel::configWriteTEST(OUTPUT);
  Model1LowLevel::writeTEST(LOW);  // Activate TEST signal (active low - BUSREQ)
  delay(BusChecks::SETTLE_DELAY);

  // Read the pin back. This is the harness reading its own output: it shows
  // that the pin went LOW, which a short to +5 V or a dead pin would prevent.
  // It cannot show that the line reaches the Z80 or that the Z80 let go of
  // the bus (BUSACK is not on the connector), and the text does not claim so.
  const uint16_t lowSamples = BusChecks::testLowSamples();
  if (lowSamples < BusChecks::TEST_ACTIVE_SAMPLES) {
    StatusLed::show(TestOutcome::FAIL);
    setInk(*this, Ink::FAIL);
    println(F(" FAILED"));
    _beginAbort(true);
    setInk(*this, Ink::FAIL);
    printWrapped(*this, F("ABORTED: the TEST* pin does not read LOW when driven LOW."));
    println();
    setInk(*this, Ink::TEXT);
    println(F("Possible causes:"));
    printWrapped(*this, F("- TEST* shorted to +5V"));
    printWrapped(*this, F("- Mega pin 47 or shield trace"));
    _abortBusTests(true, lowSamples);  // the pin drives LOW: release the Z80
    return false;
  }
  println(F(" OK (pin LOW)"));
  setProgressValue(5);
  return true;
}

// The checks that need the bus. TEST* is asserted.
void DiagnosticConsole::_runBusChecks(Results& results) {
  setInk(*this, Ink::STEP);
  _beginStep(F("Testing data bus..."), 10);
  results.data = BusChecks::verifyDataBus();
  _endStep(25);

  _beginStep(F("Testing address bus..."), 30);
  results.address = BusChecks::verifyAddressBus();
  _endStep(45);

  _beginStep(F("Testing control signals..."), 50);
  results.control = BusChecks::verifyControlBus(_plan);
  // A Rev A keeps driving RAS* and CAS* high and MUX low with TEST* held
  // (docs/constraints.md, section 19). On a board set to Rev A that is how
  // it is built and no fault; on any other it is three stuck lines, and a
  // reason to ask whether the setting is right.
  results.controlAsRead = results.control.lines;
  const bool setToRevA = Globals.getBoardRevision() == BoardRevision::REV_A;
  results.heldAsRevA = setToRevA && RevisionHints::forgiveRevA(results.control.lines.stuckHigh,
                                                               results.control.lines.stuckLow);
  results.looksLikeRevA =
      !setToRevA && RevisionHints::showsRevAPattern(results.control.lines.stuckHigh,
                                                    results.control.lines.stuckLow);
  _endStep(65);

  // Lines that follow each other. Experimental (config.h): not yet proven on
  // a machine that is known to be good.
  results.crosstalkRun = Results::CrosstalkRun::OFF;
  results.crosstalk.count = 0;
  results.crosstalk.more = false;
  if (HARNESS_EXPERIMENTAL != 0) {
    if (results.data.any() || results.address.any() || results.control.lines.any()) {
      results.crosstalkRun = Results::CrosstalkRun::SKIPPED;
    } else {
      _beginStep(F("Testing crosstalk..."), 70);
      BusChecks::verifyCrosstalk(results.crosstalk);
      results.crosstalkRun = Results::CrosstalkRun::DONE;
      _endStep(85);
    }
  }
}

// The bus tests are done, so the bus goes back to the Z80 here - before
// everything that waits on the operator. The reset-button test only
// reads SYS_RES*, which needs no bus, and with the bus released a press
// of RESET restarts the Model I instead of acting on a halted Z80. The
// results that follow can wait at a paging prompt for as long as they
// like. DRAM is not refreshed while this screen holds the bus.
//
// Then it is checked that the bus did go back: the pin is made an input and
// the line is read. The Model I pulls TEST* up (R58, 4.7k), so a line that
// has been released reads HIGH every time. The rule is that of the check
// before the run (outcomeOfReleasedLine): LOW every time is a FAIL - the Z80
// is still held off its bus - and a line that reads both levels floats, which
// is what the pin does with no Model I attached: INCONCLUSIVE.
void DiagnosticConsole::_releaseTest(Results& results) {
  print(F("Releasing TEST*..."));
  Model1LowLevel::configWriteTEST(OUTPUT);
  Model1LowLevel::writeTEST(HIGH);  // Deactivate TEST signal (release BUSREQ)
  delay(BusChecks::SETTLE_DELAY);

  Model1LowLevel::configWriteTEST(INPUT);
  // No pull-up: what is read is the line, not the Mega - unless there is no
  // main board to pull it up, where the Mega's own has to.
  Model1LowLevel::writeTEST(_plan.sharedPullUps ? HIGH : LOW);
  delay(BusChecks::SETTLE_DELAY);
  results.releaseLowSamples = BusChecks::testLowSamples();
  results.testRelease = outcomeOfReleasedLine(results.releaseLowSamples, BusChecks::CONFIRM_LOOPS);

  if (results.testRelease == TestOutcome::FAIL) {
    // Something holds the line LOW. The pin stays an input: driving it HIGH
    // against that would be a short. The next screen is the main menu, as
    // after an abort, because nothing that takes the bus can work.
    _aborted = true;
    _testHeldLow = true;
    setInk(*this, Ink::FAIL);
    println(F(" FAILED"));
    setInk(*this, Ink::STEP);
    return;
  }

  // Back to how the library leaves the line while it is idle: driven HIGH.
  // The level first, so that the pin never drives LOW on the way.
  Model1LowLevel::writeTEST(HIGH);
  Model1LowLevel::configWriteTEST(OUTPUT);
  println(results.testRelease == TestOutcome::PASS ? F(" OK (released)") : F(" ? (floating)"));
}

// The one check that needs the operator, and no bus.
void DiagnosticConsole::_runResetButtonCheck(Results& results) {
  results.resetRun = _plan.resetButton;
  if (!results.resetRun) {
    // No button to press. Neither a pass nor a fault: it does not count.
    results.reset.outcome = TestOutcome::PASS;
    results.reset.pressSeen = false;
    Globals.logger.infoF(F("Diag: reset not run, no Model I"));
    return;
  }
  print(F("Testing reset button..."));
  setProgressValue(87);    // Starting reset button test
  StatusLed::attention();  // the operator is asked to press RESET
  results.reset = BusChecks::verifyResetButton(*this);
  println();

  // FAIL has two causes, and the result says which: without a press that
  // was seen, SYS_RES* was LOW from the start.
  const unsigned int waitMs = (unsigned int)BusChecks::RESET_WAIT_MS;
  switch (results.reset.outcome) {
    case TestOutcome::PASS:
      Globals.logger.infoF(F("Diag: reset PASS"));
      break;
    case TestOutcome::INCONCLUSIVE:
      Globals.logger.warnF(F("Diag: reset INCONCLUSIVE, no press within %u ms"), waitMs);
      break;
    case TestOutcome::FAIL:
      Globals.logger.errF(results.reset.pressSeen
                              ? F("Diag: reset FAIL, not released within %u ms")
                              : F("Diag: reset FAIL, SYS_RES* LOW from the start for %u ms"),
                          waitMs);
      break;
  }
}

// A section per check, and what the run did not check.
void DiagnosticConsole::_printResults(const Results& results) {
  setProgressValue(90);  // All tests complete, starting results
  cls();

  _printSectionTitle(F("Data Bus Results:"));
  if (results.data.any()) {
    setInk(*this, Ink::FAIL);
    _printLineList(F("  Stuck HIGH: "), results.data.stuckHigh, 8, LineList::dataLineName);
    _printLineList(F("  Stuck LOW: "), results.data.stuckLow, 8, LineList::dataLineName);
  } else {
    _printPass();
  }

  _printSectionTitle(F("Address Bus Results:"));
  if (results.address.any()) {
    setInk(*this, Ink::FAIL);
    _printLineList(F("  Stuck HIGH: "), results.address.stuckHigh, 16, LineList::addressLineName);
    _printLineList(F("  Stuck LOW: "), results.address.stuckLow, 16, LineList::addressLineName);
  } else {
    _printPass();
  }

  _printSectionTitle(F("Control Bus Results:"));
  if (results.control.lines.any()) {
    setInk(*this, Ink::FAIL);
    _printLineList(F("  Stuck HIGH: "), results.control.lines.stuckHigh, ControlLines::COUNT,
                   BusChecks::controlLineName);
    _printLineList(F("  Stuck LOW: "), results.control.lines.stuckLow, ControlLines::COUNT,
                   BusChecks::controlLineName);
    // Not part of the failure, but worth knowing next to it.
    setInk(*this, Ink::WARN);
    if (results.control.intLow) {
      printWrapped(*this, _intLowText(), 2);
    }
    if (results.control.intAckLow) {
      printWrapped(*this, F("INT_ACK* is LOW (expected HIGH)"), 2);
    }
  } else if (results.control.intLow || results.control.intAckLow) {
    if (results.control.intLow) {
      setInk(*this, Ink::WARN);
      println(F("  INCONCLUSIVE (INT* is LOW)"));
      setInk(*this, Ink::TEXT);
      printWrapped(*this, _intLowText(), 2);
    }
    if (results.control.intAckLow) {
      setInk(*this, Ink::WARN);
      println(F("  INCONCLUSIVE (INT_ACK* is LOW)"));
      setInk(*this, Ink::TEXT);
      printWrapped(*this,
                   F("INT_ACK* should read HIGH while the Z80 is off its bus. Check the line "
                     "for a short to GND, then the gate that drives it (Z73 on US boards)."),
                   2);
    }
  } else {
    _printPass();
  }
  if (results.heldAsRevA) {
    setInk(*this, Ink::TEXT);
    printWrapped(*this,
                 F("RAS*, CAS* and MUX are held by the board, as a Rev A does: not counted."), 2);
  }
  if (results.looksLikeRevA) {
    setInk(*this, Ink::WARN);
    printWrapped(*this,
                 F("RAS*, CAS* HIGH and MUX LOW is what a Rev A board holds. If this is "
                   "one, set Board Rev: it is then no fault."),
                 2);
  }

  if (results.crosstalkDone()) {
    _printSectionTitle(F("Crosstalk Results:"));
    const Crosstalk::Result& crosstalk = results.crosstalk;
    if (crosstalk.count == 0) {
      _printPass();
    } else {
      setInk(*this, Ink::WARN);
      println(F("  INCONCLUSIVE (lines follow)"));
      for (uint8_t i = 0; i < crosstalk.count; i++) {
        char name[LineList::MAX_NAME_LENGTH + 1];
        print(F("    "));
        BusChecks::crosstalkLineName(crosstalk.pairs[i].a, name);
        print(name);
        print(F(" - "));
        BusChecks::crosstalkLineName(crosstalk.pairs[i].b, name);
        println(name);
      }
      if (crosstalk.more) {
        println(F("    and more"));
      }
      setInk(*this, Ink::TEXT);
      printWrapped(*this,
                   F("The two lines of a pair went LOW together, every time one of them was "
                     "pulled LOW: they may be bridged. This check is experimental. Confirm it "
                     "on a machine that is known to be good."),
                   2);
    }
    // Lines that were LOW before anything was pulled cannot show that they
    // follow another, and were left out.
    setInk(*this, Ink::TEXT);
    _printLineList(F("  Not judged, LOW: "), crosstalk.idleLow.data, 8, LineList::dataLineName);
    _printLineList(F("  Not judged, LOW: "), crosstalk.idleLow.address, 16,
                   LineList::addressLineName);
    _printLineList(F("  Not judged, LOW: "), crosstalk.idleLow.control, ControlLines::COUNT,
                   BusChecks::controlLineName);
  }

  _printSectionTitle(F("TEST* Release:"));
  if (results.testRelease == TestOutcome::FAIL) {
    setInk(*this, Ink::FAIL);
    println(F("  FAIL (still LOW)"));
    setInk(*this, Ink::TEXT);
    printWrapped(*this,
                 F("TEST* reads LOW after the harness let go of it: the Z80 is still held off "
                   "its bus. Check TEST* for a short to GND and for an expansion device that "
                   "holds it."),
                 2);
  } else if (results.testRelease == TestOutcome::INCONCLUSIVE) {
    setInk(*this, Ink::WARN);
    println(F("  INCONCLUSIVE (floating)"));
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("TEST* read both HIGH and LOW once it was let go: nothing pulls it up."),
                 2);
    printWrapped(*this, Text::isModelIOn(), 2);
  } else {
    _printPass();
  }

  _printSectionTitle(F("Reset Button Test:"));
  if (!results.resetRun) {
    setInk(*this, Ink::TEXT);
    println(F("  not run (no Model I)"));
  } else if (results.reset.outcome == TestOutcome::FAIL && results.reset.pressSeen) {
    // The press was seen, the release was not.
    setInk(*this, Ink::FAIL);
    println(F("  FAIL (not released)"));
    setInk(*this, Ink::TEXT);
    printWrapped(*this,
                 F("RESET held over 5 s, or SYS_RES* is stuck. Re-run and release promptly."), 2);
  } else if (results.reset.outcome == TestOutcome::FAIL) {
    // SYS_RES* was LOW before the prompt and stayed LOW.
    setInk(*this, Ink::FAIL);
    println(F("  FAIL (SYS_RES* LOW)"));
    setInk(*this, Ink::TEXT);
    printWrapped(*this,
                 F("SYS_RES* stayed LOW for 5 s from before the prompt: RESET is held, or its "
                   "switch or line is stuck."),
                 2);
  } else if (results.reset.outcome == TestOutcome::INCONCLUSIVE) {
    // Inconclusive: timeout, but not a hardware issue
    setInk(*this, Ink::WARN);
    println(F("  INCONCLUSIVE (timeout)"));
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("RESET was not pressed within 5 s."), 2);
  } else {
    // Test completed successfully
    _printPass();
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("SYS_RES* went LOW on the press, HIGH on release."), 2);
  }

  // What this run did not check, so that a PASS is not read as more than it is.
  setInk(*this, Ink::TEXT);
  println(F("Not checked:"));
  if (results.crosstalkDone()) {
    // Neither of the two is pulled LOW, so nothing shows one following the
    // other.
    printWrapped(*this, F("A bridge between WR* and OUT*"), 2);
  } else if (results.crosstalkSkipped()) {
    printWrapped(*this, F("Crosstalk (not run: lines are stuck)"), 2);
  } else {
    printWrapped(*this, F("Crosstalk (experimental, not in this build)"), 2);
  }
}

// The verdict of the run: printed, shown on the LED and returned.
// The bus check's verdict: one FAIL fails it, otherwise one INCONCLUSIVE
// makes it inconclusive.
TestOutcome DiagnosticConsole::_overallOf(const Results& results) const {
  return combine(combine(combine(outcomeOf(results.data.any()), outcomeOf(results.address.any())),
                         combine(results.control.outcome(), results.crosstalkOutcome())),
                 combine(results.testRelease, results.reset.outcome));
}

// How many of the checks are inconclusive.
uint8_t DiagnosticConsole::_inconclusiveCount(const Results& results) const {
  return (uint8_t)((results.reset.outcome == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.control.outcome() == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.crosstalkOutcome() == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.testRelease == TestOutcome::INCONCLUSIVE ? 1 : 0));
}

// The verdict where it is kept and looked for: the LED, the menu's mark and
// the one line a captured log is searched for.
TestOutcome DiagnosticConsole::_announceOverall(const Results& results) {
  const TestOutcome overall = _overallOf(results);
  StatusLed::show(overall);
  Globals.setLastOutcome(TestArea::BUS_CHECK, overall);
  _failed = overall == TestOutcome::FAIL;
  const uint8_t inconclusiveCount = _inconclusiveCount(results);
  const __FlashStringHelper* format = F("Diag: RESULT %S inconclusive=%u");
  if (overall == TestOutcome::PASS) {
    Globals.logger.infoF(format, Text::outcomeWord(overall), inconclusiveCount);
  } else if (overall == TestOutcome::INCONCLUSIVE) {
    Globals.logger.warnF(format, Text::outcomeWord(overall), inconclusiveCount);
  } else {
    Globals.logger.errF(format, Text::outcomeWord(overall), inconclusiveCount);
  }
  return overall;
}

void DiagnosticConsole::_printOverall(const Results& results, TestOutcome overall) {
  println();
  setProgressValue(95);  // Final results processing

  // Three states, not two. A test that timed out has not been shown to be
  // good - it has not been shown to be anything. Folded into PASS, the
  // screen would say that no faults were found directly beneath its own
  // "INCONCLUSIVE" line.
  //
  // Four results can be inconclusive: the reset test, which needs an
  // operator to press a button within the timeout; the control bus when INT*
  // reads LOW, which is normal with an Expansion Interface and a fault without
  // one, or when INT_ACK* does; the experimental crosstalk check when it
  // finds a pair; and the release of TEST* when the line floats.
  const uint8_t inconclusiveCount = _inconclusiveCount(results);

  printVerdict(*this, F("RESULT"), overall);
  if (overall == TestOutcome::PASS) {
    printWrapped(*this, results.resetRun
                            ? F("No faults in the data, address, control and reset checks, and "
                                "TEST* was released.")
                            : F("No faults in the data, address and control checks, and TEST* "
                                "was released."));
  } else if (overall == TestOutcome::INCONCLUSIVE) {
    println(F("No faults found;"));
    print(inconclusiveCount);
    println(inconclusiveCount == 1 ? F(" check inconclusive.") : F(" checks inconclusive."));
    printWrapped(*this,
                 F("See the INCONCLUSIVE entries above. To re-run: Bus Check in the main menu."));
  } else {
    // The next step depends on how much is wrong: one line points at that
    // line, several at something they share.
    const BusChecks::StuckLines& control = results.control.lines;
    const uint8_t stuckLines =
        (uint8_t)(BusChecks::lineCount(results.data.stuckHigh | results.data.stuckLow) +
                  BusChecks::lineCount(results.address.stuckHigh | results.address.stuckLow) +
                  BusChecks::lineCount(control.stuckHigh | control.stuckLow));
    if (stuckLines > 1 && !_plan.listenForZ80) {
      printWrapped(*this, F("Several lines are stuck: first make sure the Expansion Interface "
                            "has its power and the connector is seated."));
    } else if (stuckLines > 1 && !_modelRunning) {
      printWrapped(*this, F("Several lines are stuck, and nothing moved on the bus before the "
                            "checks: first make sure the Model I is on and the connector seated."));
    } else if (stuckLines > 1) {
      // The machine was seen running: it is on, and at least part of the
      // cable carries signals.
      printWrapped(*this, F("Several lines are stuck although the Model I runs. Check the "
                            "connector and the cable for the lines above, then the shield."));
    } else if (stuckLines == 1) {
      printWrapped(*this, F("One line is stuck. Check its buffer and trace (see above)."));
    } else if (results.testRelease == TestOutcome::FAIL) {
      println(F("See TEST* Release above."));
    } else {
      println(F("See Reset Button Test above."));
    }
  }
  println();
}

// Where the run leads: back to the menu it was started from, or on to
// hardware detection during boot.
void DiagnosticConsole::_finish(TestOutcome overall) {
  setProgressValue(100);  // All tests complete

  // Where a button leads from here: see actionTaken.
  const bool toMainMenu = !_detectionFollows();
  setInk(*this, Ink::GREEN);
  if (toMainMenu) {
    printWrapped(*this, Text::pressForMainMenu());
  } else {
    printWrapped(*this, F("Press any button for HW Detection."));
  }
  println();

  // Run on request, the result stays until the operator leaves. The same
  // when TEST* was not released. And a FAIL stays on screen until the
  // operator has seen it. At the start, PASS and INCONCLUSIVE move on by
  // themselves: an unattended boot is normally inconclusive, because nobody
  // pressed RESET.
  if (_launchedFromMenu || _aborted || overall == TestOutcome::FAIL) {
    return;
  }

  announceAutoForward(*this);
  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

Screen* DiagnosticConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (!_ready) {
    return nullptr;
  }
  if (action & BUTTON_ANY) {
    // After an abort the bus is not usable, and hardware detection would
    // take it straight away and store what it read. Go to the menu instead;
    // nothing is locked, and the diagnostic can be run again from there.
    // Nor is hardware detection the next step where there is no Model I to
    // ask, where lines are held on a cable with nothing found on it, or
    // where it would drive a line found held: from the menu it asks first.
    if (!_detectionFollows()) {
      if (Screen* back = backToDiagnosis()) {
        return back;
      }
      return makeScreen<MainMenu>();
    }
    return makeScreen<HardwareDetectionConsole>();
  }

  return nullptr;
}
