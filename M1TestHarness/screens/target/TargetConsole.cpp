#include "./TargetConsole.h"

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "../../AutoForward.h"
#include "../../BusIo.h"
#include "../../BusScope.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../EdgePin39.h"
#include "../../Ledger.h"
#include "../../Paging.h"
#include "../../Presence.h"
#include "../../ScreenFactory.h"
#include "../../SeenWorking.h"
#include "../../StatusLed.h"
#include "../../TargetMemory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../BusCheckConsole.h"
#include "../MainMenu.h"

namespace {

// A sign, on the panels that show them: the small ones have room for the
// proposal and the buttons only, and the log line "Target: ras=..." has
// every sign.
void targetPrintSign(ConsoleScreen& console, const __FlashStringHelper* what, bool seen,
                     const __FlashStringHelper* yes, const __FlashStringHelper* no) {
  setTextInk(console);
  console.print(what);
  setInk(console, seen ? Ink::VALUE : Ink::TEXT);
  console.println(seen ? yes : no);
}

}  // namespace

// The questions of Target.h on the machine, which write nothing, and the
// one of TargetMemory.h, which writes and is asked only where it says.
//
// With WR* held low on the cable every read at 37E0-37FF is a write there
// (docs/constraints.md, section 14), and Target.h's clock question reads
// 37E0. So with `wrHeldLow` no cycle is made in that block: such a read
// answers FF, which is what a bus with nothing on it reads under the
// pull-ups the clock's first question puts on - the clock does not answer,
// and its second question is not asked.
struct TargetConsole::Io : Model1Io {
  bool wrHeldLow = false;

  uint8_t read(uint16_t address) {
    if (wrHeldLow && address >= MemoryMap::EI_IO_FIRST && address <= MemoryMap::EI_IO_LAST) {
      return 0xFF;
    }
    return Model1Io::read(address);
  }
};

