#ifndef BOARD_REVISION_MENU_H
#define BOARD_REVISION_MENU_H

#include <MenuScreen.h>

#include "../../Timing.h"

// The Board Rev menu: which main board the harness is plugged into. Nothing
// on the expansion connector tells the boards apart, so the operator says.
// Row n is the revision with the value n (BoardRevision.h); "<" marks the one
// that is set, and the list opens on it.
//
// What follows from the setting: the RAM tests name the chips of the board's
// family and, for a Japanese board, test all eight bits of video RAM.
// Selecting Rev A takes a second press after a caution: that board keeps
// driving RAS*, CAS* and MUX while the harness holds the bus
// (docs/constraints.md, section 19).
//
// The menu does not touch the Model I. A row sets its revision and leads
// back to the main menu; MENU leads back without a change.
class BoardRevisionMenu : public MenuScreen {
 public:
  BoardRevisionMenu();
  void loop() override;

 protected:
  // No row count beside the title's page on the small panels
  // (pagedListPosition(), Texts.h).
  ListPosition _getListPosition() const override;
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // Row n is the revision with the value n; the only item with a name is MENU's.
  enum Item : int8_t { ITEM_BACK = -1 };  // what the menu reports for MENU

  uint8_t _titlePage = 0xFF;  // the page the title says (showMenuPage)
  // Selecting Revision A takes two presses: the first shows the caution and
  // starts this window, a second one inside it selects. See the definition.
  ConfirmWindow _revACaution;
};

#endif  // BOARD_REVISION_MENU_H
