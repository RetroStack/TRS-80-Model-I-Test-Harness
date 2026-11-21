#ifndef CASSETTE_SONG_PLAYER_MENU_H
#define CASSETTE_SONG_PLAYER_MENU_H

#include <MenuScreen.h>

class CassetteSongPlayerMenu : public MenuScreen {
 private:
  // Song data structures
  struct SongData {
    const char *name;
    const int *melody;
    const float *durations;
    size_t length;
    int tempo;
  };

  static const int MAX_SONGS = 8;
  SongData _songs[MAX_SONGS];

 public:
  CassetteSongPlayerMenu();

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;

 private:
  void initializeSongs();
  void playSong(int songIndex);
};

#endif  // CASSETTE_SONG_PLAYER_MENU_H
