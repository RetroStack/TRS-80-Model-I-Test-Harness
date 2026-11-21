#ifndef VIDEO_TEST_SCREENS_MENU_H
#define VIDEO_TEST_SCREENS_MENU_H

#include <MenuScreen.h>

class VideoTestScreensMenu : public MenuScreen {
 private:
  static const int NO_TEST_SCREEN = -1;
  int _currentTestScreen;  // the pattern on the Model I's screen, or NO_TEST_SCREEN

 public:
  VideoTestScreensMenu();

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper *_getMenuItemConfigValueF(uint8_t index) override;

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
    ITEM_COUNT
  };
};

#endif  // VIDEO_TEST_SCREENS_MENU_H
