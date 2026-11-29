#include "./TargetConsole.h"

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "../../AutoForward.h"
#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../EdgePin39.h"
#include "../../Presence.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../TargetMemory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../DiagnosticConsole.h"
#include "../MainMenu.h"

namespace {

// RAS* and RD*, read and nothing else.
struct Listener {
  bool ras() {
    return Model1LowLevel::readRAS() != 0;
  }
  bool rd() {
    return Model1LowLevel::readRD() != 0;
  }
};

void printSign(ConsoleScreen& console, const __FlashStringHelper* what, bool seen,
               const __FlashStringHelper* yes, const __FlashStringHelper* no) {
  setInk(console, Ink::TEXT);
  console.print(what);
  setInk(console, seen ? Ink::VALUE : Ink::TEXT);
  console.println(seen ? yes : no);
}

}  // namespace

// The questions of Target.h on the machine, which write nothing, and the
// one of TargetMemory.h, which writes and is asked only where it says.
struct TargetConsole::Io {
  uint8_t read(uint16_t address) {
    return Model1.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    Model1.writeMemory(address, value);
  }
  void pause(uint32_t ms) {
    delay(ms);
  }
  // What an undriven data line reads next: see the same call in
  // HardwareDetectionConsole.cpp.
  void pull(uint8_t value) {
    const uint8_t oldSREG = SREG;
    noInterrupts();
    Model1LowLevel::writeDataBus(value);
    Model1LowLevel::configWriteDataBus(0xFF);
    Model1LowLevel::configWriteDataBus(0x00);
    SREG = oldSREG;
  }
};

TargetConsole::TargetConsole(bool launchedFromMenu)
    : ConsoleScreen(),
      _launchedFromMenu(launchedFromMenu),
      _ready(false),
      _choice(Target::Kind::NOTHING) {
  setTitleF(F("Target"));
  const __FlashStringHelper* buttons[] = {F("UP/DN:Change"), F("SEL:OK")};
  setButtonItemsF(buttons, countOf(buttons));
}

void TargetConsole::loop() {
  ConsoleScreen::loop();
  autoForwardIfDue(_autoForward, *this, BUTTON_SELECT);  // may delete this screen: keep it last
}

// Buttons count once the screen has asked and proposed: before that the
// choice is not one yet, and a press would store it.
void TargetConsole::_executeOnce() {
  _ask();
  _ready = true;
}

