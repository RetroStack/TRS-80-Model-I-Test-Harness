#include "./BoardRevisionMenu.h"

#include <Arduino.h>

#include "../CountOf.h"
#include "../ScreenFactory.h"
#include "../globals.h"
#include "./MainMenu.h"

namespace {

// How long the Revision A caution waits for the confirming second press.
const unsigned long REV_A_CAUTION_MS = 3000;

}  // namespace

BoardRevisionMenu::BoardRevisionMenu() : MenuScreen() {
  setTitleF(F("Board Revision"));

  // Create menu items using the global board revision strings
  const __FlashStringHelper *menuItems[10];
  menuItems[0] = Globals.getBoardRevisionString(BoardRevision::UNKNOWN);
  menuItems[1] = Globals.getBoardRevisionString(BoardRevision::REV_A);
  menuItems[2] = Globals.getBoardRevisionString(BoardRevision::REV_D);
  menuItems[3] = Globals.getBoardRevisionString(BoardRevision::REV_E);
  menuItems[4] = Globals.getBoardRevisionString(BoardRevision::REV_G);
  menuItems[5] = Globals.getBoardRevisionString(BoardRevision::REV_TEC_10);
  menuItems[6] = Globals.getBoardRevisionString(BoardRevision::REV_TEC_20);
  menuItems[7] = Globals.getBoardRevisionString(BoardRevision::REV_TEC_30);
  menuItems[8] = Globals.getBoardRevisionString(BoardRevision::REV_TEC_40);
  menuItems[9] = Globals.getBoardRevisionString(BoardRevision::REV_TEC_50);
  setMenuItemsF(menuItems, countOf(menuItems));

}

void BoardRevisionMenu::loop() {
  MenuScreen::loop();

  // An unanswered caution lapses, and the row shows its value again.
  if (_revACaution.due(millis())) {
    refreshMenu();
  }
}

Screen *BoardRevisionMenu::_getSelectedMenuItemScreen(int index) {
  Screen *returnScreen = makeScreen<MainMenu>();

  switch (index) {
    case 0:  // Unknown
      Globals.logger.infoF(F("Setting board revision to Unknown"));
      Globals.setBoardRevision(BoardRevision::UNKNOWN);
      return returnScreen;

    case 1:  // Revision A
      // On a Rev A main board the buffer that drives RAS*, CAS* and MUX onto
      // the expansion connector is permanently enabled, so those lines stay
      // driven while the harness holds the bus and drives them too
      // (docs/constraints.md, section 19). Nothing is blocked, but the
      // operator is told before the choice takes effect: the first press
      // shows the caution, a second one within REV_A_CAUTION_MS selects.
      if (!(_revACaution.isArmed() && !_revACaution.due(millis()))) {
        _revACaution.arm(millis(), REV_A_CAUTION_MS);
        Globals.logger.warnF(
            F("Rev A keeps driving RAS*/CAS*/MUX under TEST* - press again to select"));
        refreshMenu();
        if (!isSmallDisplay()) {
          notifyF(F("Rev A drives RAS/CAS/MUX"), REV_A_CAUTION_MS);
        }
        delete returnScreen;  // not leaving yet
        return nullptr;
      }
      _revACaution.cancel();
      Globals.logger.infoF(F("Setting board revision to A"));
      Globals.setBoardRevision(BoardRevision::REV_A);
      return returnScreen;

    case 2:  // Revision D
      Globals.logger.infoF(F("Setting board revision to D"));
      Globals.setBoardRevision(BoardRevision::REV_D);
      return returnScreen;

    case 3:  // Revision E
      Globals.logger.infoF(F("Setting board revision to E"));
      Globals.setBoardRevision(BoardRevision::REV_E);
      return returnScreen;

    case 4:  // Revision G
      Globals.logger.infoF(F("Setting board revision to G"));
      Globals.setBoardRevision(BoardRevision::REV_G);
      return returnScreen;

    case 5:  // TEC 10
      Globals.logger.infoF(F("Setting board revision to TEC 10"));
      Globals.setBoardRevision(BoardRevision::REV_TEC_10);
      return returnScreen;

    case 6:  // TEC 20
      Globals.logger.infoF(F("Setting board revision to TEC 20"));
      Globals.setBoardRevision(BoardRevision::REV_TEC_20);
      return returnScreen;

    case 7:  // TEC 30
      Globals.logger.infoF(F("Setting board revision to TEC 30"));
      Globals.setBoardRevision(BoardRevision::REV_TEC_30);
      return returnScreen;

    case 8:  // TEC 40
      Globals.logger.infoF(F("Setting board revision to TEC 40"));
      Globals.setBoardRevision(BoardRevision::REV_TEC_40);
      return returnScreen;

    case 9:  // TEC 50
      Globals.logger.infoF(F("Setting board revision to TEC 50"));
      Globals.setBoardRevision(BoardRevision::REV_TEC_50);
      return returnScreen;

    case -1:  // Back (handled by menu system)
      return returnScreen;

    default:
      delete returnScreen;  // Clean up if we're not using it
      return nullptr;
  }
}

const __FlashStringHelper *BoardRevisionMenu::_getMenuItemConfigValueF(uint8_t index) {
  // Show current board revision selection indicator
  BoardRevision currentRevision = Globals.getBoardRevision();

  switch (index) {
    case 0:  // Unknown
      return (currentRevision == BoardRevision::UNKNOWN) ? F("<") : nullptr;

    case 1:  // Revision A
      if (_revACaution.isArmed()) {
        return F("Again?");  // caution shown, waiting for the second press
      }
      return (currentRevision == BoardRevision::REV_A) ? F("<") : nullptr;

    case 2:  // Revision D
      return (currentRevision == BoardRevision::REV_D) ? F("<") : nullptr;

    case 3:  // Revision E
      return (currentRevision == BoardRevision::REV_E) ? F("<") : nullptr;

    case 4:  // Revision G
      return (currentRevision == BoardRevision::REV_G) ? F("<") : nullptr;

    case 5:  // TEC 10
      return (currentRevision == BoardRevision::REV_TEC_10) ? F("<") : nullptr;

    case 6:  // TEC 20
      return (currentRevision == BoardRevision::REV_TEC_20) ? F("<") : nullptr;

    case 7:  // TEC 30
      return (currentRevision == BoardRevision::REV_TEC_30) ? F("<") : nullptr;

    case 8:  // TEC 40
      return (currentRevision == BoardRevision::REV_TEC_40) ? F("<") : nullptr;

    case 9:  // TEC 50
      return (currentRevision == BoardRevision::REV_TEC_50) ? F("<") : nullptr;

    default:
      return nullptr;
  }
}
