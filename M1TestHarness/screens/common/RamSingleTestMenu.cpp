#include "./RamSingleTestMenu.h"

#include <Arduino.h>

#include "../../RamTests.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../dram/DRAMMenu.h"
#include "../dram/DRAMTestSuiteConsole.h"
#include "../video/VRAMTestSuiteConsole.h"
#include "../video/VideoMenu.h"
#include "./RAMTestSuiteConsole.h"

RamSingleTestMenu::RamSingleTestMenu(TestArea area) : MenuScreen() {
  _area = area;

  setMenuFooter(*this);
  setTitleF(area == TestArea::VRAM ? F("VRAM Single") : F("DRAM Single"));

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
    return makeScreen<DRAMMenu>();
  }
  if (index >= RamTests::ALGORITHM_COUNT) {
    return nullptr;
  }
  Globals.setMenuItem(MenuId::RAM_SINGLE, (uint8_t)index);  // to come back to this row

  const RamTests::PassSet passes = RamTests::passesOf((RamTests::Algorithm)index);
  if (_area == TestArea::VRAM) {
    return makeScreen<VRAMTestSuiteConsole>(passes);
  }
  return makeScreen<DRAMTestSuiteConsole>(passes);
}

void RamSingleTestMenu::loop() {
  MenuScreen::loop();
  showMenuPage(*this, _area == TestArea::VRAM ? F("VRAM Single") : F("DRAM Single"),
               RamTests::ALGORITHM_COUNT, _titlePage);
}
