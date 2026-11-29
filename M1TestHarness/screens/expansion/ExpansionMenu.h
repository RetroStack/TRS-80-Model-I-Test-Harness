#ifndef EXPANSION_MENU_H
#define EXPANSION_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"

// Exp Interface: what the harness can ask an Expansion Interface, with a
// Model I on its cable or without one.
class ExpansionMenu : public MenuScreen {
 public:
  ExpansionMenu();

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_CHECK,
    ITEM_RAM_TESTS,
    ITEM_COUNT
  };

  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // EXPANSION_MENU_H
