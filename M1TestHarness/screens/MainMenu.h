#ifndef MAIN_MENU_H
#define MAIN_MENU_H

#include <MenuScreen.h>

#include "../HeldLineGate.h"

// The main menu: one row per area of the harness. A row opens a screen or a
// menu, but TESTMod, which each press steps through Unknown, No and Yes - LEFT
// back, as far as Unknown.
// Beside the rows of the tests it shows what each said when it last ran
// (Globals), beside Board Rev the revision that is set, beside TESTMod the
// answer and beside Target what is set to be on the cable ("Model I+EI" in
// short). HW Detection and Keyboard ask first where they would drive a line
// the last Bus Check found held: the row reads "Again?" until a second press
// opens it or the question lapses (HeldLineGate.h).
//
// Nothing is above it: MENU does nothing here. It does not touch the Model I.
class MainMenu : public MenuScreen {
 public:
  MainMenu();

  // The page in the title on the small panels (showMenuPage).
  void loop() override;
  // Notes whether LEFT chose the row: MenuScreen hands it on without the
  // button.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  // No row count beside the title's page on the small panels
  // (pagedListPosition(), Texts.h).
  ListPosition _getListPosition() const override;
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BOARD_REVISION,
    ITEM_TEST_MOD,
    ITEM_TARGET,
    ITEM_BUS_CHECK,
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

  uint8_t _titlePage = 0xFF;   // the page the title says (showMenuPage)
  HeldLineGate _heldLineGate;  // see HeldLineGate.h
  bool _stepBack = false;      // LEFT chose the row: TESTMod steps back
};

#endif  // MAIN_MENU_H
