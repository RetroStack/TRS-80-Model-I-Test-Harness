#include "./MainMenu.h"

#include <Arduino.h>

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
  setMenuItemsF(menuItems, 10);
}

Screen* MainMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case 0:  // Board Revision
      return makeScreen<BoardRevisionMenu>(BoardRevisionSource::MAIN_MENU);

    case 1:  // Bus Diagnostic - the boot check, run again on request
      return makeScreen<DiagnosticConsole>(true);

    case 2:  // Hardware Detection
      return makeScreen<HardwareDetectionConsole>();

    case 3:  // DRAM
      return makeScreen<DRAMMenu>();

    case 4:  // ROM
      return makeScreen<ROMMenu>();

    case 5:  // Cassette
      return makeScreen<CassetteMenu>();

    case 6:  // Video
      return makeScreen<VideoMenu>();

    case 7:  // Keyboard
      return makeScreen<KeyboardTester>();

    case 8: {  // Advanced
      // The signal controller takes the pins from the library; start it
      // only once the menu that stops it again exists.
      Screen* next = makeScreen<AdvancedMenu>();
      if (next != nullptr) {
        AdvancedSignals.begin();
      }
      return next;
    }

    case 9:  // About
      return makeScreen<AboutConsole>();

    default:
      // No action for invalid index
      return nullptr;
  }
}

const __FlashStringHelper* MainMenu::_getMenuItemConfigValueF(uint8_t index) {
  switch (index) {
    case 0:  // Board Revision
      return Globals.getBoardRevisionString(Globals.getBoardRevision());
    default:
      return nullptr;
  }
}

bool MainMenu::_isMenuItemEnabled(uint8_t index) const {
  // Every item here is implemented.
  return true;
}
