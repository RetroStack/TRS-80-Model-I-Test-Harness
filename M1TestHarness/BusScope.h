#ifndef BUS_SCOPE_H
#define BUS_SCOPE_H

// BusScope: guarded ownership of the Model I bus.
//
// Taking the bus means asserting TEST*. The library call that does it,
// Model1.activateTestSignal(), returns nothing, and when TEST* already reads
// LOW it logs a warning and does nothing at all. A caller that carried on
// regardless then read zeros from a bus it did not own, with one library
// error per byte, and reported them as chip faults.
//
// A BusScope takes the bus through that same call, but first checks that it
// is free, tells the caller whether it got it, and gives it back exactly once:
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
const __FlashStringHelper* busUnreliableText();

// Whether the TEST* pin goes LOW when the harness drives it LOW: a short to
// +5 V, or a dead pin or trace, keeps it HIGH, and then the Z80 has not been
// asked for its bus and nothing may be driven onto it. The pin is driven LOW
// for a few microseconds, read back, and driven HIGH again before this
// returns; nothing else is driven meanwhile. Every way of taking the bus asks
// this first: BusScope below and the signal generator. (The bus check samples
// the pin for 200 ms instead, as one of its findings.)
inline bool testPinGoesLow() {
  Model1LowLevel::configWriteTEST(OUTPUT);
  Model1LowLevel::writeTEST(LOW);
  bool low = true;
  for (uint8_t sample = 0; sample < 4; sample++) {
    delayMicroseconds(1);
    low = low && Model1LowLevel::readTEST() == LOW;
  }
  Model1LowLevel::writeTEST(HIGH);
  return low;
}

class BusScope {
 public:
  BusScope() : _held(false) {}
  ~BusScope() {
    release();
  }

  // Takes the bus. `who` names the caller in the log. Returns false, with one
  // log line and no bus access, when TEST* already reads LOW - something else
  // holds the bus, or the line is stuck - or when it does not go LOW when
  // driven.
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
    Model1.activateTestSignal();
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
// library instead leaves both pins driving HIGH whenever they are idle, which
// fights the Expansion Interface every time it has an interrupt pending.
//
// This puts both pins back to input with their pull-ups off. Model1.begin()
// is the only library call that drives them, so it has to follow every
// begin(): the one in setup() and the one in exitLowLevelMode(). TEST* is
// left as the library drives it; it has no second driver. See
// docs/constraints.md, section 22.
inline void releaseSharedLines() {
  ControlLines::release(ControlLine::INT);
  ControlLines::release(ControlLine::WAIT);
}

// Handing the bus pins to code that drives them directly, and back.
//
// The bus diagnostic and the signal generator work on the pins with
// Model1LowLevel and need the library out of the way while they do.
inline void enterLowLevelMode() {
  Model1.end();
}

// Deliberately begin() and not begin(2). begin(2) re-runs the Timer 2 setup
// and overwrites OCR2A with the library default, undoing the refresh period
// set in setup(). begin() leaves the timer registers alone, so refresh re-arms
// correctly on the next activateTestSignal(). See docs/constraints.md,
// section 4: begin(2) is called in setup() and nowhere else.
inline void exitLowLevelMode() {
  Model1.begin();
  releaseSharedLines();
}

#endif  // BUS_SCOPE_H
