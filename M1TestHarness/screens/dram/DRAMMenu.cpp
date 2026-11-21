#include "./DRAMMenu.h"

#include <Arduino.h>

#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../MainMenu.h"
#include "../common/MemoryViewerConsole.h"
#include "./DRAMTestSuiteConsole.h"

// Static buffer for dynamic string formatting
char DRAMMenu::_configBuffer[16];

DRAMMenu::DRAMMenu() : MenuScreen() {
  setTitleF(F("DRAM"));

  // Create menu items for DRAM features - copy from PROGMEM
  const __FlashStringHelper *menuItems[] = {F("Memory Size"), F("DRAM Viewer"),
                                            F("DRAM Test Suite")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));

  // Initialize DRAM size values - will be set properly in open()
  _currentDRAMSizeKB = 0;
}

bool DRAMMenu::open() {
  // Read current DRAM size from globals
  _currentDRAMSizeKB = Globals.getDRAMSizeKB();

  Globals.logger.infoF(F("DRAM Menu opened - Current: %d KB, Detected: %d KB"), _currentDRAMSizeKB,
                       Globals.getDetectedDRAMSizeKB());

  // Call parent implementation
  return MenuScreen::open();
}

Screen *DRAMMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case ITEM_MEMORY_SIZE:  // Memory Size - Toggle between standard sizes
      toggleDRAMSize();
      return nullptr;  // Stay on this screen

    case ITEM_VIEWER:  // DRAM Viewer
      return makeScreen<MemoryViewerConsole>(MemoryViewer::Region::DRAM);

    case ITEM_TEST_SUITE:  // DRAM Test Suite
      return makeScreen<DRAMTestSuiteConsole>();

    case ITEM_BACK:  // Back
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

const char *DRAMMenu::_getMenuItemConfigValue(uint8_t index) {
  switch (index) {
    case ITEM_MEMORY_SIZE:  // Memory Size
      // Check if this is the originally detected size and it's not a standard size
      const bool isStandardSize = MemoryMap::standardDramSizeIndex(_currentDRAMSizeKB) >= 0;

      // Get the originally detected size from Globals
      uint16_t detectedSize = Globals.getDetectedDRAMSizeKB();

      // If this is a non-standard size and matches the originally detected size,
      // show it with "*" suffix
      if (!isStandardSize && _currentDRAMSizeKB == detectedSize) {
        snprintf(_configBuffer, sizeof(_configBuffer), "%dKB*", _currentDRAMSizeKB);
      } else {
        snprintf(_configBuffer, sizeof(_configBuffer), "%dKB", _currentDRAMSizeKB);
      }

      return _configBuffer;
  }
  return nullptr;
}

void DRAMMenu::toggleDRAMSize() {
  // Get the originally detected size
  uint16_t detectedSize = Globals.getDetectedDRAMSizeKB();

  // Check if current size is one of the standard sizes (MemoryMap)
  int currentIndex = MemoryMap::standardDramSizeIndex(_currentDRAMSizeKB);

  if (currentIndex >= 0) {
    // Current size is standard, move to next standard size
    currentIndex = (currentIndex + 1) % MemoryMap::STANDARD_DRAM_SIZE_COUNT;
    _currentDRAMSizeKB = MemoryMap::STANDARD_DRAM_SIZES_KB[currentIndex];

    // After cycling through all standard sizes, offer the detected size if it's different
    if (currentIndex == 0) {  // We've wrapped around to 4KB
      // Check if detected size is different from any standard size
      const bool detectedIsStandard = MemoryMap::standardDramSizeIndex(detectedSize) >= 0;

      // If detected size is non-standard, use it instead of 4KB
      if (!detectedIsStandard && detectedSize > 0) {
        _currentDRAMSizeKB = detectedSize;
      }
    }
  } else {
    // Current size is not standard (likely the detected odd size), move to first standard size
    _currentDRAMSizeKB = MemoryMap::STANDARD_DRAM_SIZES_KB[0];  // Start with 4KB
  }

  // Update globals with new size
  Globals.setDRAMSizeKB(_currentDRAMSizeKB);

  // Log the change
  Globals.logger.infoF(F("DRAM size toggled to: %d KB"), _currentDRAMSizeKB);

  // Redraw the menu to show updated config value
  refreshMenu();
}
