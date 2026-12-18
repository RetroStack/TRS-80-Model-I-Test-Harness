#ifndef VIDEO_TEST_SCREENS_MENU_H
#define VIDEO_TEST_SCREENS_MENU_H

#include <MenuScreen.h>

#include "../../RefusedRow.h"

// Test screens for the Model I's monitor: each row fills the video RAM with
// a pattern and says what the monitor should show. The operator compares.
// This is the one way to check the character generator and the video output,
// neither of which the harness can read.
//
// What it does to the Model I. A row takes the bus once and overwrites all
// 1024 bytes of video RAM; what was on the screen is gone. The menu stays
// open, and "<" marks the pattern that was written last.
//
// The patterns are laid out for 64 characters to the line. In 32-character
// mode the Model I shows every second column of them; All Characters is
// written for that mode then, each code to two cells in a row, so that
// every one of the 256 is on a cell that is shown. Frame's right edge is
// two columns wide for the same reason.
//
// The last two rows are the operator's answer, not patterns: "Looks right"
// and "Looks wrong", the one given marked "<". The answer is the one piece
// of evidence there is for the video chain - counters, sync, character
// generator, shift register, mixer - which the harness cannot read. Looks
// right puts those parts into the parts ledger as judged by eye; Looks wrong
// takes that back, and Diagnosis names them as the parts to look at after
// the monitor. Looks right is taken once All Characters and Frame have been
// shown in this visit, Looks wrong whenever a pattern is on the screen; the
// answer that is given already, in this visit or an earlier one, changes
// nothing. An answer takes no bus.
//
// MENU leads back to the Video menu; video RAM keeps the last pattern.
class VideoTestScreensMenu : public MenuScreen {
 public:
  VideoTestScreensMenu();

  // The page in the title on the small panels (showMenuPage).
  void loop() override;

 protected:
  // No row count beside the title's page on the small panels
  // (pagedListPosition(), Texts.h).
  ListPosition _getListPosition() const override;
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_ALL_CHARACTERS,
    ITEM_FRAME,
    ITEM_WHITE,
    ITEM_BLACK,
    ITEM_ALL_AT,
    ITEM_ALL_FIRST_CHAR,
    ITEM_LOOKS_RIGHT,  // the answers; the rows before them are the patterns
    ITEM_LOOKS_WRONG,
    ITEM_COUNT
  };
  static const uint8_t PATTERN_COUNT = ITEM_LOOKS_RIGHT;
  static const int NO_TEST_SCREEN = -1;
  // What the operator said of the picture.
  enum class Answer : uint8_t { NONE, YES, NO };

  uint8_t _titlePage = 0xFF;  // the page the title says (showMenuPage)
  RefusedRow _refused;
  int _currentTestScreen;  // the pattern on the Model I's screen, or NO_TEST_SCREEN
  Answer _answer;          // in this visit or an earlier one
  // The patterns shown in this visit, a bit each. Yes counts only once All
  // Characters and Frame are among them: a blank screen shows nothing of
  // the character generator.
  uint8_t _seen;
};

#endif  // VIDEO_TEST_SCREENS_MENU_H
