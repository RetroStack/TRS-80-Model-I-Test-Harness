#include "./VideoTestScreensMenu.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../CountOf.h"
#include "../../FlashList.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./VideoMenu.h"

namespace {

// What the screens "White", "Black", "All @" and "All 1st Char" fill video
// RAM with, in the order of their menu items: a full graphics block, a
// space, and the characters with the codes 0x40 and 0x00.
const uint8_t TEST_SCREEN_FILL[] PROGMEM = {0xFF, 0x20, 0x40, 0x00};

// The screens, as the menu and the log name them.
constexpr char TEST_SCREEN_LABELS[] PROGMEM =
    "All Characters\0"
    "Frame\0"
    "White\0"
    "Black\0"
    "All @\0"
    "All 1st Char\0"
    "Looks right?\0";
const uint8_t TEST_SCREEN_LABEL_SIZE = FlashList::longest(TEST_SCREEN_LABELS) + 1;

// What the Model I's monitor should show for each screen, in the order of
// the menu, and last All Characters in 32-character mode. The character
// generator cannot be read from the bus, so looking is the whole test, and
// this says what to look for, each a notification (Texts.h): an entry that
// does not fit one does not compile.
const uint8_t TEST_SCREEN_EXPECT_SIZE = NOTIFICATION_CHARS + 1;
const char TEST_SCREEN_EXPECT[][TEST_SCREEN_EXPECT_SIZE] PROGMEM = {
    "256 codes, 4 times", "Border, all 4 edges", "Every cell lit",     "Screen blank",
    "Every cell an @",    "Every cell: 0x00",    "256 codes, 2 times",
};

}  // namespace

VideoTestScreensMenu::VideoTestScreensMenu() : MenuScreen() {
  static_assert(countOf(TEST_SCREEN_EXPECT) == PATTERN_COUNT + 1,
                "one expectation per pattern, and All Characters in 32-character mode");
  setMenuFooter(*this);
  setTitleF(ScreenName::testScreens());

  _currentTestScreen = NO_TEST_SCREEN;
  _answer = Globals.getEvidence().pictureGood ? Answer::YES : Answer::NONE;
  _seen = 0;

  static_assert(FlashList::entries(TEST_SCREEN_LABELS) == ITEM_COUNT,
                "menu items and Item enum differ");
  const __FlashStringHelper* menuItems[ITEM_COUNT];
  for (uint8_t i = 0; i < ITEM_COUNT; i++) {
    menuItems[i] = (const __FlashStringHelper*)FlashList::nth(TEST_SCREEN_LABELS, i);
  }
  setMenuItemsF(menuItems, countOf(menuItems));

  static_assert(ITEM_ALL_FIRST_CHAR - ITEM_WHITE + 1 == countOf(TEST_SCREEN_FILL),
                "one fill character for each of the four filled screens");
}

