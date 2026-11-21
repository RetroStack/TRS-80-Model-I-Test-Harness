#ifndef MAIN_MENU_H
#define MAIN_MENU_H

#include <MenuScreen.h>

class MainMenu : public MenuScreen {
 public:
  MainMenu();

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BOARD_REVISION,
    ITEM_BUS_DIAGNOSTIC,
    ITEM_HARDWARE_DETECTION,
    ITEM_DRAM,
    ITEM_ROM,
    ITEM_CASSETTE,
    ITEM_VIDEO,
    ITEM_KEYBOARD,
    ITEM_ADVANCED,
    ITEM_ABOUT,
    ITEM_SHIELD_TEST,
    ITEM_HELP,
    ITEM_COUNT
  };
};

#endif  // MAIN_MENU_H
