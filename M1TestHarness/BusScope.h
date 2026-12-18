#ifndef BUS_SCOPE_H
#define BUS_SCOPE_H

// BusScope: guarded ownership of the Model I bus.
//
// Taking the bus means asserting TEST*. The library call that does it,
// Model1.activateTestSignal(), says whether it took the bus. It refuses
// before begin() and while this board drives WAIT*; it asserts TEST* and,
// where the line still reads HIGH 5 us later, lets it go and refuses; where
// this board drives TEST* already it warns and answers whether it holds the
// bus. Here only the HIGH line can refuse: begin(2) runs at the start and
// again as each low-level hold ends (startLibrary()), WAIT* is driven only
// inside a low-level hold and startLibrary() leaves it an input, and a TEST*
// that reads LOW - this board's own hold too - is refused below before the
// library is asked. What the call does not ask is whether TEST* already
// reads LOW: against a line that something else holds LOW it takes a bus
// that is not free. A caller that carried on regardless of a refusal read
// zeros from a bus it did not own, with one library error per byte, and
// reported them as chip faults.
//
// A BusScope takes the bus through that same call, but first checks that it
// is free, goes by what the call says, tells the caller whether it got it,
// and gives it back exactly once. TEST* is asserted once a takeover, by the
// library: each assertion cuts a running Z80 off its buffers.
//
//   BusScope bus;
//   if (!bus.acquire(F("ROM detection"))) {
//     printBusRefused(*this);     // BusRefusal.h; and do not touch the bus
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
// the signal generator drive the pin themselves, through assertTestPin()
// below, and the signal generator asks the same two questions first. The
// song player takes the bus through a BusScope and then switches the refresh
// off. All three are in docs/constraints.md, section 5, with their reasons.
//
// What the operator is shown of a refusal is in BusRefusal.h, which this
// includes.

#include <Arduino.h>
#include <M1Version.h>
#include <Model1.h>
#include <Model1LowLevel.h>

// Since 2.2.0 activateTestSignal() reads TEST* back 5 us after it asserts
// it, and refuses when it still reads HIGH: a BusScope asks nothing more.
static_assert(M1_VERSION >= 20200, "the library reads TEST* back itself since 2.2.0");

#include "./BusRefusal.h"
#include "./ControlLines.h"
#include "./PackedText.h"

// Defined in BusScope.cpp, so that each flash string exists once.
// One log line: "Bus: not taken (<who>), TEST* is already LOW".
void reportBusRefused(const __FlashStringHelper* who);
// One log line: the bus is not taken, because TEST* does not go LOW.
void reportTestStaysHigh(const __FlashStringHelper* who);
// One log line: the bus is not taken, because WAIT* reads LOW on a board
// with the TESTMod fix (checkWaitBeforeTakeover() below).
void reportWaitHeld(const __FlashStringHelper* who);
// Asked before every takeover, while the Z80 still has its bus: WAIT*, with
// the Mega's pull-up on, read until it reads HIGH, for about 50 us at most,
// and let go again. LOW throughout, the Z80 is held in a wait state and
// never grants the bus. On a board with the TESTMod fix the buffers wait for
// the grant, which never comes, and the harness would drive against them:
// where the operator has said the fix is there (TESTMod Yes, globals.h) the
// takeover is refused - counted, and reportWaitHeld()'s line unless
// `quiet` - and false is the answer. On a stock board, or where it is not known, that is harmless -
// TEST* switches the buffers off by itself, and the Z80 waits in a read - so
// the bus is taken anyway, with a warning in the log and a notification on
// the panels that show one (Texts.h), once a caller while the line stays LOW
// (docs/constraints.md, section 1).
bool checkWaitBeforeTakeover(const __FlashStringHelper* who, bool quiet);
// Whether the bus was refused because of WAIT*: the last takeover found it
// LOW with TESTMod Yes, and TEST* does not read LOW now. BusRefusal.cpp says
// so: "No bus: WAIT* LOW".
bool busRefusedForWait();
// Said after every takeover that has the bus: a line the last Bus Check
// found held, which a takeover drives - an address line or a strobe
// (HeldLines::drivenHeld) - is driven now, against what holds it. Only the
// screens that hold the bus for long ask first (HeldLineGate.h); the others
// drive it without a question. One warning names the line and who drives
// it, once for each Bus Check's record. Defined in BusScope.cpp, which has
// the globals.
void sayHeldLineDriven(const __FlashStringHelper* who);

// True, and a line in the log, when the bus must not be taken at all: the
// target is the outward connector of an Expansion Interface, whose buffers
// drive the lines the harness would drive (Target.h). Every way of taking
// the bus asks this first: BusScope below, and the two screens that drive
// the pins themselves. `quiet`: no line (BusScope::acquire()).
bool busMustNotBeTaken(const __FlashStringHelper* who, bool quiet = false);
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

