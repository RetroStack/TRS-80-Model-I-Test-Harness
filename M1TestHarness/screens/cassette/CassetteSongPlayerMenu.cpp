#include "./CassetteSongPlayerMenu.h"

#include <Arduino.h>
#include <Cassette.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../SongTiming.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "./CassetteMenu.h"
#include "./CassetteSongData.h"

CassetteSongPlayerMenu::CassetteSongPlayerMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::songPlayer());

  // One item per song, by its name in the song table. (The menu copies the
  // list.)
  const __FlashStringHelper* menuItems[CassetteSongData::SONG_COUNT];
  for (uint8_t i = 0; i < CassetteSongData::SONG_COUNT; i++) {
    menuItems[i] = CassetteSongData::songName(i);
  }
  setMenuItemsF(menuItems, CassetteSongData::SONG_COUNT);
}

// The footer while a song plays, and the menu's own again after it. A panel
// without a footer says it in the title; the title's page comes back with
// the next loop(), which does not run while a song plays (showMenuPage()).
void CassetteSongPlayerMenu::_showFooter(bool playing) {
  if (playing) {
    const __FlashStringHelper* buttons[] = {Hint::holdToStop()};
    setButtonItemsF(buttons, countOf(buttons));
    cueInTitle(*this, Hint::holdToStop());
  } else {
    setMenuFooter(*this);
    cueInTitle(*this, ScreenName::songPlayer());
    _titlePage = 0xFF;
  }
  _drawFooter();
}

// Plays a song on the cassette output, note by note.
//
// The notes are played from here and not by the library's playSongPGM(),
// which returns when the song is over and not before - up to about half a
// minute in which nothing showed that anything was happening and nothing
// could stop it. The rhythm is the library's (SongTiming.h).
//
// The harness holds the bus for the whole song, and DRAM is not refreshed
// meanwhile (see below). MENU, held, stops the song after the current note.
void CassetteSongPlayerMenu::_playSong(int songIndex) {
  if (songIndex < 0 || songIndex >= CassetteSongData::SONG_COUNT) {
    return;
  }
  const CassetteSongData::Song song = CassetteSongData::songAt((uint8_t)songIndex);

  BusScope bus;
  if (!acquireForRow(bus, F("song player"), *this, _refused, (uint8_t)songIndex)) {
    return;
  }

  // Refresh has to be OFF for the duration of the song, and the disarm must
  // come AFTER the bus is taken - taking it re-arms refresh unconditionally,
  // which is why disarming before it had no effect.
  //
  // Cassette::play() times half-periods with delayMicroseconds(), a
  // cycle-counted busy loop. With the refresh ISR running, every note plays
  // flat and the song runs long, so refresh and correct pitch are mutually
  // exclusive here. Pitch wins: this is a play-a-tune feature, not a
  // diagnostic, and the Model I's DRAM contents are already not preserved
  // across it.
  Model1.deactivateMemoryRefresh();
  const unsigned long startedAt = millis();

  StatusLed::working();
  _showFooter(true);
  setProgressValue(0);
  M1Shield.display();

  uint8_t shownPercent = 0;
  uint16_t played = 0;
  bool stopped = false;
  for (; played < song.length; played++) {
    if (menuHeld()) {
      stopped = true;
      break;
    }

    const uint16_t note = CassetteSongData::songNoteHz(song, played);
    const uint32_t noteMs =
        SongTiming::noteMs(song.tempo, CassetteSongData::songNoteSixteenths(song, played));
    uint32_t silenceMs = noteMs;  // a rest is all silence
    if (note != REST) {
      Globals.cassette.play(note, SongTiming::soundMs(noteMs));
      silenceMs = SongTiming::silenceMs(noteMs);
    }

    // The progress bar is drawn in the silence after a note and its time is
    // taken off that silence, so that drawing does not stretch the rhythm.
    // It moves in steps of 5%: twenty times per song.
    const unsigned long silenceStartedAt = millis();
    const uint8_t percent = SongTiming::percentDone((uint16_t)(played + 1), song.length);
    if (percent >= shownPercent + 5 || percent == 100) {
      shownPercent = percent;
      setProgressValue(percent);
      M1Shield.display();
    }
    while (millis() - silenceStartedAt < silenceMs) {}
  }

  // Give the bus back. Do NOT call activateMemoryRefresh() here: releasing
  // the bus has already disarmed refresh, and re-arming it with TEST*
  // released leaves the ISR running with nothing to turn it off, permanently
  // slowing the whole harness. Taking the bus re-arms it correctly next time.
  bus.release();
  const unsigned long heldMs = millis() - startedAt;

  StatusLed::off();
  setProgressValue(0);
  _showFooter(false);
  M1Shield.display();

  // Logged once the bus is back: DRAM was not refreshed while the song
  // played, and that is the line a later memory fault has to be read with.
  if (stopped) {
    logWarn(TX("Cassette: %S stopped at note %u of %u, bus held %lu ms without DRAM refresh"),
            CassetteSongData::songName((uint8_t)songIndex), played, song.length, heldMs);
    waitForMenuRelease();  // the press that stopped the song does not also leave the menu
  } else {
    logWarn(TX("Cassette: played %S, bus held %lu ms without DRAM refresh"),
            CassetteSongData::songName((uint8_t)songIndex), heldMs);
  }

  // What every destructive feature says (Texts.h): the Model I's memory is
  // lost. Once a visit, after its first song, played or stopped.
  if (!_powerCycleSaid) {
    _powerCycleSaid = true;
    notifyOnEveryPanel(*this, Text::powerCycleShort());
  }
}

Screen* CassetteSongPlayerMenu::_getSelectedMenuItemScreen(int index) {
  if (index == ITEM_BACK) {
    return makeScreen<CassetteMenu>();
  }
  clearRefusedRow(*this, _refused);  // any press: the row shows its name alone again

  if (!_heldLineGate.allows(*this, index, true)) {
    return nullptr;  // a line found held: asked first
  }

  // Item n is song n; anything else is not a song and is ignored. Played
  // once a press: a RIGHT still held at its end does not start it again.
  _playSong(index);
  oneActionPerPress();
  return nullptr;
}

const __FlashStringHelper* CassetteSongPlayerMenu::_getMenuItemConfigValueF(uint8_t index) {
  const __FlashStringHelper* asking = _heldLineGate.value(index);
  if (asking != nullptr) {
    return asking;
  }
  return _refused.is(index) ? busRefusedRowValue() : nullptr;
}

void CassetteSongPlayerMenu::loop() {
  MenuScreen::loop();
  showMenuPage(*this, ScreenName::songPlayer(), CassetteSongData::SONG_COUNT, _titlePage);

  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}

ListPosition CassetteSongPlayerMenu::_getListPosition() const {
  return pagedListPosition(*this, MenuScreen::_getListPosition());
}
