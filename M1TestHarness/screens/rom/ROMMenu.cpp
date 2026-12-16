#include "./ROMMenu.h"

#include <Arduino.h>

#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "../common/MemoryViewerConsole.h"
#include "./ROMDetectionConsole.h"
#include "./ROMDumpConsole.h"

ROMMenu::ROMMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::rom());

  // The labels stay in flash. setMenuItemsF() copies them to the heap, so
  // this array may go out of scope.
  const __FlashStringHelper* menuItems[] = {ScreenName::romDetection(), ScreenName::romViewer(),
                                            ScreenName::romDump()};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::ROM));  // where it was left
}

Screen* ROMMenu::_getSelectedMenuItemScreen(int index) {
  if (index >= 0) {
    Globals.setMenuItem(MenuId::ROM, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_DETECTION:  // ROM Detection
      return makeScreen<ROMDetectionConsole>();

    case ITEM_CONTENTS:  // the ROM viewer
      return makeScreen<MemoryViewerConsole>(MemoryViewer::Region::ROM);

    case ITEM_DUMP:  // the ROMs to the serial port
      if (!_heldLineGate.allows(*this, index, false)) {
        return nullptr;  // a line found held: asked first
      }
      return makeScreen<ROMDumpConsole>();

    case ITEM_BACK:  // Back
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

const __FlashStringHelper* ROMMenu::_getMenuItemConfigValueF(uint8_t index) {
  const __FlashStringHelper* asking = _heldLineGate.value(index);
  if (asking != nullptr) {
    return asking;
  }
  return index == ITEM_DETECTION ? Globals.getLastOutcomeMark(TestArea::ROM) : nullptr;
}

void ROMMenu::loop() {
  MenuScreen::loop();
  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}

void printRomSocket(Print& out, uint8_t socket, uint16_t first, uint16_t last, bool range) {
  out.print(F("ROM "));
  out.print((char)('A' + socket));
  if (range) {
    out.print(' ');
    printRange(out, first, last);
  }
}

void printRomSum(Print& out, uint16_t sum, bool prefixed) {
  if (prefixed) {
    out.print(F("0x"));
  }
  printHex(out, sum, 4);
}
