#ifndef BUS_SCOPE_H
#define BUS_SCOPE_H

// BusScope: guarded ownership of the Model I bus.
//
// Taking the bus means asserting TEST*. The library call that does it,
// Model1.activateTestSignal(), says whether it took the bus, but it does not
// ask whether TEST* already reads LOW: it asserts the line and refuses only
// when the line still reads HIGH 5 us later. Against a line that something
// else holds LOW it takes a bus that is not free. A caller that carried on
// regardless of a refusal read zeros from a bus it did not own, with one
// library error per byte, and reported them as chip faults.
//
// A BusScope takes the bus through that same call, but first checks that it
// is free, goes by what the call says, tells the caller whether it got it,
// and gives it back exactly once:
//
//   BusScope bus;
//   if (!bus.acquire(F("ROM detection"))) {
//     printBusRefused(*this);     // and do not touch the bus
//     return;
//   }
//   ... use Model1 ...
//   bus.release();                // or let the destructor do it
//
// Rules:
//  - Check the result of acquire(). When it is false the bus is not yours.
//  - A scope releases only what it acquired. One that was refused, or was
//    never acquired, releases nothing, so it cannot end somebody else's hold.
//  - A screen that holds the bus from open() to close() keeps a BusScope as
//    a member and calls acquire()/release() there.
//
// "Guarded" is all this is. It knows that TEST* was free and that the request
// was made; it cannot know that the Z80 let go of the bus, because the
// Model I does not report that (docs/constraints.md, section 1).
//
// Two places assert TEST* without a BusScope, on purpose: the bus check and
// the signal generator drive the pin themselves. The song player takes the
// bus through a BusScope and then switches the refresh off. All three are
// in docs/constraints.md, section 5, with their reasons.

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "./ControlLines.h"
#include "./PackedText.h"

class ConsoleScreen;

// Defined in globals.cpp, so that each flash string exists once.
// One log line: "Bus: not taken (<who>), TEST* is already LOW".
void reportBusRefused(const __FlashStringHelper* who);
// One log line: the bus is not taken, because TEST* does not go LOW.
void reportTestStaysHigh(const __FlashStringHelper* who);

// True, and a line in the log, when the bus must not be taken at all: the
// target is the outward connector of an Expansion Interface, whose buffers
// drive the lines the harness would drive (Target.h). Every way of taking
// the bus asks this first: BusScope below, and the two screens that drive
// the pins themselves.
bool busMustNotBeTaken(const __FlashStringHelper* who);
// What a screen shows instead of a result when acquire() was refused, by
// the cause: the target is an interface's outward connector, or TEST* -
// read LOW already, or not going LOW when driven. At most 19 characters: a
// notification fits a 240-pixel panel.
const __FlashStringHelper* busRefusedText();
// The same on a console, with a line on what to do about it.
void printBusRefused(ConsoleScreen& screen);
// The same as a menu row's value (RefusedRow.h): "No bus".
const __FlashStringHelper* busRefusedRowValue();
// A run that could not take the bus ends with this: the refusal on the
// screen, "<tag>: RESULT SKIPPED bus not available" in the log, the LED off
// and the prompt to go back. A run without a verdict leaves none: the
// caller clears the last result it keeps, where it keeps one.
void showBusRefused(ConsoleScreen& screen, const __FlashStringHelper* tag);
// Its line in the log alone, for a run that says so on screen its own way.
void logBusSkipped(const __FlashStringHelper* tag);

// The takeover canary (BusCanary.h), for a test that holds the bus and is
// about to blame chips for what it reads: whether the start of the ROM reads
// as it did at earlier takeovers. False means that what this takeover reads
// cannot be trusted; one warning in the log says why, with both readings.
// What is learnt, at the first takeover, and what cannot be judged, where no
// ROM answers, are one information line each; `again` - the same test asking
// a second time - leaves the second out. `who` names the caller there. It
// takes a few milliseconds - an estimate, not a measurement.
bool busCanaryAgrees(const __FlashStringHelper* who, bool again = false);
// Forgets what the canary has learnt of the start of the ROM: another
// machine, one that has been repaired, or a swap. The next takeover learns
// it again.
void forgetBusCanary();
// What a screen shows with its result when the canary did not agree.
PackedText busUnreliableText();

