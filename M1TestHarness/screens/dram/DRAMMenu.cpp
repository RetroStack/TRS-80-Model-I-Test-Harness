#include "./DRAMMenu.h"

#include <Arduino.h>

#include "../../CountOf.h"
#include "../../DramSizes.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../MainMenu.h"
#include "../common/MemoryViewerConsole.h"
#include "../common/RAMTestSuiteConsole.h"
#include "../common/RamSingleTestMenu.h"

// Static buffer for dynamic string formatting

DRAMMenu::DRAMMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::dram());

  // The labels stay in flash. setMenuItemsF() copies them to the heap, so
  // this array may go out of scope.
  const __FlashStringHelper* menuItems[] = {F("DRAM Size"), F("DRAM Viewer"),
                                            ScreenName::dramTests(), ScreenName::dramSingle()};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::DRAM));  // where it was left
}

bool DRAMMenu::open() {
  LOG_DEBUG(F("DRAM: menu, size %uKB, detected %uKB"), Globals.getDRAMSizeKB(),
            Globals.getDetectedDRAMSizeKB());

  // Call parent implementation
  return MenuScreen::open();
}

Screen* DRAMMenu::_getSelectedMenuItemScreen(int index) {
  if (index >= 0) {
    Globals.setMenuItem(MenuId::DRAM, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_MEMORY_SIZE:  // the next size
      _toggleDRAMSize();
      return nullptr;  // Stay on this screen

    case ITEM_VIEWER:  // DRAM Viewer
      return makeScreen<MemoryViewerConsole>(MemoryViewer::Region::DRAM);

    case ITEM_TEST_SUITE:
      if (!_heldLineGate.allows(*this, index, true)) {
        return nullptr;  // a line found held: asked first
      }
      return makeScreen<RAMTestSuiteConsole>(TestArea::DRAM);

    case ITEM_SINGLE_TEST:  // one algorithm of the suite
      return makeScreen<RamSingleTestMenu>(TestArea::DRAM);

    case ITEM_BACK:  // Back
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

// The result of the last run beside the tests' row. Null for the other
// rows, which sends the menu on to _getMenuItemConfigValue().
const __FlashStringHelper* DRAMMenu::_getMenuItemConfigValueF(uint8_t index) {
  const __FlashStringHelper* asking = _heldLineGate.value(index);
  if (asking != nullptr) {
    return asking;
  }
  return index == ITEM_TEST_SUITE ? Globals.getLastOutcomeMark(TestArea::DRAM) : nullptr;
}

const char* DRAMMenu::_getMenuItemConfigValue(uint8_t index) {
  if (index != ITEM_MEMORY_SIZE) {
    return nullptr;
  }

  // A size that is not one of the standard ones can only be the size that
  // was detected. It is marked, so that it is not taken for a typo.
  const uint16_t sizeKB = Globals.getDRAMSizeKB();
  if (sizeKB == 0) {
    strcpy_P(_configBuffer, PSTR("not set"));
    return _configBuffer;
  }
  const bool detectedOddSize =
      MemoryMap::standardDramSizeIndex(sizeKB) < 0 && sizeKB == Globals.getDetectedDRAMSizeKB();
  snprintf_P(_configBuffer, sizeof(_configBuffer), detectedOddSize ? PSTR("%uKB*") : PSTR("%uKB"),
             sizeKB);
  return _configBuffer;
}

Screen* DRAMMenu::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  _stepBack = (action & LEFT_ANY) != 0;
  return MenuScreen::actionTaken(action, offsetX, offsetY);
}

// DRAM Size: the next size (MemoryMap::nextDramSizeKB), or with LEFT the one
// before (previousDramSizeKB).
void DRAMMenu::_toggleDRAMSize() {
  const uint16_t current = Globals.getDRAMSizeKB();
  const uint16_t detected = Globals.getDetectedDRAMSizeKB();
  const uint16_t sizeKB = _stepBack ? MemoryMap::previousDramSizeKB(current, detected)
                                    : MemoryMap::nextDramSizeKB(current, detected);
  Globals.chooseDRAMSizeKB(sizeKB);  // logs the change; detection no longer sets it

  // Redraw the menu to show updated config value
  refreshMenu();
}

void DRAMMenu::loop() {
  MenuScreen::loop();
  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}
