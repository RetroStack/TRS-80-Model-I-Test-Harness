#include "./MainMenu.h"

#include <Arduino.h>

#include "../CountOf.h"
#include "../ScreenFactory.h"
#include "../globals.h"
#include "./BoardRevisionMenu.h"
#include "./DiagnosticConsole.h"
#include "./HardwareDetectionConsole.h"
#include "./about/AboutConsole.h"
#include "./advanced/AdvancedMenu.h"
#include "./advanced/AdvancedSignalController.h"
#include "./cassette/CassetteMenu.h"
#include "./dram/DRAMMenu.h"
#include "./keyboard/KeyboardTester.h"
#include "./rom/ROMMenu.h"
#include "./video/VideoMenu.h"

MainMenu::MainMenu() {
  setTitleF(F("Main Menu"));
  const __FlashStringHelper* menuItems[] = {
      F("Board Revision"), F("Bus Diagnostic"), F("Hardware Detection"), F("DRAM"), F("ROM"),
      F("Cassette"),       F("Video"),          F("Keyboard"),           F("Advanced"), F("About")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
}

Screen* MainMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case ITEM_BOARD_REVISION:  // Board Revision
      return makeScreen<BoardRevisionMenu>();

    case ITEM_BUS_DIAGNOSTIC:  // Bus Diagnostic - the boot check, run again on request
      return makeScreen<DiagnosticConsole>(true);

    case ITEM_HARDWARE_DETECTION:  // Hardware Detection
      return makeScreen<HardwareDetectionConsole>();

    case ITEM_DRAM:  // DRAM
      return makeScreen<DRAMMenu>();

    case ITEM_ROM:  // ROM
      return makeScreen<ROMMenu>();

    case ITEM_CASSETTE:  // Cassette
      return makeScreen<CassetteMenu>();

    case ITEM_VIDEO:  // Video
      return makeScreen<VideoMenu>();

    case ITEM_KEYBOARD:  // Keyboard
      return makeScreen<KeyboardTester>();

    case ITEM_ADVANCED: {  // Advanced
      // The signal controller takes the pins from the library; start it
      // only once the menu that stops it again exists.
      Screen* next = makeScreen<AdvancedMenu>();
      if (next != nullptr) {
        AdvancedSignals.begin();
      }
      return next;
    }

    case ITEM_ABOUT:  // About
      return makeScreen<AboutConsole>();

    default:
      // No action for invalid index
      return nullptr;
  }
}

const __FlashStringHelper* MainMenu::_getMenuItemConfigValueF(uint8_t index) {
  switch (index) {
    case ITEM_BOARD_REVISION:  // Board Revision
      return Globals.getBoardRevisionString(Globals.getBoardRevision());
    default:
      return nullptr;
  }
}

