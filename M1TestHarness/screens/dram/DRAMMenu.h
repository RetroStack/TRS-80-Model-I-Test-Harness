#ifndef DRAM_MENU_H
#define DRAM_MENU_H

#include <MenuScreen.h>

class DRAMMenu : public MenuScreen {
 public:
  DRAMMenu();
  bool open() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const char* _getMenuItemConfigValue(uint8_t index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  void _toggleDRAMSize();
  static char _configBuffer[16];  // Static buffer for dynamic string formatting

  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_MEMORY_SIZE,
    ITEM_VIEWER,
    ITEM_TEST_SUITE,
    ITEM_SINGLE_TEST,
    ITEM_COUNT
  };
};

#endif  // DRAM_MENU_H
