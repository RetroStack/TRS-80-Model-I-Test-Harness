#ifndef TARGET_H
#define TARGET_H

// What is at the other end of the cable: a Model I, a Model I with an
// Expansion Interface, an Expansion Interface alone, or nothing.
//
// The 40 pins are the same in every case, so it cannot be read off them. It
// is put together from signs, first heard and then asked for, and what
// comes out is a proposal: the operator confirms it or says otherwise, and
// no screen is ever closed to them because of a guess.
//
// The rule is lopsided on purpose. Any sign of a Model I gives a Model I: a
// main board with a dead ROM must not be taken for an empty cable, and a
// check too many on an Expansion Interface costs a line of text, where a
// check too few on a Model I hides a fault. One thing is the other way
// round: the pass-through connector of an Expansion Interface, where the
// bus must not be taken at all, is told by listening alone, before anything
// is driven.
//
// No Arduino dependency: test/test_target runs the rules, and the asking on
// the board models.

#include <stdint.h>

#include "./Probes.h"

namespace Target {

enum class Kind : uint8_t {
  UNKNOWN,  // not looked at yet
  NOTHING,  // nothing answers
  MODEL_I,
  MODEL_I_WITH_EI,
  EI_ALONE,      // an Expansion Interface without a Model I
  PASS_THROUGH,  // the outward connector of an Expansion Interface: the
                 // bus there is driven by the interface's own buffers
  COUNT
};

struct Signs {
  // Heard, with every pin an input.
  bool rasMoves;  // RAS* has edges: a Z80 runs memory cycles
  bool rdMoves;   // RD* has edges
  bool pin39Low;  // the ground of a Rev G or Japanese main board, or the
                  // +5 V rail of an older one that is switched off
                  // (docs/constraints.md, section 21)