TargetConsole::TargetConsole(bool launchedFromMenu)
    : ConsoleScreen(),
      _launchedFromMenu(launchedFromMenu),
      _ready(false),
      _choice(Target::Kind::NOTHING) {
  _scanHeard = false;
  setTitleF(ScreenName::target());
  // From the main menu MENU goes back, the setting as it was; at boot every
  // button but UP and DOWN takes the proposal.
  if (_launchedFromMenu) {
    const __FlashStringHelper* buttons[] = {Hint::back(), F("UP/DN:Change"), F("SEL:OK")};
    setButtonItemsF(buttons, countOf(buttons));
  } else {
    const __FlashStringHelper* buttons[] = {F("UP/DN:Change"), F("SEL:OK")};
    setButtonItemsF(buttons, countOf(buttons));
  }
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

// On a panel 128 pixels high or lower the question stands while the
// questions run, and the page is then a small form of at most five lines,
// which a page that can wait holds there (Paging::pageLines()): a line on
// what stopped the questions, if anything did, the proposal and the
// buttons. A longer page waited for a button before the boot's timer was
// armed, and the press that answered only turned it.
void TargetConsole::_ask() {
  const bool small = isSmallDisplay();
  enum class Stopped : uint8_t { NOT, OUTWARD_SEEN, OUTWARD_KEPT, BUS_REFUSED };
  Stopped stopped = Stopped::NOT;
  Paging::newPage(*this);
  printLineIn(*this, Ink::STEP, TX("What is on the cable?"));
  StatusLed::working();
  logInfo(TX("Target: START from=%S"), _launchedFromMenu ? F("menu") : F("boot"));

  Target::Signs signs = {false, false, false, false, false, false, false};
  Target::Memory memory = {false, false, false};
  bool wrHeldLow = false;    // WR* read back LOW under the hold: the clock not asked
  bool keptOutward = false;  // EI outward set, nothing asked: it stays the proposal

  // Heard, with every pin an input.
  ControlLines::release(ControlLine::RAS);
  ControlLines::release(ControlLine::RD);
  BusListener listener;
  const Presence::Activity activity = Presence::listen(listener, Presence::SAMPLES);
  signs.rasMoves = activity.rasEdges >= Presence::MIN_EDGES;
  signs.rdMoves = activity.rdEdges >= Presence::MIN_EDGES;
  signs.pin39Low = edgePin39IsLow();

  // A machine that runs: is it its ROM, scanning the keyboard? Heard here,
  // before anything takes the bus, and noted for the ledger once the target
  // is set - setting it can clear the evidence (SeenWorking.h).
  _scanHeard = false;
  if (signs.rasMoves && signs.rdMoves) {
    const SeenWorking::Scan scan =
        SeenWorking::listenForKeyboardScan(listener, SeenWorking::SCAN_SAMPLES);
    _scanHeard = SeenWorking::romScansKeyboard(scan);
    logInfo(TX("Target: keyboard scan %S (reads=%u elsewhere=%u in %u samples)"),
            _scanHeard ? F("heard") : F("not heard"), scan.reads, scan.strays,
            SeenWorking::SCAN_SAMPLES);
  }

  // Every question first, and the log, before anything but the question
  // is on the screen: a full page waits for a button there, and the log
  // would wait with it.
  if (Target::isPassThrough(signs)) {
    // Nothing is asked: asking is taking the bus. A Model I whose RAS*
    // does not reach the cable looks the same.
    stopped = Stopped::OUTWARD_SEEN;
  } else if (Globals.getTarget() == Target::Kind::PASS_THROUGH && !signs.rasMoves) {
    // Set to the outward connector, and nothing says that the cable has
    // moved: nothing is asked, as nothing takes the bus there.
    keptOutward = true;
    stopped = Stopped::OUTWARD_KEPT;
    logInfo(TX("Target: not asked, the target is EI outward and RAS* is still"));
  } else {
    BusScope bus;
    // RAS* moving is no outward connector: a target of EI outward set
    // before does not stop Target from asking where the cable is now.
    if (signs.rasMoves ? bus.acquireMovedCable(F("target")) : bus.acquire(F("target"))) {
      Io io;
      // The takeover drives WR* HIGH: read back LOW, the line is held low,
      // and the clock is not asked (Io above).
      io.wrHeldLow = io.wrLow();
      wrHeldLow = io.wrHeldLow;
      Target::ask(io, signs);
      if (Target::worthAskingMemory(signs)) {
        Target::askMemory(io, memory);
      }
      bus.release();
    } else {
      stopped = Stopped::BUS_REFUSED;
    }
  }

  logInfo(TX("Target: ras=%u rd=%u pin39low=%u asked=%u rom=%u keyboard=%u clock=%u "
             "memAsked=%u mem8000=%u mem4000=%u"),
          signs.rasMoves, signs.rdMoves, signs.pin39Low, signs.asked, signs.romDrives,
          signs.keyboardDrives, signs.timerAnswers, memory.asked, memory.high, memory.low);
  if (wrHeldLow) {
    logWarn(TX("Target: clock not asked, WR* reads LOW and a read at 37E0 would be a write"));
  }

  _choice = Target::propose(signs, memory);
  if (keptOutward) {
    // Nothing was asked, so what was heard would propose nothing - or a
    // Model I where pin 39 is at ground - and any button but UP and DOWN
    // takes the proposal: either would drop busMustNotBeTaken()'s guard.
    _choice = Target::Kind::PASS_THROUGH;
  }
  logInfo(TX("Target: RESULT proposed=%S"), Globals.getTargetString(_choice));

  if (small) {
    // The main menu's row shows what is set, where there is no room for it.
    Paging::newPage(*this);
    if (stopped == Stopped::OUTWARD_SEEN) {
      printLineIn(*this, Ink::FAIL, TX("Move the cable."));
    } else if (stopped == Stopped::OUTWARD_KEPT) {
      printLineIn(*this, Ink::WARN, TX("Not asked: outward."));
    } else if (stopped == Stopped::BUS_REFUSED) {
      setInk(*this, Ink::FAIL);
      println(busRefusedText());
    }
  } else {
    // Then what was heard and asked.
    const __FlashStringHelper* still = F("is still");
    targetPrintSign(*this, F("RAS* "), signs.rasMoves, F("moves"), still);
    targetPrintSign(*this, F("RD* "), signs.rdMoves, F("moves"), still);
    targetPrintSign(*this, F("Pin 39 "), signs.pin39Low, F("at ground: a main board"),
                    F("not at ground"));
    if (stopped == Stopped::OUTWARD_SEEN) {
      printWrappedIn(*this, Ink::FAIL,
                     TX("RD* moves and RAS* never does: the outward connector of an Expansion "
                        "Interface, whose buffers drive these lines and the harness must not; "
                        "or a Model I whose RAS* does not reach the cable (pin 1 of its edge "
                        "connector). Move the cable to the Model I or to the interface's own "
                        "bus connector, or clean the edge connector."));
    } else if (stopped == Stopped::OUTWARD_KEPT) {
      printWrappedIn(*this, Ink::WARN,
                     TX("Not asked: Target is EI outward and RAS* is still. If the cable has "
                        "moved, choose with UP and DOWN."));
    } else if (stopped == Stopped::BUS_REFUSED) {
      printBusRefused(*this);
      printWrappedIn(*this, Ink::PROMPT, TX("Nothing asked: say what is there."));
    } else {
      const __FlashStringHelper* silent = F("is silent");
      targetPrintSign(*this, F("ROM's place "), signs.romDrives, F("answers"), silent);
      targetPrintSign(*this, F("Keyboard port "), signs.keyboardDrives, F("answers"), silent);
      if (wrHeldLow) {
        setTextInk(*this);
        print(F("Interface clock "));
        printLineIn(*this, Ink::WARN, TX("not asked: WR* is LOW"));
      } else {
        targetPrintSign(*this, F("Interface clock "), signs.timerAnswers, F("ticks"), silent);
      }
      if (memory.asked) {
        targetPrintSign(*this, F("Memory 8000-FFFF "), memory.high, F("answers"), silent);
      }
      if (memory.high) {
        targetPrintSign(*this, F("Memory at 4000 "), memory.low, F("answers"), silent);
      }
    }
    println();
    if (_launchedFromMenu) {
      setTextInk(*this);
      printText(*this, TX("SET: "));
      println(Globals.getTargetString());
    }
  }
  _printChoice(true);
  _printPrompt();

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

// What the buttons do. Opened from the main menu MENU leaves the setting as
// it is; another target than the one set forgets what the tests recorded.
// On the small panels, in the form of the footers they lack: a line each.
void TargetConsole::_printPrompt() {
  setTextInk(*this);
  if (isSmallDisplay()) {
    printLine(*this, TX("UP/DN:Change SEL:OK"));
    if (_launchedFromMenu) {
      println(Hint::back());
      if (Ledger::hasAnything()) {
        printLineIn(*this, Ink::WARN, TX("Change forgets ledger"));
      }
    }
    return;
  }
  if (!_launchedFromMenu) {
    printWrapped(*this, TX("UP, DOWN: something else. Any other button: this is it."));
    return;
  }
  printWrapped(*this, TX("UP, DOWN: something else. MENU: leave it as it is. Any other button: "
                         "this is it."));
  if (Ledger::hasAnything()) {
    printWrappedIn(*this, Ink::WARN,
                   TX("Another target than the one set forgets the parts ledger."));
  }
}

// "LOOKS: Model I + EI?" is 20 characters, the longest on a small panel.
void TargetConsole::_printChoice(bool proposed) {
  setInk(*this, Target::needsConfirmation(_choice) ? Ink::WARN : Ink::VALUE);
  printText(*this, !proposed          ? TX("YOU SAY: ")
                   : isSmallDisplay() ? TX("LOOKS: ")
                                      : TX("LOOKS LIKE: "));
  print(Globals.getTargetString(_choice));
  println(proposed && Target::needsConfirmation(_choice) ? F("?") : F(""));
}

Screen* TargetConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (!_ready) {
    return nullptr;
  }
  // MENU first: the library sends a direction that is held, or that repeats,
  // in the same action as a press of MENU, and MENU is not to be lost to it.
  if (action & BUTTON_MENU) {
    if (!_launchedFromMenu) {
      return _take();  // at the start MENU takes the proposal, as any button but UP and DOWN
    }
    // Back, the target as it was: a look at what is on the cable does not
    // forget what the tests recorded.
    logInfo(TX("Target: MENU, the target stays %S"), Globals.getTargetString());
    return makeScreen<MainMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side steps once per interval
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
    if (isSmallDisplay()) {
      // A page of its own: appended, the choices would fill a page of five
      // lines and wait.
      Paging::newPage(*this);
      _printChoice(false);
      _printPrompt();
    } else {
      _printChoice(false);
    }
    return nullptr;
  }
  if (action & BUTTON_ANY) {
    return _take();
  }
  return nullptr;
}

// The choice taken. Where the bus must not be taken, the bus check is not
// the next step. The screen first, and the target set once it is there
// (ScreenFactory.h); neither constructor reads it.
Screen* TargetConsole::_take() {
  Screen* next = nullptr;
  if (_launchedFromMenu || _choice == Target::Kind::PASS_THROUGH) {
    next = makeScreen<MainMenu>();
  } else {
    next = makeScreen<BusCheckConsole>();
  }
  if (next != nullptr) {
    // A target that changes says so in a Config line; one that does not,
    // here, so that the log shows what the operator took.
    if (_choice == Globals.getTarget()) {
      logInfo(TX("Target: kept %S"), Globals.getTargetString());
    }
    Globals.setTarget(_choice);
    if (_scanHeard) {
      Globals.noteMachineRan(Text::keyboardScanOnBus());
    }
  }
  return next;
}

void TargetConsole::close() {
  closeLedOff(*this);
}
