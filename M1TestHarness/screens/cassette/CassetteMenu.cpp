#include "./CassetteMenu.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../config.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "./CassetteSongPlayerMenu.h"
#include "./CassetteTestSuiteConsole.h"

CassetteMenu::CassetteMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(F("Cassette"));

  // Create menu items dynamically - they'll be copied by _setMenuItems and these will be freed
  // automatically
  const __FlashStringHelper* menuItems[] = {F("Cass. Tests"), F("Song Player"), F("Motor Relay")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));

  _remoteActive = false;  // Initialize remote as inactive
}

void CassetteMenu::close() {
  // Deactivate remote if it's currently active when leaving the menu
  if (_remoteActive) {
    Globals.logger.infoF(F("Deactivating remote control before leaving cassette menu..."));

    // Briefly activate test signal for the deactivation operation. If the
    // bus cannot be taken the relay stays as it is; that has been logged.
    BusScope bus;
    if (bus.acquire(F("Cassette remote off"))) {
      Globals.cassette.deactivateRemote();
      _remoteActive = false;
      bus.release();

      Globals.logger.infoF(F("Remote control deactivated"));
    }
  }

  Globals.logger.infoF(F("Cassette Interface closed"));

  MenuScreen::close();
}

Screen* CassetteMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case ITEM_TEST_SUITE:
      return makeScreen<CassetteTestSuiteConsole>();

    case ITEM_SONG_PLAYER:  // Song Player
      return makeScreen<CassetteSongPlayerMenu>();

    case ITEM_REMOTE_CONTROL:  // the motor relay, on or off
      _toggleRemote();
      return nullptr;  // Stay on this screen

    case ITEM_BACK:  // Back to Main
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

const __FlashStringHelper* CassetteMenu::_getMenuItemConfigValueF(uint8_t index) {
  switch (index) {
    case ITEM_TEST_SUITE:
      // Why the row cannot be selected: work in progress, see
      // _isMenuItemEnabled().
      return HARNESS_EXPERIMENTAL != 0 ? nullptr : F("WIP");
    case ITEM_REMOTE_CONTROL:
      return _remoteActive ? F("On") : F("Off");
    default:
      return nullptr;
  }
}

void CassetteMenu::_toggleRemote() {
  // Briefly activate test signal for cassette operations
  BusScope bus;
  if (!bus.acquire(F("Cassette remote toggle"))) {
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    return;
  }
  Globals.logger.infoF(F("Test signal activated for remote toggle"));

  if (_remoteActive) {
    Globals.logger.infoF(F("Deactivating cassette remote control..."));
    Globals.cassette.deactivateRemote();
    _remoteActive = false;
    Globals.logger.infoF(F("Cassette remote control deactivated"));
  } else {
    Globals.logger.infoF(F("Activating cassette remote control..."));
    Globals.cassette.activateRemote();
    _remoteActive = true;
    Globals.logger.infoF(F("Cassette remote control activated"));
  }

  // Deactivate test signal after operation
  bus.release();
  Globals.logger.infoF(F("Test signal deactivated after remote toggle"));

  // Redraw the menu to show updated config value
  refreshMenu();
}

bool CassetteMenu::_isMenuItemEnabled(uint8_t index) const {
  switch (index) {
    case ITEM_TEST_SUITE:
      // Off unless the build asks for experimental features (config.h): the
      // suite does not judge what it measures yet. Today its steps record
      // readings and print OK regardless. A feature to complete, not to
      // remove; see the class comment in CassetteTestSuiteConsole.h.
      return HARNESS_EXPERIMENTAL != 0;
    default:
      return true;
  }
}
