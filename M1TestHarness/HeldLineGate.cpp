#include "./HeldLineGate.h"

#include <ConsoleScreen.h>
#include <MenuScreen.h>

#include "./Buttons.h"
#include "./ConsoleStyle.h"
#include "./ControlLines.h"
#include "./HeldLines.h"
#include "./Paging.h"
#include "./Texts.h"
#include "./globals.h"

bool HeldLineGate::heldLine(bool writesData, char name[LineList::MAX_NAME_LENGTH + 1]) {
  const HeldLines::Line line = HeldLines::drivenHeld(Globals.getHeldLines(), writesData);
  switch (line.bus) {
    case HeldLines::Bus::NONE:
      return false;
    case HeldLines::Bus::ADDRESS:
      LineList::addressLineName(line.index, name);
      return true;
    case HeldLines::Bus::DATA:
      LineList::dataLineName(line.index, name);
      return true;
    default:
      strncpy_P(name, (const char*)ControlLines::name((ControlLine)line.index),
                LineList::MAX_NAME_LENGTH);
      name[LineList::MAX_NAME_LENGTH] = '\0';
      return true;
  }
}

// decide() on what the last Bus Check found, and the log line of a question.
HeldLineGate::Press HeldLineGate::_press(int8_t item, bool writesData) {
  char name[LineList::MAX_NAME_LENGTH + 1];
  const bool held = heldLine(writesData, name);
  const Press press = decide(item, held, pressIsDeliberate(), millis());
  if (press == Press::ASKED) {
    oneActionPerPress();  // the press that asked does not also answer
    logWarn(TX("Bus: %s was found held, press again to drive it"), name);
  }
  return press;
}

bool HeldLineGate::allows(MenuScreen& menu, int row, bool writesData) {
  const Press press = _press((int8_t)row, writesData);
  if (press == Press::ASKED) {
    menu.refreshMenu();
    notifyIfShown(menu, F("Line held: again?"), ConfirmWindow::WINDOW_MS);
  }
  return press == Press::GO;
}

HeldLineGate::Press HeldLineGate::ask(ConsoleScreen& console, int8_t item, bool writesData) {
  const Press press = _press(item, writesData);
  if (press != Press::ASKED) {
    return press;
  }
  if (console.isSmallDisplay()) {
    // Not println() on what is shown: a page that is full would wait for a
    // button first.
    Paging::newPage(console);
    printLineIn(console, Ink::PROMPT, F("Line held: again?"));
  } else {
    console.notifyF(F("Line held: again?"), ConfirmWindow::WINDOW_MS);
  }
  return press;
}

const __FlashStringHelper* HeldLineGate::value(uint8_t row) const {
  return waitsOn((int8_t)row) ? Text::again() : nullptr;
}
