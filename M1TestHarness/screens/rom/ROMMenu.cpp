#include "./ROMMenu.h"

#include <Arduino.h>

#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../MainMenu.h"
#include "../common/MemoryViewerConsole.h"
#include "./ROMDetectionConsole.h"

ROMMenu::ROMMenu() : MenuScreen() {
  setTitleF(F("ROM"));

  // Create menu items for ROM features - copy from PROGMEM
  const __FlashStringHelper *menuItems[] = {F("ROM Detection"), F("ROM Contents")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));

}

Screen *ROMMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case ITEM_DETECTION:  // ROM Detection
      return makeScreen<ROMDetectionConsole>();

    case ITEM_CONTENTS:  // ROM Contents
      return makeScreen<MemoryViewerConsole>(MemoryViewer::Region::ROM);

    case ITEM_BACK:  // Back
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}
