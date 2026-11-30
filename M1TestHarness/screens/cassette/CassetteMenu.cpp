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

namespace {

// What the bus calls the relay row.
const __FlashStringHelper* motorRelayWho() {
  return F("motor relay");
}

}  // namespace

CassetteMenu::CassetteMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::cassette());

  // The labels stay in flash. setMenuItemsF() copies them to the heap, so
  // this array may go out of scope.
  const __FlashStringHelper* menuItems[] = {ScreenName::cassTests(), ScreenName::songPlayer(),
                                            F("Motor Relay")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::CASSETTE));  // where it was left

  _remoteActive = false;  // Initialize remote as inactive
}

void CassetteMenu::close() {
  // Deactivate remote if it's currently active when leaving the menu
  if (_remoteActive) {
    // Briefly activate test signal for the deactivation operation. If the
    // bus cannot be taken the relay stays as it is; that has been logged.
    BusScope bus;
    if (bus.acquire(motorRelayWho())) {
      Globals.cassette.deactivateRemote();
      _remoteActive = false;
      bus.release();

      Globals.logger.infoF(F("Cassette: motor relay Off, on leaving the menu"));
    }
  }

  MenuScreen::close();
}

Screen* CassetteMenu::_getSelectedMenuItemScreen(int index) {
  if (_refused.any()) {
    _refused.clear();  // any press: the row shows its setting again
    refreshMenu();
  }
  if (index >= 0) {
    Globals.setMenuItem(MenuId::CASSETTE, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_TEST_SUITE:
      // The row can be opened only in an experimental build (below). Asking
      // the same constant here keeps the suite out of every other build's
      // flash: it is compiled everywhere and linked only where it is offered.
      return HARNESS_EXPERIMENTAL != 0 ? makeScreen<CassetteTestSuiteConsole>() : nullptr;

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
  if (_refused.is(index)) {
    return busRefusedRowValue();
  }
  switch (index) {
    case ITEM_TEST_SUITE:
      // Why the row cannot be selected: experimental, see
      // _isMenuItemEnabled(). Where it can, the last run's result.
      return HARNESS_EXPERIMENTAL != 0 ? Globals.getLastOutcomeMark(TestArea::CASSETTE) : F("WIP");
    case ITEM_REMOTE_CONTROL:
      return _remoteActive ? F("On") : F("Off");
    default:
      return nullptr;
  }
}

void CassetteMenu::_toggleRemote() {
  // Briefly activate test signal for cassette operations
  BusScope bus;
  if (!bus.acquire(motorRelayWho())) {
    _refused.mark(ITEM_REMOTE_CONTROL);
    refreshMenu();
    if (!isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    return;
  }

  if (_remoteActive) {
    Globals.cassette.deactivateRemote();
    _remoteActive = false;
  } else {
    Globals.cassette.activateRemote();
    _remoteActive = true;
  }

  // Deactivate test signal after operation
  bus.release();

  // The relay is switched by a bit of port 0xFF and cannot be read back:
  // this is what was written.
  Globals.logger.infoF(F("Cassette: motor relay %S"), _remoteActive ? F("On") : F("Off"));

  // Redraw the menu to show updated config value
  refreshMenu();
}

bool CassetteMenu::_isMenuItemEnabled(uint8_t index) const {
  switch (index) {
    case ITEM_TEST_SUITE:
      // Off unless the build asks for experimental features (config.h): the
      // suite judges what it measures, but against limits that come from the
      // circuit and have not been confirmed on machines. See the class
      // comment in CassetteTestSuiteConsole.h.
      return HARNESS_EXPERIMENTAL != 0;
    default:
      return true;
  }
}
