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

  _is64CharMode = true;  // the power-on mode, until open() has read the port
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
      _toggleCharacterMode();
      return nullptr;  // Stay on this screen

    case ITEM_CHARACTER_GEN:  // Character Gen (toggle A/B)
      _toggleCharacterGen();
      return nullptr;  // Stay on this screen

    case ITEM_LOWER_CASE_MOD:  // Lower-case Mod (toggle)
      _toggleLowerCaseMod();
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
    case ITEM_CHARACTER_GEN:  // the last one this menu selected; it cannot be read back
      switch (Globals.getCharGenWritten()) {
        case CharGen::A:
          return F("Gen A");
        case CharGen::B:
          return F("Gen B");
        case CharGen::UNKNOWN:
          break;
      }
      return F("Unknown");
    case ITEM_LOWER_CASE_MOD:  // Lower-case Mod
      return Globals.getHasLowerCaseMod() ? F("Enabled") : F("Disabled");
  }
  return nullptr;  // No config value for other indices
}

void VideoMenu::_toggleCharacterMode() {
  // Briefly activate test signal for video operations
  BusScope bus;
  if (!bus.acquire(F("Video mode toggle"))) {
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    return;
  }

  // Toggle from the mode this menu wrote last. The port is only asked when
  // nothing has been written yet: its read-back has no settle time in the
  // library (docs/constraints.md, section 16), and a port that always read
  // "64" would make every press switch to 32.
  bool is64 = Globals.cassette.is64CharacterMode();
  if (Globals.getCharModeWritten() != CharMode::UNKNOWN) {
    is64 = Globals.getCharModeWritten() == CharMode::CHARS_64;
  }
  const bool want64 = !is64;

  if (want64) {
    Globals.cassette.set64CharacterMode();
  } else {
    Globals.cassette.set32CharacterMode();
  }
  Globals.setCharModeWritten(want64 ? CharMode::CHARS_64 : CharMode::CHARS_32);

  // What the menu shows is what the port reads now.
  _is64CharMode = Globals.cassette.is64CharacterMode();
  bus.release();

  // One line, after the fact. A read-back that differs from what was written
  // is the evidence that settles the timing question, so it is a warning.
  if (_is64CharMode == want64) {
    Globals.logger.infoF(F("Video: character mode %u set, port reads %u"), want64 ? 64 : 32,
                         _is64CharMode ? 64 : 32);
  } else {
    Globals.logger.warnF(F("Video: character mode %u set, but port reads %u"), want64 ? 64 : 32,
                         _is64CharMode ? 64 : 32);
  }

  // Redraw the menu to show updated config value
  refreshMenu();
}

void VideoMenu::_toggleCharacterGen() {
  // Briefly activate test signal for video operations
  BusScope bus;
  if (!bus.acquire(F("Character generator toggle"))) {
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    return;
  }

  // A to B, and anything else - B, or not selected yet - to A.
  const bool toB = Globals.getCharGenWritten() == CharGen::A;
  if (toB) {
    Globals.cassette.setCharGenB();
  } else {
    Globals.cassette.setCharGenA();
  }
  Globals.setCharGenWritten(toB ? CharGen::B : CharGen::A);
  bus.release();

  Globals.logger.infoF(F("Video: character generator %S selected"), toB ? F("B") : F("A"));

  // Redraw the menu to show updated config value
  refreshMenu();
}

void VideoMenu::_toggleLowerCaseMod() {
  const bool hasLowerCaseMod = !Globals.getHasLowerCaseMod();
  Globals.setHasLowerCaseMod(hasLowerCaseMod);

  // Log the change
  Globals.logger.info(hasLowerCaseMod ? F("Lower-case mod toggled: Enabled")
                                      : F("Lower-case mod toggled: Disabled"));

  // Redraw the menu to show updated config value
  refreshMenu();
}
