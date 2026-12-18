#ifndef CASSETTE_MENU_H
#define CASSETTE_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"
#include "../../RefusedRow.h"

// The Cassette menu: the cassette tests, the song player, and a row that
// switches the motor relay.
//
// What it does to the Model I. The relay is bit 2 of port 0xFF: each change
// takes the bus for one port write. The port cannot be read back for that
// bit, so the value shown is what was written last, which the library's
// Cassette keeps (Globals.cassette) from one visit to the next. On the way
// out a relay that is on is switched off; where the bus is not available
// then, it stays on, and the log says so. MENU leads back to the main menu.
//
// The cassette tests hold the bus for seconds, and write the port: their
// row asks first where that would drive a line the last Bus Check found held
// (HeldLineGate.h), as each song of the Song Player does.
//
// The cassette tests are experimental (config.h): their limits come from
// the circuit and have not been confirmed on machines, and their screen
// says so.
class CassetteMenu : public MenuScreen {
 public:
  CassetteMenu();
  void close() override;
  // An unanswered held-line question lapses (HeldLineGate::lapsed()).
  void loop() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_TEST_SUITE,
    ITEM_SONG_PLAYER,
    ITEM_REMOTE_CONTROL,
    ITEM_COUNT
  };

  void _toggleRemote();

  RefusedRow _refused;
  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // CASSETTE_MENU_H
