#ifndef CASSETTE_SONG_PLAYER_MENU_H
#define CASSETTE_SONG_PLAYER_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"
#include "../../RefusedRow.h"

// Plays one of the songs of CassetteSongData.h on the cassette output: one
// menu item per song. A song shows its progress and stops when MENU is held;
// the footer says so, or on a panel without one the title. The harness
// holds the Model I's bus for as long as a song plays, without DRAM refresh:
// a song asks first where that would drive a line the last Bus Check found
// held (HeldLineGate.h), and the first song of a visit is followed by the
// power-cycle notice. Where the bus is refused, the song's row says "No bus"
// until the next press.
//
// The menu stays open after a song. MENU leads back to the Cassette menu.
class CassetteSongPlayerMenu : public MenuScreen {
 public:
  CassetteSongPlayerMenu();

  // The page in the title on the small panels (showMenuPage).
  void loop() override;

 protected:
  // No row count beside the title's page on the small panels
  // (pagedListPosition(), Texts.h).
  ListPosition _getListPosition() const override;
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // Row n is song n; the only item with a name is MENU's.
  enum Item : int8_t { ITEM_BACK = -1 };  // what the menu reports for MENU

  void _playSong(int songIndex);
  void _showFooter(bool playing);

  uint8_t _titlePage = 0xFF;     // the page the title says (showMenuPage)
  bool _powerCycleSaid = false;  // the notice after the first song of a visit
  RefusedRow _refused;
  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // CASSETTE_SONG_PLAYER_MENU_H
