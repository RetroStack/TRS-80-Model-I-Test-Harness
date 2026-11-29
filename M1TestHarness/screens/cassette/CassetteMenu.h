#ifndef CASSETTE_MENU_H
#define CASSETTE_MENU_H

#include <MenuScreen.h>

#include "../../RefusedRow.h"

// The Cassette menu: the cassette tests, the song player, and a row that
// switches the motor relay.
//
// What it does to the Model I. The relay is bit 2 of port 0xFF: each change
// takes the bus for one port write. The port cannot be read back for that
// bit, so the value shown is what this menu wrote last. On the way out to
// the main menu a relay that is on is switched off.
//
// The cassette tests are offered only in a build with HARNESS_EXPERIMENTAL
// (config.h); otherwise the row shows "WIP" and cannot be opened.
class CassetteMenu : public MenuScreen {
 public:
  CassetteMenu();
  void close() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;
  bool _isMenuItemEnabled(uint8_t index) const override;

 private:
  bool _remoteActive;
  RefusedRow _refused;

  void _toggleRemote();

  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_TEST_SUITE,
    ITEM_SONG_PLAYER,
    ITEM_REMOTE_CONTROL,
    ITEM_COUNT
  };
};

#endif  // CASSETTE_MENU_H
