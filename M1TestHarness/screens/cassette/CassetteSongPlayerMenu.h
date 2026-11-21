#ifndef CASSETTE_SONG_PLAYER_MENU_H
#define CASSETTE_SONG_PLAYER_MENU_H

#include <MenuScreen.h>

// Plays one of the songs of CassetteSongData.h on the cassette output: one
// menu item per song.
class CassetteSongPlayerMenu : public MenuScreen {
 public:
  CassetteSongPlayerMenu();

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;

 private:
  void _playSong(int songIndex);
};

#endif  // CASSETTE_SONG_PLAYER_MENU_H
