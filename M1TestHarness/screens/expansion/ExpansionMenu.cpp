#include "./ExpansionMenu.h"

#include <Arduino.h>

#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "../common/MemoryViewerConsole.h"
#include "../common/RAMTestSuiteConsole.h"
#include "../common/RamSingleTestMenu.h"
#include "./EiCheckConsole.h"

ExpansionMenu::ExpansionMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::expInterface());
  const __FlashStringHelper* menuItems[] = {ScreenName::eiCheck(),  ScreenName::eiWrites(),
                                            ScreenName::eiRam(),    ScreenName::eiSingle(),
                                            ScreenName::eiViewer(), ScreenName::portScan()};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::EXPANSION));  // where it was left
}

Screen* ExpansionMenu::_getSelectedMenuItemScreen(int index) {
  if (index >= 0) {
    Globals.setMenuItem(MenuId::EXPANSION, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_CHECK:
      return makeScreen<EiCheckConsole>();

    case ITEM_WRITES:  // asks first: nothing is written before RIGHT twice
      return makeScreen<EiCheckConsole>(EiCheckConsole::Mode::ASK, false);

    case ITEM_RAM_TESTS:
      if (!_heldLineGate.allows(*this, index, true)) {
        return nullptr;  // a line found held: asked first
      }
      return makeScreen<RAMTestSuiteConsole>(TestArea::EI_RAM);

    case ITEM_SINGLE_TEST:  // one algorithm of the suite
      return makeScreen<RamSingleTestMenu>(TestArea::EI_RAM);

    case ITEM_VIEWER:
      return makeScreen<MemoryViewerConsole>(MemoryViewer::Region::EI_RAM);

    case ITEM_SCAN:  // reads every port; not asked first: a read of a few ms
      return makeScreen<EiCheckConsole>(EiCheckConsole::Mode::SCAN, false);

    case ITEM_BACK:
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

// The result of the last run beside its row.
const __FlashStringHelper* ExpansionMenu::_getMenuItemConfigValueF(uint8_t index) {
  const __FlashStringHelper* asking = _heldLineGate.value(index);
  if (asking != nullptr) {
    return asking;
  }
  switch (index) {
    case ITEM_CHECK:
      return Globals.getLastOutcomeMark(TestArea::EI_CHECK);
    case ITEM_WRITES:
      return Globals.getLastOutcomeMark(TestArea::EI_WRITES);
    case ITEM_RAM_TESTS:
      return Globals.getLastOutcomeMark(TestArea::EI_RAM);
    default:
      return nullptr;
  }
}

void ExpansionMenu::loop() {
  MenuScreen::loop();
  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}
