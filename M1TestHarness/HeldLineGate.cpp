#include "./HeldLineGate.h"

#include "./Buttons.h"
#include "./ControlLines.h"
#include "./HeldLines.h"
#include "./LineList.h"
#include "./Texts.h"
#include "./globals.h"

namespace {

// The line's name as the screens write it: "A12", "D3", "RAS*".
void nameHeldLine(HeldLines::Line line, char out[LineList::MAX_NAME_LENGTH + 1]) {
  switch (line.bus) {
    case HeldLines::Bus::ADDRESS:
      LineList::addressLineName(line.index, out);
      return;
    case HeldLines::Bus::DATA:
      LineList::dataLineName(line.index, out);
      return;
    default:
      strncpy_P(out, (const char*)ControlLines::name((ControlLine)line.index),
                LineList::MAX_NAME_LENGTH);
      out[LineList::MAX_NAME_LENGTH] = '\0';
      return;
  }
}

}  // namespace

bool HeldLineGate::allows(MenuScreen& menu, int row, bool writesData) {
  const HeldLines::Line line = HeldLines::drivenHeld(Globals.getHeldLines(), writesData);
  const bool asked = _row == row && _window.isOpen(millis());
  if (asked && !pressIsDeliberate()) {
    return false;  // the stick that asked, still held: it does not answer
  }
  _row = -1;  // any press ends a pending question
  _window.close();
  if (line.bus == HeldLines::Bus::NONE || asked) {
    return true;
  }

  _row = (int8_t)row;
  _window.arm(millis());
  oneActionPerPress();  // the press that asked does not also answer
  char name[LineList::MAX_NAME_LENGTH + 1];
  nameHeldLine(line, name);
  logWarn(TX("Bus: %s was found held, press again to drive it"), name);
  menu.refreshMenu();
  notifyIfShown(menu, F("Line held: again?"), ConfirmWindow::WINDOW_MS);
  return false;
}

const __FlashStringHelper* HeldLineGate::value(uint8_t row) const {
  return _row == (int8_t)row && _window.isArmed() ? Text::again() : nullptr;
}
