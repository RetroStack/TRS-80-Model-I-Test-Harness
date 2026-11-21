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
//     println(busRefusedText());  // and do not touch the bus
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
// Three places assert TEST* without a BusScope, on purpose. They are listed
// with their reasons in docs/constraints.md, section 5: the bus diagnostic
// and the signal generator drive the pin themselves, and the song player
// needs refresh off.

#include <Arduino.h>
#include <Model1.h>

// Defined in globals.cpp, so that each flash string exists once.
// One log line: "<who>: TEST* already asserted - bus not acquired".
void reportBusRefused(const __FlashStringHelper* who);
// What a screen shows instead of a result when acquire() was refused.
const __FlashStringHelper* busRefusedText();

class BusScope {
 public:
  BusScope() : _held(false) {}
  ~BusScope() { release(); }

  // Takes the bus. `who` names the caller in the log. Returns false, with one
  // log line and no bus access, when TEST* already reads LOW: something else
  // holds the bus, or the line is stuck.
  bool acquire(const __FlashStringHelper* who) {
    if (_held) {
      return true;
    }
    if (Model1.hasActiveTestSignal()) {
      reportBusRefused(who);
      return false;
    }
    Model1.activateTestSignal();
    _held = true;
    return true;
  }

  // Gives the bus back if this scope took it. Safe to call more than once.
  void release() {
    if (_held) {
      Model1.deactivateTestSignal();
      _held = false;
    }
  }

  bool held() const { return _held; }

 private:
  BusScope(const BusScope&) = delete;
  BusScope& operator=(const BusScope&) = delete;

  bool _held;
};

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
}

#endif  // BUS_SCOPE_H
