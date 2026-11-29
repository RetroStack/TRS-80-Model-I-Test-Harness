#ifndef MAIN_MENU_H
#define MAIN_MENU_H

#include <MenuScreen.h>

#include "../HeldLineGate.h"

// The main menu: one row per area of the harness. A row opens a screen or a
// menu. Beside the rows of the tests it shows what each said when it last ran
// (Globals), and beside Board Rev the revision that is set.
//
// Nothing is above it: MENU does nothing here. It does not touch the Model I.
class MainMenu : public MenuScreen {
 public:
  MainMenu();

  // The page in the title on the small panels (showMenuPage).
  void loop() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  uint8_t _titlePage = 0xFF;  // the page the title says (showMenuPage)
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BOARD_REVISION,
    ITEM_TARGET,
    ITEM_BUS_DIAGNOSTIC,
    ITEM_HARDWARE_DETECTION,
    ITEM_DIAGNOSIS,
    ITEM_DRAM,
    ITEM_ROM,
    ITEM_CASSETTE,
    ITEM_VIDEO,
    ITEM_KEYBOARD,
    ITEM_ADVANCED,
    ITEM_EXPANSION,
    ITEM_ABOUT,
    ITEM_SHIELD_TEST,
    ITEM_HELP,
    ITEM_COUNT
  };

  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // MAIN_MENU_H
