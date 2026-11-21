#include "./CassetteSongPlayerMenu.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "./CassetteMenu.h"
#include "./CassetteSongData.h"

CassetteSongPlayerMenu::CassetteSongPlayerMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(F("Song Player"));

  // One item per song, by its name in the song table. (The menu copies the
  // list.)
  const __FlashStringHelper* menuItems[SONG_COUNT];
  for (uint8_t i = 0; i < SONG_COUNT; i++) {
    menuItems[i] = songName(i);
  }
  setMenuItemsF(menuItems, SONG_COUNT);
}

void CassetteSongPlayerMenu::_playSong(int songIndex) {
  if (songIndex >= 0 && songIndex < SONG_COUNT) {
    const Song song = songAt((uint8_t)songIndex);

    // Activate test signal for cassette operations
    BusScope bus;
    if (!bus.acquire(F("Song player"))) {
      if (!isSmallDisplay()) {
        notifyF(busRefusedText());
      }
      return;
    }
    Globals.logger.infoF(F("Playing song: %S"), songName((uint8_t)songIndex));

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
    Globals.cassette.playSongPGM(song.melody, song.durations, song.length, song.tempo);

    // Deactivate test signal after playback. Do NOT call
    // activateMemoryRefresh() here: deactivateTestSignal() has already
    // disarmed refresh, and re-arming it with TEST released leaves the ISR
    // running with nothing to turn it off, permanently slowing the whole
    // harness. activateTestSignal() re-arms it correctly next time.
    bus.release();
    Globals.logger.infoF(F("Test signal deactivated after song playback"));

    Globals.logger.infoF(F("%S playback complete"), songName((uint8_t)songIndex));
  }
}

Screen* CassetteSongPlayerMenu::_getSelectedMenuItemScreen(int index) {
  if (index == -1) {  // MENU
    return makeScreen<CassetteMenu>();
  }

  // Item n is song n; anything else is not a song and is ignored.
  _playSong(index);
  return nullptr;
}
