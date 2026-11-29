#ifndef DRAM_MENU_H
#define DRAM_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"

// The DRAM menu: the memory size the tests and the viewer use, the viewer,
// the RAM test suite, and one algorithm of it on its own.
//
// "DRAM Size" is a setting. Each press takes the next of the standard sizes
// (4, 8, 16, 32, 48 KB); a size marked "*" is one that hardware detection
// found and that is not a standard size. Beside "DRAM Tests" is what the
// suite said when it last ran. The menu itself does not touch the Model I.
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
  // The size row's value, "48KB" or, for a detected size that is not a
  // standard one, "47KB*": room for "65535KB*". A member, not static: it
  // lives while the menu does, on the heap, and not for good in static RAM.
  char _configBuffer[9];

  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_MEMORY_SIZE,
    ITEM_VIEWER,
    ITEM_TEST_SUITE,
    ITEM_SINGLE_TEST,
    ITEM_COUNT
  };

  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // DRAM_MENU_H
