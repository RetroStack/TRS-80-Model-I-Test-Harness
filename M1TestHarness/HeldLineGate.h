#ifndef HELD_LINE_GATE_H
#define HELD_LINE_GATE_H

// The second press a screen asks for before it drives a line the last Bus
// Check found held (HeldLines.h).
//
// Which screens ask: every one that holds the bus for more than about a
// second in one run, driving the address lines and the strobes - and the
// data lines as well where it writes. A line held against a short is at its
// short-circuit current for as long as that (HeldLines.h). They are Hardware
// Detection and the Keyboard tester; the three RAM suites and their Single
// menus, which write; Screen Mirror, a viewer's dump and ROM Dump, which
// read for seconds; the cassette tests and the Song Player, which write the
// cassette port. Each asks from its menu row - the Single menus and the Song
// Player from each of their rows - and Diagnosis asks before RIGHT opens one
// of them; Hardware Detection asks again before SELECT's soak. EI Writes asks
// for RIGHT twice anyway; its page names the line.
//
// Not asked: what reads or writes a little and is done - Target, ROM
// Detection, EI Check, a viewer's page, a test screen, a port write - and
// Signal Gen and the oscilloscope, which drive what the operator sets, line
// by line. ROM Detection and a viewer's page hold the bus while they draw,
// though: TODO.md, "Unfinished features".
//
// The first press names the line in the log and in a notification ("A12
// held: again?"): a menu's on every panel, where its row shows "Again?" as
// well; a console's on a panel with a footer, and on a page of its own on
// the small panels (Notices.h). A second press on the same item within
// ConfirmWindow::WINDOW_MS opens the screen; after that the row shows its
// value again (lapsed()), and a press asks again. Nothing is blocked: the
// line may be held by what the operator is about to find.
//
// The decision has no Arduino dependency: test/test_held_line_gate runs it.
// What a screen shows of it is in HeldLineGate.cpp.

#include <stdint.h>

#include "./LineList.h"
#include "./Timing.h"

class ConsoleScreen;
class MenuScreen;
class __FlashStringHelper;

class HeldLineGate {
 public:
  // What a press amounts to.
  enum class Press : uint8_t {
    GO,       // nothing held, or the second press: the screen opens
    ASKED,    // the first press: the window is armed
    IGNORED,  // the stick that asked, still pushed: it does not answer
  };

  HeldLineGate() : _item(-1) {}

  // A press on `item` (a menu's row): `held`, whether its screen would
  // drive a line the last Bus Check found held; `deliberate`,
  // pressIsDeliberate(), asked only of a press that would answer
  // (ConfirmWindow::press()); `now`, millis(). Any press ends a pending
  // question.
  Press decide(int8_t item, bool held, bool (*deliberate)(), uint32_t now) {
    if (_item != item) {
      _window.close();  // the question was about another item
    }
    const Confirm answer = _window.press(now, deliberate);
    if (answer == Confirm::IGNORED) {
      return Press::IGNORED;
    }
    if (answer == Confirm::CONFIRMED || !held) {
      _item = -1;
      _window.close();
      return Press::GO;
    }
    _item = item;
    return Press::ASKED;
  }

  // Whether `item` waits for its second press.
  bool waitsOn(int8_t item) const {
    return _item == item && _window.isArmed();
  }

  // True exactly once, when the question has lapsed unanswered: the screen
  // draws the row or the footer again from its loop(), without "Again?".
  bool lapsed(uint32_t now) {
    if (!_window.lapsed(now)) {
      return false;
    }
    _item = -1;
    return true;
  }

  // A menu row (HeldLineGate.cpp): decide() on what the last Bus Check
  // found, and when it asks, the log line, the row drawn again and the
  // notification that names the line. True: the row opens its screen.
  // `writesData`: the screen writes, so it drives the data lines too.
  bool allows(MenuScreen& menu, int row, bool writesData);

  // The same for a console's button: when it asks, the notification, or on
  // the small panels, which draw none, the question on a page of its own.
  // The screen shows its footer.
  Press ask(ConsoleScreen& console, int8_t item, bool writesData);

  // The row's value while it waits for the second press, or nullptr.
  const __FlashStringHelper* value(uint8_t row) const;

  // Whether a screen that drives the bus would drive a line the last Bus
  // Check found held - the data lines too where it `writesData` - and
  // which: its name, "A12", "D3", "RAS*".
  static bool heldLine(bool writesData, char name[LineList::MAX_NAME_LENGTH + 1]);

 private:
  // The question that names the line, "A12 held: again?": at most 21
  // characters with the longest name, as a notification takes them.
  static const uint8_t QUESTION_SIZE = LineList::MAX_NAME_LENGTH + sizeof(" held: again?");

  Press _press(int8_t item, bool writesData, char question[QUESTION_SIZE]);

  int8_t _item;  // the item that asked, or -1
  ConfirmWindow _window;
};

#endif  // HELD_LINE_GATE_H