// Whether the TEST* pin goes LOW when the harness drives it LOW: a short to
// +5 V, or a dead pin or trace, keeps it HIGH, and then the Z80 has not been
// asked for its bus and nothing may be driven onto it. The pin is driven LOW
// for a few microseconds, read back, and let go again before this returns -
// an input with its pull-up on, as the library leaves the line released;
// nothing else is driven meanwhile. TEST* is asserted as the library asserts
// it: the latch LOW first, then the pin an output, so that it never drives
// HIGH on the way. Every way of taking the bus asks this first: BusScope below
// and the signal generator. (The bus check samples the pin for 200 ms
// instead, as one of its findings.)
inline bool testPinGoesLow() {
  Model1LowLevel::writeTEST(LOW);
  Model1LowLevel::configWriteTEST(OUTPUT);
  bool low = true;
  for (uint8_t sample = 0; sample < 4; sample++) {
    delayMicroseconds(1);
    low = low && Model1LowLevel::readTEST() == LOW;
  }
  Model1LowLevel::configWriteTEST(INPUT);
  Model1LowLevel::writeTEST(HIGH);
  return low;
}

// Defined in M1TestHarness.ino, the one file that may touch Timer 2 and call
// begin(2) (docs/constraints.md, sections 3 and 4).
// Timer 2 back to the refresh period the harness runs at, which the library
// overwrites: CTC mode, no prescaler, OCR2A = 200. The refresh interrupt is
// left on or off as it is.
void refreshTimerAsSet();
// Model1.begin(2), then INT* and WAIT* let go and the refresh period set:
// the library as the harness keeps it while it does not hold the bus.
void startLibrary();

class BusScope {
 public:
  BusScope() : _held(false) {}
  ~BusScope() {
    release();
  }

  // Takes the bus. `who` names the caller in the log. Returns false, with one
  // log line and no bus access, when TEST* already reads LOW - something else
  // holds the bus, or the line is stuck - or when it does not go LOW when
  // driven, here or in the library.
  bool acquire(const __FlashStringHelper* who) {
    if (_held) {
      return true;
    }
    if (busMustNotBeTaken(who)) {
      return false;
    }
    return _take(who);
  }

  // For Target only: the same, also where the target that is set is an
  // interface's outward connector, once RAS* has been heard moving. RAS* is
  // not on that connector at all: the cable has been moved since, and Target
  // is the screen that finds out where to. Every other check stays.
  bool acquireMovedCable(const __FlashStringHelper* who) {
    return _held || _take(who);
  }

  // Gives the bus back if this scope took it. Safe to call more than once.
  void release() {
    if (_held) {
      Model1.deactivateTestSignal();
      _held = false;
    }
  }

  bool held() const {
    return _held;
  }

 private:
  bool _take(const __FlashStringHelper* who) {
    if (Model1.hasActiveTestSignal()) {
      reportBusRefused(who);
      return false;
    }
    if (!testPinGoesLow()) {
      reportTestStaysHigh(who);
      return false;
    }
    // The library reads TEST* back once more, 5 us after it asserts it, and
    // refuses with a line of its own; the bus pins stay inputs then.
    if (!Model1.activateTestSignal()) {
      reportTestStaysHigh(who);
      return false;
    }
    // The library has just set Timer 2 up again with its own period.
    refreshTimerAsSet();
    _held = true;
    return true;
  }

  BusScope(const BusScope&) = delete;
  BusScope& operator=(const BusScope&) = delete;

  bool _held;
};

// INT* and WAIT* are shared lines: each has a pull-up on the Model I, and the
// Expansion Interface pulls INT* low through open-collector outputs. A device
// on such a line asserts by pulling low and releases by letting go. The
// library releases both that way too, and leaves the Mega's pull-ups on. The
// harness keeps them off while it does not read the lines: what reads them
// chooses the pull-up for itself (the bus check by Target::busCheckPlan, EI
// Check its own), as the firmware did when the library still drove both
// HIGH.
//
// This puts both pins back to input with their pull-ups off. Model1.begin()
// sets them, so it has to follow every begin(): startLibrary() does it. TEST*
// is left as the library releases it, with its pull-up on. See
// docs/constraints.md, section 22.
inline void releaseSharedLines() {
  ControlLines::release(ControlLine::INT);
  ControlLines::release(ControlLine::WAIT);
}

// Handing the bus pins to code that drives them directly, and back.
//
// The bus diagnostic and the signal generator work on the pins with
// Model1LowLevel and need the library out of the way while they do. end()
// gives Timer 2 back to the Arduino core's PWM; the timer is set again at
// once, so that a raw hold of the bus runs with the timer as every hold
// finds it (its interrupt stays off: no refresh, docs/constraints.md,
// section 5).
inline void enterLowLevelMode() {
  Model1.end();
  refreshTimerAsSet();
}

// begin(2) and not begin(): in the library, begin() begins with end() and
// keeps the refresh timer it is given, which for begin() is none - no
// refresh at the next activateTestSignal(). begin(2) sets Timer 2 up with the
// library's period, which startLibrary() sets back to the harness's. See
// docs/constraints.md, section 4.
inline void exitLowLevelMode() {
  startLibrary();
}

#endif  // BUS_SCOPE_H
