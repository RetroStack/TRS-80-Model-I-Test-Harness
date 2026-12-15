#ifndef BUS_CHECKS_H
#define BUS_CHECKS_H

// The bus check's work on the pins: the line checks of BusLineCheck.h and
// the crosstalk check of Crosstalk.h run on the Mega's pins, TEST* sampled,
// SYS_RES* waited for, and what was found written to the log. The screen -
// the run's steps, what it prints, the RESET dialogue, the verdict - is
// BusCheckConsole, the one file that includes this.
//
// Nothing here drives TEST*: the screen asserts and releases it
// (assertTestPin() and releaseTestPin(), BusScope.h); testLowSamples() only
// reads it.
//
// The checks themselves, and what they measure with. They are in a namespace
// of their own because the Arduino IDE compiles every screen as one
// translation unit, where a file-scope name is visible to every screen after
// it (docs/constraints.md, section 11).
//
// The functions are static, as they were in BusCheckConsole.cpp, and not
// inline as a header's usually are. Declared inline, GCC weighs them
// otherwise when it inlines, and the code it makes of the run changes
// (releaseSharedLines() went out of line, and _executeOnce() lost 16 bytes):
// the run's timed pulses - DRIVE_PULSE_US, the crosstalk check's 20 and
// 300 us - would move with it. One file includes this, so each is there once.

#include <Arduino.h>
#include <Model1LowLevel.h>

#include "./BoardRevision.h"
#include "./BusLineCheck.h"
#include "./BusScope.h"
#include "./ControlLines.h"
#include "./Crosstalk.h"
#include "./LineList.h"
#include "./Target.h"
#include "./globals.h"

namespace BusChecks {

// The constants of the line checks (BusLineCheck.h), by the names the rest
// of the bus check uses.
constexpr uint16_t SETTLE_DELAY = BusLineCheck::SETTLE_MS;
constexpr uint16_t CONFIRM_DELAY = BusLineCheck::CONFIRM_MS;
constexpr uint16_t CONFIRM_LOOPS = BusLineCheck::CONFIRM_LOOPS;

// How many of the CONFIRM_LOOPS samples must read LOW for the TEST* pin to
// count as driven LOW: nine in ten. The pin is the harness's own output, so a
// healthy one gives all of them; the margin is kept from the original check.
constexpr uint16_t TEST_ACTIVE_SAMPLES = CONFIRM_LOOPS / 10 * 9;
static_assert(TEST_ACTIVE_SAMPLES == 180, "nine in ten of the confirmation samples");

// How long the reset-button test waits at each of its three steps: for a
// button that is already down to be let go, for the press, and for the
// release. The texts of BusCheckConsole.cpp that name the time say "5 s";
// change them together with this value.
constexpr unsigned long RESET_WAIT_MS = 5000;
static_assert(RESET_WAIT_MS == 5000, "the reset-button texts say 5 s");

// How often the wait for the press reads SYS_RES*. A tap of RESET is short:
// on a Rev G the button discharges C57, R65 charges it again, and SYS_RES*
// stays LOW for the press and some 30 to 42 ms more (netlists/revg.md). A
// tap of 50 ms is LOW for less than a poll of 100 ms, which missed it now
// and then, and the step said "RESET: timeout". The countdown counts
// seconds, whatever the poll.
constexpr uint8_t RESET_PRESS_POLL_MS = 5;

// The characters of a list of line names on one line ("D0, D1, A12"), in the
// log and on the widest panel: the buffers the lists are written into hold
// this many, and a narrower panel takes fewer
// (BusCheckConsole::_printLineList()).
constexpr uint8_t LIST_COLUMNS = 60;

// The Mega's pins, as the line checks of BusLineCheck.h ask them.
struct MegaPins {
  // Held high: the bus floats, and the line reads HIGH anyway.
  bool dataReadsHigh(uint8_t line) {
    return (Model1LowLevel::readDataBus() & (uint8_t)(1 << line)) != 0;
  }
  bool addressReadsHigh(uint8_t line) {
    return (Model1LowLevel::readAddressBus() & (uint16_t)(1UL << line)) != 0;
  }
  // Control lines by their position in ControlLine (ControlLine.h).
  bool controlReadsHigh(uint8_t line) {
    return ControlLines::read((ControlLine)line) == HIGH;
  }
  bool controlReadsLow(uint8_t line) {
    return ControlLines::read((ControlLine)line) == LOW;
  }