Screen* VideoTestScreensMenu::_getSelectedMenuItemScreen(int index) {
  clearRefusedRow(*this, _refused);  // any press: the rows show their marks again
  if (index == ITEM_BACK) {
    return makeScreen<VideoMenu>();
  }
  // A screen written, or an answer given, once a press: held, the answer
  // would flip and the pattern be written again and again.
  oneActionPerPress();

  if (index == ITEM_LOOKS_RIGHT) {
    // An answer is about a pattern: without one there is nothing to judge.
    if (_currentTestScreen == NO_TEST_SCREEN) {
      logInfo(TX("Video: no test screen is shown, nothing to judge"));
      notifyOnEveryPanel(*this, F("Show a screen first"));
      return nullptr;
    }
    const uint8_t needed = (uint8_t)((1 << ITEM_ALL_CHARACTERS) | (1 << ITEM_FRAME));
    if (_answer != Answer::YES && (_seen & needed) != needed) {
      logInfo(TX("Video: show All Characters and Frame first"));
      notifyOnEveryPanel(*this, F("Show Chars+Frame"));
      return nullptr;
    }
    // Which patterns the answer is about, for whoever reads it later.
    char seen[ITEM_COUNT * TEST_SCREEN_LABEL_SIZE];
    seen[0] = '\0';
    for (uint8_t pattern = 0; pattern < PATTERN_COUNT; pattern++) {
      if (_seen & (1 << pattern)) {
        if (seen[0] != '\0') {
          strcat(seen, ", ");
        }
        strcat_P(seen, FlashList::nth(TEST_SCREEN_LABELS, pattern));
      }
    }
    logInfo(TX("Video: judged with %s shown"), seen);
    _answer = _answer == Answer::YES ? Answer::NO : Answer::YES;
    Globals.setPictureJudged(_answer == Answer::YES);
    refreshMenu();
    return nullptr;
  }

  // TEST*, which takes the Model I's bus, for the screen's writes.
  BusScope bus;
  if (!acquireForRow(bus, F("video test screen"), *this, _refused, (uint8_t)index)) {
    return nullptr;
  }

  // The writes below go to the library at once, past Model1Io's guard
  // (WriteGuard.h), as the library's own video writes do: every address is
  // in video RAM, 3C00-3FFF (Globals.video's window), outside both blocks
  // the guard refuses. A fill of 1024 bytes is not held up by a check of
  // each.
  bool thirtyTwo = false;  // All Characters laid out for 32 to the line
  switch (index) {
    case ITEM_ALL_CHARACTERS: {  // All Characters
      // In 32-character mode the Model I shows only the even cells: code i
      // at cell i would never show an odd code. There each code goes to two
      // cells in a row, the even one shown. The mode is the one Char Mode
      // wrote last, as VideoMenu toggles it, and the port's only where
      // nothing was written (its read-back settle time is unconfirmed,
      // docs/constraints.md, section 16).
      const CharMode written = Globals.getCharModeWritten();
      thirtyTwo = written == CharMode::UNKNOWN ? !Globals.cassette.is64CharacterMode()
                                               : written == CharMode::CHARS_32;
      const uint8_t shift = thirtyTwo ? 1 : 0;
      const uint16_t videoAddress = Globals.video.getAddress(0, 0);
      for (uint16_t i = 0; i < MemoryMap::VIDEO_RAM_BYTES; i++) {
        Model1.writeMemory(videoAddress + i, (uint8_t)((i >> shift) & 0xFF));
      }
      break;
    }

    case ITEM_FRAME: {  // Frame

      Globals.video.cls();
      for (uint16_t i = 0; i < 64; i++) {
        Model1.writeMemory(Globals.video.getAddress(i, 0), 0xFF);
        Model1.writeMemory(Globals.video.getAddress(i, 15), 0xFF);
      }
      // The right edge is two columns wide. In 32-character mode the Model I
      // shows only the even columns, so a border in column 63 alone would not
      // be displayed and the frame would look open on the right.
      for (uint16_t i = 1; i < 15; i++) {
        Model1.writeMemory(Globals.video.getAddress(0, i), 0xFF);
        Model1.writeMemory(Globals.video.getAddress(62, i), 0xFF);
        Model1.writeMemory(Globals.video.getAddress(63, i), 0xFF);
      }
      break;
    }

    case ITEM_WHITE:
    case ITEM_BLACK:
    case ITEM_ALL_AT:
    case ITEM_ALL_FIRST_CHAR:
      // The whole screen filled with one character.
      Model1.fillMemory(pgm_read_byte(&TEST_SCREEN_FILL[index - ITEM_WHITE]),
                        Globals.video.getAddress(0, 0), MemoryMap::VIDEO_RAM_BYTES);
      break;
  }

  bus.release();
  logInfo(TX("Video: test screen %S written%S"), FlashList::nth(TEST_SCREEN_LABELS, (uint8_t)index),
          thirtyTwo ? F(", 32 to the line") : F(""));

  // Remember the test screen selected to highlight it
  _currentTestScreen = index;
  _seen = (uint8_t)(_seen | (1 << index));

  // Redraw the menu to show updated config value
  refreshMenu();

  notifyOnEveryPanel(
      *this, (const __FlashStringHelper*)TEST_SCREEN_EXPECT[thirtyTwo ? PATTERN_COUNT : index]);

  return nullptr;
}

const __FlashStringHelper* VideoTestScreensMenu::_getMenuItemConfigValueF(uint8_t index) {
  if (_refused.is(index)) {
    return busRefusedRowValue();
  }
  if (index == _currentTestScreen) {
    return F("<");  // the pattern on the Model I's screen now
  }
  if (index == ITEM_LOOKS_RIGHT) {
    return _answer == Answer::NONE ? F("-") : Text::yesNo(_answer == Answer::YES);
  }
  return nullptr;  // No config value for other indices
}

void VideoTestScreensMenu::loop() {
  MenuScreen::loop();
  showMenuPage(*this, ScreenName::testScreens(), ITEM_COUNT, _titlePage);
}

ListPosition VideoTestScreensMenu::_getListPosition() const {
  return pagedListPosition(*this, MenuScreen::_getListPosition());
}
