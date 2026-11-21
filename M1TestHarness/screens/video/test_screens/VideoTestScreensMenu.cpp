#include "./VideoTestScreensMenu.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../../BusScope.h"
#include "../../../CountOf.h"
#include "../../../ScreenFactory.h"
#include "../../../globals.h"
#include "../../../memory_map.h"
#include "../VideoMenu.h"

VideoTestScreensMenu::VideoTestScreensMenu() : MenuScreen() {
  setTitleF(F("Test Screens"));

  _currentTestScreen = NO_TEST_SCREEN;

  const __FlashStringHelper *menuItems[] = {F("All Characters"), F("Frame"), F("White"),
                                            F("Black"),          F("All @"), F("All 1st Char")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));

}

Screen *VideoTestScreensMenu::_getSelectedMenuItemScreen(int index) {
  if (index == ITEM_BACK) {
    return makeScreen<VideoMenu>();
  }

  // Briefly activate test signal for video operations
  BusScope bus;
  if (!bus.acquire(F("Video test screen"))) {
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    return nullptr;
  }
  Globals.logger.infoF(F("Test signal activated for character mode toggle"));

  uint16_t videoAddress;
  switch (index) {
    case ITEM_ALL_CHARACTERS: {  // All Characters

      videoAddress = Globals.video.getAddress(0, 0);
      for (uint16_t i = 0; i < MemoryMap::VIDEO_RAM_BYTES; i++) {
        Model1.writeMemory(videoAddress + i, i & 0xFF);  // Fill VRAM with test pattern
      }
      break;
    }

    case ITEM_FRAME: {  // Frame

      Globals.video.cls();
      for (uint16_t i = 0; i < 64; i++) {
        Model1.writeMemory(Globals.video.getAddress(i, 0), 0xFF);
        Model1.writeMemory(Globals.video.getAddress(i, 15), 0xFF);
      }
      for (uint16_t i = 1; i < 15; i++) {
        Model1.writeMemory(Globals.video.getAddress(0, i), 0xFF);
        Model1.writeMemory(Globals.video.getAddress(63, i), 0xFF);
      }
      break;
    }

    case ITEM_WHITE: {  // White
      uint16_t address = Globals.video.getAddress(0, 0);
      for (uint16_t i = 0; i < MemoryMap::VIDEO_RAM_BYTES; i++) {
        Model1.writeMemory(address + i, 0xFF);
      }
      break;
    }

    case ITEM_BLACK: {  // Black
      uint16_t address = Globals.video.getAddress(0, 0);
      for (uint16_t i = 0; i < MemoryMap::VIDEO_RAM_BYTES; i++) {
        Model1.writeMemory(address + i, 0x20);
      }
      break;
    }

    case ITEM_ALL_AT: {  // All @
      uint16_t address = Globals.video.getAddress(0, 0);
      for (uint16_t i = 0; i < MemoryMap::VIDEO_RAM_BYTES; i++) {
        Model1.writeMemory(address + i, 0x40);
      }
      break;
    }

    case ITEM_ALL_FIRST_CHAR: {  // All 1st Char
      uint16_t address = Globals.video.getAddress(0, 0);
      for (uint16_t i = 0; i < MemoryMap::VIDEO_RAM_BYTES; i++) {
        Model1.writeMemory(address + i, 0x00);
      }
      break;
    }
  }

  // Deactivate test signal after operation
  bus.release();
  Globals.logger.infoF(F("Test signal deactivated after character mode toggle"));

  // Remember the test screen selected to highlight it
  _currentTestScreen = index;

  // Redraw the menu to show updated config value
  refreshMenu();

  return nullptr;
}

const __FlashStringHelper *VideoTestScreensMenu::_getMenuItemConfigValueF(uint8_t index) {
  if (index == _currentTestScreen) {
    return F("*");
  }
  return nullptr;  // No config value for other indices
}