namespace BusCanary {
struct Tally;
}
// The session's takeovers counted (BusCanary::Tally), for the report: a
// BusScope's, each canary verdict (busCanaryAgrees()), and through
// countRawTakeover() the two that assert TEST* themselves, which call it as
// they assert it. Since start-up: clearing the ledger keeps them.
void countTakeover(bool taken);
void countRawTakeover();
const BusCanary::Tally& busTally();
// What a screen shows with its result when the canary did not agree.
PackedText busUnreliableText();

struct BusListener;
// Listens on a running Model I, the bus not taken and its pins inputs, for
// the ROM's keyboard scan (SeenWorking.h), then logs what it heard under
// `tag`: "Diag: keyboard scan heard (reads=9 elsewhere=0 in 20000
// samples)". True when the ROM scans the keyboard. Bus Check's and Target's
// - each decides for itself when to listen and what to note.
bool heardKeyboardScan(BusListener& listener, const __FlashStringHelper* tag);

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
  // holds the bus, or the line is stuck - and when it does not go LOW when
  // the library drives it: a short to +5 V, or a dead pin or trace, keeps it
  // HIGH, the Z80 has not been asked for its bus, and the library has logged
  // a line of its own first. WAIT* held LOW is refused with TESTMod Yes, and
  // said otherwise (checkWaitBeforeTakeover() above).
  //
  // `quiet`: a refusal logs no line of the harness's - for a screen that asks
  // again while a refusal it has logged lasts (Screen Mirror). The library's
  // own line, for a TEST* that stays HIGH, is logged all the same.
  bool acquire(const __FlashStringHelper* who, bool quiet = false) {
    if (_held) {
      return true;
    }
    if (busMustNotBeTaken(who, quiet)) {
      return false;
    }
    return _take(who, quiet);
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
  // Every takeover is counted here, taken or refused (countTakeover()).
  bool _take(const __FlashStringHelper* who, bool quiet = false) {
    if (Model1.hasActiveTestSignal()) {
      countTakeover(false);
      if (!quiet) {
        reportBusRefused(who);
      }
      return false;
    }
    if (!checkWaitBeforeTakeover(who, quiet)) {
      return false;  // counted and logged there
    }
    // The one assertion: the library reads TEST* back 5 us after it asserts
    // it and, when it still reads HIGH, lets it go and refuses with a line of
    // its own; the bus pins stay inputs then.
    if (!Model1.activateTestSignal()) {
      countTakeover(false);
      if (!quiet) {
        reportTestStaysHigh(who);
      }
      return false;
    }
    // The library has just set Timer 2 up again with its own period.
    refreshTimerAsSet();
    _held = true;
    countTakeover(true);
    sayHeldLineDriven(who);
    return true;
  }

  BusScope(const BusScope&) = delete;
  BusScope& operator=(const BusScope&) = delete;

  bool _held;
};

// Takes the bus with `bus` - or keeps it, where it is held already - and asks
// the canary (busCanaryAgrees()), for a test that has written nothing yet.
// Where the canary does not agree, UNSTABLE or CHANGED, the bus is given
// back, taken again about 100 ms later and the canary asked again, at most
// twice ("Bus: canary retry 1 (<who>)", counted for the report); after a
// retry only a takeover that reads as the one before is trusted
// (BusCanary::acquireTrusted()). False when the bus was refused, at the
// first take or a retake: the bus is not held then. `trusted` says whether
// what this takeover reads stands. Never for a test that has written: the
// RAM tests' second question, when their passes are done, is
// busCanaryAgrees().
bool acquireTrusted(BusScope& bus, const __FlashStringHelper* who, bool& trusted);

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

// TEST* asserted raw, as the library asserts it: the latch LOW, then the pin
// an output, so that it never drives HIGH on the way. Nothing arms the
// refresh: only the bus check and the signal generator do this, and
// docs/constraints.md, section 5, says why (scripts/check.sh, rule 14).
// Always inlined, as the two writes were at each place: a call would move
// the bus check's timed edges.
__attribute__((always_inline)) inline void assertTestPin() {
  Model1LowLevel::writeTEST(LOW);
  Model1LowLevel::configWriteTEST(OUTPUT);
}

// Whether the harness holds the bus now, whoever took it: TEST* is an output
// only while the harness drives it LOW - a BusScope through the library,
// Bus Check and Signal Gen raw, above - and an input again once it is let
// go. A TEST* that something else holds LOW is not the harness's hold. Only
// read: the serial port's commands ask it (SerialCommands.h).
inline bool harnessHoldsBus() {
  return Model1LowLevel::configReadTEST() != 0;
}

// TEST* let go as the library lets it go: the pin an input, then its pull-up
// on - never driven HIGH (docs/constraints.md, section 22). `pullUp` false
// leaves the pull-up off: for a line something else holds LOW, which is not
// the harness's to pull up, and for one read without the Mega's pull-up.
__attribute__((always_inline)) inline void releaseTestPin(bool pullUp = true) {
  Model1LowLevel::configWriteTEST(INPUT);
  Model1LowLevel::writeTEST(pullUp ? HIGH : LOW);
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
