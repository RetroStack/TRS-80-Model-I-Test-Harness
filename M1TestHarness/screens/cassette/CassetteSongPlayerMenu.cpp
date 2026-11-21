#include "./CassetteSongPlayerMenu.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../globals.h"
#include "./CassetteMenu.h"
#include "./CassetteSongData.h"

CassetteSongPlayerMenu::CassetteSongPlayerMenu() : MenuScreen() {
  setTitleF(F("Song Player"));

  const __FlashStringHelper *menuItems[] = {
      F("Imperial March"), F("Tetris Theme"),   F("Super Mario"),     F("Pac-Man"),
      F("Underworld"),     F("Simpsons Theme"), F("Game of Thrones"), F("Doom Theme")};
  static_assert(countOf(menuItems) == MAX_SONGS, "one menu item per song");
  setMenuItemsF(menuItems, countOf(menuItems));

  initializeSongs();

}

void CassetteSongPlayerMenu::initializeSongs() {
  _songs[0] = {"Imperial March", imperialMelody, imperialDurations, imperialMelodyLength, 120};
  _songs[1] = {"Tetris Theme", tetrisMelody, tetrisDurations, tetrisMelodyLength, 140};
  _songs[2] = {"Super Mario", marioMelody, marioDurations, marioMelodyLength, 180};
  _songs[3] = {"Pac-Man", pacmanMelody, pacmanDurations, pacmanMelodyLength, 120};
  _songs[4] = {"Underworld", underworldMelody, underworldDurations, underworldMelodyLength, 150};
  _songs[5] = {"Simpsons Theme", simpsonsMelody, simpsonsDurations, simpsonsMelodyLength, 160};
  _songs[6] = {"Game of Thrones", gameOfThronesMelody, gameOfThronesDurations,
               gameOfThronesMelodyLength, 100};
  _songs[7] = {"Doom Theme", doomMelody, doomDurations, doomMelodyLength, 120};
}

void CassetteSongPlayerMenu::playSong(int songIndex) {
  if (songIndex >= 0 && songIndex < MAX_SONGS && _songs[songIndex].name != nullptr) {
    // Activate test signal for cassette operations
    BusScope bus;
    if (!bus.acquire(F("Song player"))) {
      if (!isSmallDisplay()) {
        notifyF(busRefusedText());
      }
      return;
    }
    Globals.logger.infoF(F("Playing song: %s"), _songs[songIndex].name);

    // Refresh has to be OFF for the duration of the song, and the disarm must
    // come AFTER activateTestSignal() - that call re-arms refresh
    // unconditionally, which is why disarming before it had no effect.
    //
    // Cassette::play() times half-periods with delayMicroseconds(), a
    // cycle-counted busy loop. With the refresh ISR running, every note plays
    // flat and the song runs long, so refresh and correct pitch are mutually
    // exclusive here. Pitch wins: this is a play-a-tune feature, not a
    // diagnostic, and the Model I's DRAM contents are already not preserved
    // across it.
    Model1.deactivateMemoryRefresh();
    Globals.logger.infoF(F("Test signal activated for song playback"));

    // Play the song using PROGMEM-aware function (this is blocking - will return when complete)
    Globals.cassette.playSongPGM(_songs[songIndex].melody, _songs[songIndex].durations,
                                 _songs[songIndex].length, _songs[songIndex].tempo);

    // Deactivate test signal after playback. Do NOT call
    // activateMemoryRefresh() here: deactivateTestSignal() has already
    // disarmed refresh, and re-arming it with TEST released leaves the ISR
    // running with nothing to turn it off, permanently slowing the whole
    // harness. activateTestSignal() re-arms it correctly next time.
    bus.release();
    Globals.logger.infoF(F("Test signal deactivated after song playback"));

    Globals.logger.infoF(F("%s playback complete"), _songs[songIndex].name);
  }
}

Screen *CassetteSongPlayerMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case 0:  // Imperial March
      playSong(0);
      return nullptr;  // Stay on this screen

    case 1:  // Tetris Theme
      playSong(1);
      return nullptr;

    case 2:  // Super Mario
      playSong(2);
      return nullptr;

    case 3:  // Pac-Man
      playSong(3);
      return nullptr;

    case 4:  // Underworld
      playSong(4);
      return nullptr;

    case 5:  // Simpsons Theme
      playSong(5);
      return nullptr;

    case 6:  // Game of Thrones
      playSong(6);
      return nullptr;

    case 7:  // Doom Theme
      playSong(7);
      return nullptr;

    case -1:  // Back to Main
      return makeScreen<CassetteMenu>();

    default:
      return nullptr;
  }
}
