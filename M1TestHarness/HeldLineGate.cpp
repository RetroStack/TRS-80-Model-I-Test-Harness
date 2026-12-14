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

// decide() on what the last Bus Check found; when it asks, the log line, and
// `question` the question that names the line.
HeldLineGate::Press HeldLineGate::_press(int8_t item, bool writesData,
                                         char question[QUESTION_SIZE]) {
  const bool held = heldLine(writesData, question);
  const Press press = decide(item, held, pressIsDeliberate(), millis());
  if (press == Press::ASKED) {
    oneActionPerPress();  // the press that asked does not also answer
    logWarn(TX("Bus: %s was found held, press again to drive it"), question);
    strcat_P(question, PSTR(" held: again?"));
  }
  return press;
}

bool HeldLineGate::allows(MenuScreen& menu, int row, bool writesData) {
  char question[QUESTION_SIZE];
  const Press press = _press((int8_t)row, writesData, question);
  if (press == Press::ASKED) {
    menu.refreshMenu();
    if (!menu.isSmallDisplay()) {  // none on the small panels (Texts.h); the row says it
      menu.notify(question, ConfirmWindow::WINDOW_MS);
    }
  }
  return press == Press::GO;
}

HeldLineGate::Press HeldLineGate::ask(ConsoleScreen& console, int8_t item, bool writesData) {
  char question[QUESTION_SIZE];
  const Press press = _press(item, writesData, question);
  if (press != Press::ASKED) {
    return press;
  }
  if (console.isSmallDisplay()) {
    // Not println() on what is shown: a page that is full would wait for a
    // button first.
    Paging::newPage(console);
    setInk(console, Ink::PROMPT);
    console.println(question);
  } else {
    console.notify(question, ConfirmWindow::WINDOW_MS);
  }
  return press;
}

const __FlashStringHelper* HeldLineGate::value(uint8_t row) const {
  return waitsOn((int8_t)row) ? Text::again() : nullptr;
}
