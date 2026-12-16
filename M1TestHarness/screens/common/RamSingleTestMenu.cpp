#include "./RamSingleTestMenu.h"

#include <Arduino.h>

#include "../../RamTests.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "./RAMTestSuiteConsole.h"

RamSingleTestMenu::RamSingleTestMenu(TestArea area) : MenuScreen() {
  _area = area;

  setMenuFooter(*this);
  setTitleF(RAMTestSuiteConsole::titleOf(area, false));

  // A row per algorithm, in the order the suite runs them, under the names
  // the suite prints.
  const bool compact = isSmallDisplay();
  const __FlashStringHelper* menuItems[RamTests::ALGORITHM_COUNT];
  for (uint8_t i = 0; i < RamTests::ALGORITHM_COUNT; i++) {
    menuItems[i] = RAMTestSuiteConsole::algorithmName((RamTests::Algorithm)i, compact);
  }
  setMenuItemsF(menuItems, RamTests::ALGORITHM_COUNT);
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::RAM_SINGLE));  // where it was left
}

Screen* RamSingleTestMenu::_getSelectedMenuItemScreen(int index) {
  if (index == ITEM_BACK) {  // back to the menu this one was opened from
    return RAMTestSuiteConsole::menuOf(_area);
  }
  if (index < 0 || index >= RamTests::ALGORITHM_COUNT) {
    return nullptr;
  }
  Globals.setMenuItem(MenuId::RAM_SINGLE, (uint8_t)index);  // to come back to this row
  if (!_heldLineGate.allows(*this, index, true)) {
    return nullptr;  // a line found held: asked first
  }

  const RamTests::PassSet passes = RamTests::passesOf((RamTests::Algorithm)index);
  return makeScreen<RAMTestSuiteConsole>(_area, passes);
}

const __FlashStringHelper* RamSingleTestMenu::_getMenuItemConfigValueF(uint8_t index) {
  return _heldLineGate.value(index);
}

void RamSingleTestMenu::loop() {
  MenuScreen::loop();
  showMenuPage(*this, RAMTestSuiteConsole::titleOf(_area, false), RamTests::ALGORITHM_COUNT,
               _titlePage);

  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}

ListPosition RamSingleTestMenu::_getListPosition() const {
  return pagedListPosition(*this, MenuScreen::_getListPosition());
}
