#include "./RamSingleTestMenu.h"

#include <Arduino.h>

#include "../../RamTests.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../dram/DRAMMenu.h"
#include "../expansion/ExpansionMenu.h"
#include "../video/VideoMenu.h"
#include "./RAMTestSuiteConsole.h"

namespace {

// The menu's title and name, by the memory it is for.
const __FlashStringHelper* singleTitle(TestArea area) {
  return area == TestArea::VRAM     ? ScreenName::vramSingle()
         : area == TestArea::EI_RAM ? ScreenName::eiSingle()
                                    : ScreenName::dramSingle();
}

}  // namespace

RamSingleTestMenu::RamSingleTestMenu(TestArea area) : MenuScreen() {
  _area = area;

  setMenuFooter(*this);
  setTitleF(singleTitle(area));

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
  if (index < 0) {  // MENU: back to the menu this one was opened from
    if (_area == TestArea::VRAM) {
      return makeScreen<VideoMenu>();
    }
    if (_area == TestArea::EI_RAM) {
      return makeScreen<ExpansionMenu>();
    }
    return makeScreen<DRAMMenu>();
  }
  if (index >= RamTests::ALGORITHM_COUNT) {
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
  showMenuPage(*this, singleTitle(_area), RamTests::ALGORITHM_COUNT, _titlePage);

  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}