void TargetConsole::_ask() {
  cls();
  setInk(*this, Ink::STEP);
  println(F("What is on the cable?"));
  StatusLed::working();
  Globals.logger.infoF(F("Target: START from=%S"), _launchedFromMenu ? F("menu") : F("boot"));

  Target::Signs signs = {false, false, false, false, false, false, false};
  Target::Memory memory = {false, false, false};

  // Heard, with every pin an input.
  ControlLines::release(ControlLine::RAS);
  ControlLines::release(ControlLine::RD);
  Listener listener;
  const Presence::Activity activity = Presence::listen(listener, Presence::SAMPLES);
  signs.rasMoves = activity.rasEdges >= Presence::MIN_EDGES;
  signs.rdMoves = activity.rdEdges >= Presence::MIN_EDGES;
  signs.pin39Low = edgePin39IsLow();

  printSign(*this, F("RAS* "), signs.rasMoves, F("moves"), F("is still"));
  printSign(*this, F("RD* "), signs.rdMoves, F("moves"), F("is still"));
  printSign(*this, F("Pin 39 "), signs.pin39Low, F("at ground: a main board"), F("not at ground"));

  if (Target::isPassThrough(signs)) {
    // Nothing is asked: asking is taking the bus. A Model I whose RAS*
    // does not reach the cable looks the same.
    setInk(*this, Ink::FAIL);
    printWrapped(*this, F("RD* moves and RAS* never does: the outward connector of an Expansion "
                          "Interface, whose buffers drive these lines and the harness must not; "
                          "or a Model I whose RAS* does not reach the cable (pin 1 of its edge "
                          "connector). Move the cable to the Model I or to the interface's own "
                          "bus connector, or clean the edge connector."));
  } else if (Globals.getTarget() == Target::Kind::PASS_THROUGH && !signs.rasMoves) {
    // Set to the outward connector, and nothing says that the cable has
    // moved: nothing is asked, as nothing takes the bus there.
    setInk(*this, Ink::WARN);
    printWrapped(*this, F("Not asked: Target is EI outward and RAS* is still. If the cable has "
                          "moved, choose with UP and DOWN."));
    Globals.logger.infoF(F("Target: not asked, the target is EI outward and RAS* is still"));
  } else {
    BusScope bus;
    // RAS* moving is no outward connector: a target of EI outward set
    // before does not stop Target from asking where the cable is now.
    if (signs.rasMoves ? bus.acquireMovedCable(F("target")) : bus.acquire(F("target"))) {
      Io io;
      Target::ask(io, signs);
      if (Target::worthAskingMemory(signs)) {
        Target::askMemory(io, memory);
      }
      bus.release();
      printSign(*this, F("ROM's place "), signs.romDrives, F("answers"), F("is silent"));
      printSign(*this, F("Keyboard port "), signs.keyboardDrives, F("answers"), F("is silent"));
      printSign(*this, F("Interface clock "), signs.timerAnswers, F("ticks"), F("is silent"));
      if (memory.asked) {
        printSign(*this, F("Memory 8000-FFFF "), memory.high, F("answers"), F("is silent"));
      }
      if (memory.high) {
        printSign(*this, F("Memory at 4000 "), memory.low, F("answers"), F("is silent"));
      }
    } else {
      setInk(*this, Ink::WARN);
      println(busRefusedText());
    }
  }

  Globals.logger.infoF(F("Target: ras=%u rd=%u pin39low=%u asked=%u rom=%u keyboard=%u clock=%u "
                         "memAsked=%u mem8000=%u mem4000=%u"),
                       signs.rasMoves, signs.rdMoves, signs.pin39Low, signs.asked, signs.romDrives,
                       signs.keyboardDrives, signs.timerAnswers, memory.asked, memory.high,
                       memory.low);

  _choice = Target::propose(signs, memory);
  Globals.logger.infoF(F("Target: RESULT proposed=%S"), Globals.getTargetString(_choice));
  println();
  _printChoice(true);
  setInk(*this, Ink::TEXT);
  printWrapped(*this, F("UP, DOWN: something else. Any other button: this is it."));

  if (Target::needsConfirmation(_choice)) {
    StatusLed::attention();  // it waits for the operator
    return;
  }
  StatusLed::off();
  if (!_launchedFromMenu) {
    announceAutoForward(*this);
    _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
  }
}

void TargetConsole::_printChoice(bool proposed) {
  setInk(*this, Target::needsConfirmation(_choice) ? Ink::WARN : Ink::VALUE);
  print(proposed ? F("LOOKS LIKE: ") : F("YOU SAY: "));
  print(Globals.getTargetString(_choice));
  println(proposed && Target::needsConfirmation(_choice) ? F("?") : F(""));
}

Screen* TargetConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (!_ready) {
    return nullptr;
  }
  if (action & (UP_ANY | DOWN_ANY)) {
    // The kinds one after the other; UNKNOWN is not one to choose.
    const uint8_t first = (uint8_t)Target::Kind::NOTHING;
    const uint8_t count = (uint8_t)Target::Kind::COUNT - first;
    const uint8_t at = (uint8_t)((uint8_t)_choice - first);
    const uint8_t next =
        (action & DOWN_ANY) ? (uint8_t)((at + 1) % count) : (uint8_t)((at + count - 1) % count);
    _choice = (Target::Kind)(first + next);
    _autoForward.cancel();  // the operator is choosing
    _printChoice(false);
    return nullptr;
  }
  if (action & BUTTON_ANY) {
    // Where the bus must not be taken, the bus check is not the next step.
    // The screen first, and the target set once it is there
    // (ScreenFactory.h); neither constructor reads it.
    Screen* next = nullptr;
    if (_launchedFromMenu || _choice == Target::Kind::PASS_THROUGH) {
      next = makeScreen<MainMenu>();
    } else {
      next = makeScreen<DiagnosticConsole>();
    }
    if (next != nullptr) {
      Globals.setTarget(_choice);
    }
    return next;
  }
  return nullptr;
}

void TargetConsole::close() {
  StatusLed::off();
  ConsoleScreen::close();
}