  // Asked, through a takeover of the bus. All false when it was not taken.
  bool asked;
  bool romDrives;       // at 0000 all eight data lines are driven
  bool keyboardDrives;  // at 3800, no row selected, 00 is driven
  bool timerAnswers;    // the Expansion Interface's clock, see below
};

// What is heard on the pass-through connector of an Expansion Interface
// whose buffers face outward (Rev D): RD* comes through them from the
// running Model I and RAS* is not on that connector at all. Taking the bus
// there drives some eighteen outputs against outputs. It can be told only
// while the machine behind it runs.
inline bool isPassThrough(const Signs& signs) {
  return signs.rdMoves && !signs.rasMoves;
}

inline bool modelISeen(const Signs& signs) {
  return signs.rasMoves || signs.pin39Low || signs.romDrives || signs.keyboardDrives;
}

inline Kind classify(const Signs& signs) {
  if (isPassThrough(signs)) {
    return Kind::PASS_THROUGH;
  }
  if (modelISeen(signs)) {
    return signs.timerAnswers ? Kind::MODEL_I_WITH_EI : Kind::MODEL_I;
  }
  return signs.timerAnswers ? Kind::EI_ALONE : Kind::NOTHING;
}

// Whether a kind is entered only when the operator says so: the two that
// change what the harness does to the bus.
inline bool needsConfirmation(Kind kind) {
  return kind == Kind::EI_ALONE || kind == Kind::PASS_THROUGH;
}

inline bool hasModelI(Kind kind) {
  return kind == Kind::MODEL_I || kind == Kind::MODEL_I_WITH_EI;
}

inline bool hasExpansionInterface(Kind kind) {
  return kind == Kind::MODEL_I_WITH_EI || kind == Kind::EI_ALONE;
}

// ---------------------------------------------------------------------------
// What the bus check does for a target
//
// Only an Expansion Interface alone differs: what the main board supplies
// is not there. With nothing set, or nothing found, the check runs as for a
// Model I - that is the side to err on.
// ---------------------------------------------------------------------------

struct BusCheckPlan {
  bool listenForZ80;   // is a CPU running at the other end?
  bool sharedPullUps;  // INT*, WAIT* and TEST* are read with the Mega's own
                       // pull-ups on: their resistors are on the main board
                       // (docs/constraints.md, section 22), and without them
                       // a line that nobody holds reads whatever it likes
  bool judgeIntAck;    // INTAK* is driven by the main board at all times
  bool resetButton;    // the RESET button is the Model I's
};

inline BusCheckPlan busCheckPlan(Kind kind) {
  const bool mainBoard = kind != Kind::EI_ALONE;
  const BusCheckPlan plan = {mainBoard, !mainBoard, mainBoard, mainBoard};
  return plan;
}

// Whether the start goes on from the bus check to hardware detection, which
// asks a Model I's questions and takes the bus to do it. Not with an
// Expansion Interface alone. And not when lines are held on a cable where
// nothing was found: whatever holds them, it is not something to drive.
inline bool hardwareDetectionFollows(Kind kind, bool linesHeld) {
  if (kind == Kind::EI_ALONE || kind == Kind::PASS_THROUGH) {
    return false;
  }
  return !(kind == Kind::NOTHING && linesHeld);
}

// ---------------------------------------------------------------------------
// Asking
//
// `bus` reads memory while the harness holds the bus:
//   read(address), pull(value) as in Probes.h, pause(ms)
// Nothing is written.
// ---------------------------------------------------------------------------

const uint16_t ROM_START = 0x0000;
const uint16_t KEYBOARD_NO_ROW = 0x3800;
const uint16_t EI_INTERRUPT_STATUS = 0x37E0;
const uint8_t TIMER_BIT = 0x80;
const uint8_t TIMER_WAIT_MS = 30;  // the clock ticks every 25 ms

// The Expansion Interface's clock. It sets bit 7 of 37E0 every 25 ms and a
// read of 37E0 clears it (docs/constraints.md, section 15): the bit is 0
// right after a read and 1 again within 30 ms. A bus that nothing drives
// cannot do that. It reads what the Mega's own pull-ups make of it, so the
// 0 is asked for with the pull-ups on and the 1 with them off.
//
// The reads cost a tick of the interface's clock, which nobody is counting
// while the harness holds the bus.
template <typename Bus>
bool timerAnswers(Bus& bus) {
  bus.pull(0xFF);
  bus.read(EI_INTERRUPT_STATUS);  // answers whatever was pending
  // Clear now, unless a tick fell between the two reads: then once more.
  if ((bus.read(EI_INTERRUPT_STATUS) & TIMER_BIT) != 0 &&
      (bus.read(EI_INTERRUPT_STATUS) & TIMER_BIT) != 0) {
    return false;
  }
  bus.pull(0x00);
  for (uint8_t ms = 0; ms < TIMER_WAIT_MS; ms++) {
    bus.pause(1);
    if ((bus.read(EI_INTERRUPT_STATUS) & TIMER_BIT) != 0) {
      return true;
    }
  }
  return false;
}

// The three questions. What was heard stays as it is.
//
// One limit. "Driven" is asked with the Mega's pull-ups (Probes.h). If a
// data line with nothing on it reads high whatever the pull-ups do, eight
// of them read FF both times, as the buffers of a main board with empty ROM
// sockets do: the bare cable is then called a Model I - the side the rule
// errs on. The keyboard and the clock cannot be mistaken that way; both
// have to read 0.
template <typename Bus>
void ask(Bus& bus, Signs& signs) {
  signs.asked = true;
  signs.romDrives = Probes::drivenBits(bus, ROM_START) == 0xFF;
  signs.keyboardDrives =
      Probes::drivenBits(bus, KEYBOARD_NO_ROW) == 0xFF && bus.read(KEYBOARD_NO_ROW) == 0x00;
  signs.timerAnswers = timerAnswers(bus);
}

}  // namespace Target

#endif  // TARGET_H
