#ifndef VIDEO_TEST_SCREENS_MENU_H
#define VIDEO_TEST_SCREENS_MENU_H

#include <MenuScreen.h>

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
// mode the Model I shows every second column of them.
class VideoTestScreensMenu : public MenuScreen {
 public:
  VideoTestScreensMenu();

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  static const int NO_TEST_SCREEN = -1;
  int _currentTestScreen;  // the pattern on the Model I's screen, or NO_TEST_SCREEN

  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_ALL_CHARACTERS,
    ITEM_FRAME,
    ITEM_WHITE,
    ITEM_BLACK,
    ITEM_ALL_AT,
    ITEM_ALL_FIRST_CHAR,
    ITEM_COUNT
  };
};

#endif  // VIDEO_TEST_SCREENS_MENU_H
