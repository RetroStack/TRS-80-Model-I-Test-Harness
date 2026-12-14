#include "./CassetteMenu.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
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
}

void CassetteMenu::close() {
  // A relay written On is switched off on the way out. Where the bus cannot
  // be taken it stays On: the log says so, and the row shows it On when the
  // menu opens again.
  if (Globals.cassette.isRemoteActive()) {
    BusScope bus;
    if (bus.acquire(motorRelayWho())) {
      Globals.cassette.deactivateRemote();
      bus.release();
      logInfo(TX("Cassette: motor relay Off, on leaving the menu"));
    } else {
      logWarn(TX("Cassette: motor relay left On, bus not available"));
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
      if (!_heldLineGate.allows(*this, index, true)) {
        return nullptr;  // a line found held: asked first
      }
      return makeScreen<CassetteTestSuiteConsole>();

    case ITEM_SONG_PLAYER:  // Song Player
      return makeScreen<CassetteSongPlayerMenu>();

    case ITEM_REMOTE_CONTROL:  // the motor relay, on or off
      _toggleRemote();
      oneActionPerPress();  // once a press, however long it is held
      return nullptr;       // Stay on this screen

    case ITEM_BACK:  // Back to Main
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

const __FlashStringHelper* CassetteMenu::_getMenuItemConfigValueF(uint8_t index) {
  const __FlashStringHelper* asking = _heldLineGate.value(index);
  if (asking != nullptr) {
    return asking;
  }
  if (_refused.is(index)) {
    return busRefusedRowValue();
  }
  switch (index) {
    case ITEM_TEST_SUITE:  // the last run's result
      return Globals.getLastOutcomeMark(TestArea::CASSETTE);
    case ITEM_REMOTE_CONTROL:
      return Globals.cassette.isRemoteActive() ? F("On") : F("Off");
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
    notifyIfShown(*this, busRefusedText());
    return;
  }

  if (Globals.cassette.isRemoteActive()) {
    Globals.cassette.deactivateRemote();
  } else {
    Globals.cassette.activateRemote();
  }

  // Deactivate test signal after operation
  bus.release();

  // The relay is switched by a bit of port 0xFF and cannot be read back:
  // this is what was written.
  logInfo(TX("Cassette: motor relay %S"), Globals.cassette.isRemoteActive() ? F("On") : F("Off"));

  // Redraw the menu to show updated config value
  refreshMenu();
}

void CassetteMenu::loop() {
  MenuScreen::loop();
  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}
