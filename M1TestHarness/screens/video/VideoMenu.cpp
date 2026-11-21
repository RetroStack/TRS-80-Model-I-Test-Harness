#include "./VideoMenu.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "../common/MemoryViewerConsole.h"
#include "./M1Terminal.h"
#include "./VRAMTestSuiteConsole.h"
#include "./test_screens/VideoTestScreensMenu.h"

VideoMenu::VideoMenu() : MenuScreen() {
  setTitleF(F("Video"));

  // Create menu items dynamically - they'll be copied by _setMenuItems and these will be freed
  // automatically
  const __FlashStringHelper *menuItems[] = {
      F("Mirror"),        F("VRAM Viewer"),    F("VRAM Test Suite"), F("Character Mode"),
      F("Character Gen"), F("Lower-case Mod"), F("Test Screens")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));

  _charGen = CharGen::UNKNOWN;
  _is64CharMode =
      true;  // Initialize to 64-character mode (default assumption; will be set when opened)
  _hasLowerCaseMod = false;  // Initialize to false; will be read from globals when opened
}

bool VideoMenu::open() {
  // Take the bus to read the current character mode. Without the bus the
  // mode keeps its default and nothing is read.
  BusScope bus;
  const bool busTaken = bus.acquire(F("Video menu"));
  if (busTaken) {
    _is64CharMode = Globals.cassette.is64CharacterMode();
    bus.release();
  }

  // Read and store the current lower-case mod state from globals
  _hasLowerCaseMod = Globals.getHasLowerCaseMod();

  // Call parent implementation
  const bool result = MenuScreen::open();
  if (!busTaken && !isSmallDisplay()) {
    notifyF(busRefusedText());
  }
  return result;
}

Screen *VideoMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case ITEM_MIRROR:  // Mirror->M1Terminal (toggle)
      return makeScreen<M1Terminal>();

    case ITEM_VRAM_VIEWER:  // VRAM Viewer
      return makeScreen<MemoryViewerConsole>(MemoryViewer::Region::VIDEO_RAM);

    case ITEM_VRAM_TEST_SUITE:  // VRAM Test Suite
      return makeScreen<VRAMTestSuiteConsole>();

    case ITEM_CHARACTER_MODE:  // Character Mode (toggle 64/32)
      toggleCharacterMode();
      return nullptr;  // Stay on this screen

    case ITEM_CHARACTER_GEN:  // Character Gen (toggle A/B)
      toggleCharacterGen();
      return nullptr;  // Stay on this screen

    case ITEM_LOWER_CASE_MOD:  // Lower-case Mod (toggle)
      toggleLowerCaseMod();
      return nullptr;  // Stay on this screen

    case ITEM_TEST_SCREENS:  // Test Screens
      return makeScreen<VideoTestScreensMenu>();

    case ITEM_BACK:  // Back to Main
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

const __FlashStringHelper *VideoMenu::_getMenuItemConfigValueF(uint8_t index) {
  switch (index) {
    case ITEM_CHARACTER_MODE:  // Character Mode
      return _is64CharMode ? F("64 chars") : F("32 chars");
    case ITEM_CHARACTER_GEN:  // Character Gen
      if (_charGen == CharGen::UNKNOWN) {
        return F("Unknown");  // If we don't know the state yet
      } else if (_charGen == CharGen::A) {
        return F("Gen A");
      } else {
        return F("Gen B");
      }
    case ITEM_LOWER_CASE_MOD:  // Lower-case Mod
      return _hasLowerCaseMod ? F("Enabled") : F("Disabled");
  }
  return nullptr;  // No config value for other indices
}

void VideoMenu::toggleCharacterMode() {
  // Briefly activate test signal for video operations
  BusScope bus;
  if (!bus.acquire(F("Video mode toggle"))) {
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    return;
  }
  Globals.logger.infoF(F("Test signal activated for character mode toggle"));

  // Get latest state
  _is64CharMode = Globals.cassette.is64CharacterMode();

  if (_is64CharMode) {
    Globals.logger.infoF(F("Switching to 32-character mode..."));
    Globals.cassette.set32CharacterMode();
    Globals.logger.infoF(F("Switched to 32-character mode"));
  } else {
    Globals.logger.infoF(F("Switching to 64-character mode..."));
    Globals.cassette.set64CharacterMode();
    Globals.logger.infoF(F("Switched to 64-character mode"));
  }

  // Get latest state
  _is64CharMode = Globals.cassette.is64CharacterMode();

  // Deactivate test signal after operation
  bus.release();
  Globals.logger.infoF(F("Test signal deactivated after character mode toggle"));

  // Redraw the menu to show updated config value
  refreshMenu();
}

void VideoMenu::toggleCharacterGen() {
  // Briefly activate test signal for video operations
  BusScope bus;
  if (!bus.acquire(F("Character generator toggle"))) {
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    return;
  }
  Globals.logger.infoF(F("Test signal activated for character generator toggle"));

  if (_charGen == CharGen::UNKNOWN) {
    Globals.logger.infoF(F("Switching to Character Generator A..."));
    Globals.cassette.setCharGenA();
    _charGen = CharGen::A;
    Globals.logger.infoF(F("Character Generator A selected"));
  } else {
    Globals.logger.infoF(F("Switching to Character Generator B..."));
    Globals.cassette.setCharGenB();
    _charGen = CharGen::B;
    Globals.logger.infoF(F("Character Generator B selected"));
  }

  // Deactivate test signal after operation
  bus.release();
  Globals.logger.infoF(F("Test signal deactivated after character generator toggle"));

  // Redraw the menu to show updated config value
  refreshMenu();
}

void VideoMenu::toggleLowerCaseMod() {
  // Get current state from globals
  _hasLowerCaseMod = Globals.getHasLowerCaseMod();

  // Toggle the state
  _hasLowerCaseMod = !_hasLowerCaseMod;

  // Update globals with new state
  Globals.setHasLowerCaseMod(_hasLowerCaseMod);

  // Log the change
  Globals.logger.info(_hasLowerCaseMod ? F("Lower-case mod toggled: Enabled")
                                       : F("Lower-case mod toggled: Disabled"));

  // Redraw the menu to show updated config value
  refreshMenu();
}