  // Held low. The line is driven HIGH only for the few microseconds it takes
  // to read it back, then released. A line that cannot be pulled HIGH is
  // shorted to ground or held low by another driver, and holding the pin
  // HIGH against that for the whole confirmation (about 210 ms per line, at
  // every boot) would keep it at its short-circuit current. Pulsed, the pin
  // is driven for about half a percent of the time and the verdict is the
  // same. Level before direction, so the pin never drives its old latch
  // value.
  bool dataLowWhenDriven(uint8_t line) {
    const uint8_t mask = (uint8_t)(1 << line);
    Model1LowLevel::writeDataBus(mask);
    Model1LowLevel::configWriteDataBus(mask);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = (Model1LowLevel::readDataBus() & mask) == 0;
    ControlLines::floatDataBus();
    return low;
  }
  bool addressLowWhenDriven(uint8_t line) {
    const uint16_t mask = (uint16_t)(1UL << line);
    Model1LowLevel::writeAddressBus(mask);
    Model1LowLevel::configWriteAddressBus(mask);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = (Model1LowLevel::readAddressBus() & mask) == 0;
    ControlLines::floatAddressBus();
    return low;
  }
  // Held high: whether the line follows when it is driven LOW, alone and for
  // as long as a sample of the stuck-low test drives HIGH. A resistor that
  // holds it high gives way, and so does a TTL output that drives it HIGH; a
  // short to +5 V does not (RevisionHints.h). No strobe is active. Level
  // before direction: the latch LOW, then the one pin an output.
  bool dataGivesWay(uint8_t line) {
    const uint8_t mask = (uint8_t)(1 << line);
    Model1LowLevel::writeDataBus(0x00);
    Model1LowLevel::configWriteDataBus(mask);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = (Model1LowLevel::readDataBus() & mask) == 0;
    ControlLines::floatDataBus();
    return low;
  }
  // HIGH is the level at which the six strobes are inactive, so the pulse
  // starts no bus cycle. MUX is active HIGH, but it only selects which half
  // of an address the DRAM is given, and moves nothing while RAS* and CAS*
  // are inactive.
  bool controlLowWhenDriven(uint8_t line) {
    const ControlLine controlLine = (ControlLine)line;
    ControlLines::drive(controlLine, HIGH);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = ControlLines::read(controlLine) == LOW;
    ControlLines::release(controlLine);
    return low;
  }

  void floatDataBus() {
    ControlLines::floatDataBus();
  }
  void floatAddressBus() {
    ControlLines::floatAddressBus();
  }
  void releaseBusControl() {
    ControlLines::releaseBusControl();
  }
  void releaseWithPullUp(ControlLine line, bool on) {
    ControlLines::releaseWithPullUp(line, on);
  }
  void releaseDrivenControlLines();
  void pause(uint16_t ms) {
    delay(ms);
  }
};

static uint8_t controlLineName(uint8_t line, char* out) {
  strcpy_P(out, (PGM_P)ControlLines::name((ControlLine)line));
  return (uint8_t)strlen(out);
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

typedef BusLineCheck::StuckLines StuckLines;
typedef BusLineCheck::ControlResult ControlBusVerificationResult;

static StuckLines verifyDataBus() {
  MegaPins pins;
  return BusLineCheck::dataBus(pins);
}

static StuckLines verifyAddressBus() {
  MegaPins pins;
  return BusLineCheck::addressBus(pins);
}

// Of the data lines held high, those that give way when driven LOW: one line
// at a time, each once. TEST* is asserted.
static uint8_t dataGivingWay(uint8_t stuckHigh) {
  MegaPins pins;
  uint8_t gaveWay = 0;
  for (uint8_t line = 0; line < 8; line++) {
    if (((stuckHigh >> line) & 1) != 0 && pins.dataGivesWay(line)) {
      gaveWay = (uint8_t)(gaveWay | (1 << line));
    }
  }
  return gaveWay;
}

// Lets go of every control line the bus check drives: RAS to OUT, INT and
// WAIT.
static void releaseDrivenControlLines() {
  ControlLines::releaseBusControl();
  releaseSharedLines();
}

inline void MegaPins::releaseDrivenControlLines() {
  BusChecks::releaseDrivenControlLines();
}

// ---------------------------------------------------------------------------
// Lines that follow each other (Crosstalk.h), on the pins
// ---------------------------------------------------------------------------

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
        ControlLines::pullUp(line);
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
      ControlLines::drive((ControlLine)(line - Crosstalk::CONTROL_FIRST), LOW);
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
      ControlLines::pullUp((ControlLine)(line - Crosstalk::CONTROL_FIRST));
    }
    delayMicroseconds(CROSSTALK_RELEASE_US);
  }

  void finish() {
    ControlLines::floatDataBus();
    ControlLines::floatAddressBus();
    releaseDrivenControlLines();
    delay(SETTLE_DELAY);
  }
};

static void verifyCrosstalk(const Target::BusCheckPlan& plan, Crosstalk::Result& result) {
  CrosstalkBus bus;
  // Rev A keeps driving RAS*, CAS* and MUX: they are not pulled there. A line
  // that the bus check does not judge, because nothing holds it on this
  // target, is not judged here either.
  Crosstalk::run(bus, Globals.getBoardRevision() == BoardRevision::REV_A,
                 Crosstalk::linesNothingHolds(plan.judgeIntAck), result);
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

static ControlBusVerificationResult verifyControlBus(const Target::BusCheckPlan& plan) {
  MegaPins pins;
  return BusLineCheck::controlBus(pins, plan);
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

// One bus in the log: its masks, and when a line is stuck the names of the
// lines, as the screen shows them.
static void logStuckLines(const __FlashStringHelper* bus, const StuckLines& lines, uint8_t width,
                          LineList::Namer namer) {
  if (!lines.any()) {
    logInfo(TX("Diag: %S stuckHigh=0000 stuckLow=0000"), bus);
    return;
  }
  logErr(TX("Diag: %S stuckHigh=%04X stuckLow=%04X"), bus, lines.stuckHigh, lines.stuckLow);

  char text[LIST_COLUMNS + LineList::MAX_NAME_LENGTH + 2];
  for (uint8_t level = 0; level < 2; level++) {
    const uint16_t mask = level == 0 ? lines.stuckHigh : lines.stuckLow;
    for (uint8_t from = 0; mask != 0 && from < width;) {
      from = LineList::format(namer, mask, width, from, LIST_COLUMNS, text);
      logErr(TX("Diag: %S stuck %S: %s"), bus, level == 0 ? F("HIGH") : F("LOW"), text);
    }
  }
}

}  // namespace BusChecks

#endif  // BUS_CHECKS_H
