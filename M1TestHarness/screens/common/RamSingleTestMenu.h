#ifndef RAM_SINGLE_TEST_MENU_H
#define RAM_SINGLE_TEST_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"
#include "../../test_types.h"

// One algorithm of the RAM test suite on its own: the twelve algorithms as a
// menu, for the DRAM (DRAM > DRAM Single), the video RAM (Video > VRAM
// Single) or the Expansion Interface's RAM (Exp Interface > EI Single).
//
// A row opens the suite's screen with the passes of that algorithm
// (RamTests::passesOf): the same range, the same start prompt, the same
// summary - and MENU there leads back here, for the next one. What it is
// for: a fault that one algorithm shows can be looked at again, after a chip
// has been changed, without the whole suite. Like the suite's row, a row
// asks first where the run would drive a line the last Bus Check found held
// (HeldLineGate.h). The menu does not touch the Model I; the run it opens
// does. MENU leads back to the memory's menu: DRAM, Video or Exp Interface.
class RamSingleTestMenu : public MenuScreen {
 public:
  // `area` is TestArea::DRAM, TestArea::VRAM or TestArea::EI_RAM.
  explicit RamSingleTestMenu(TestArea area);

  // The page in the title on the small panels (showMenuPage).
  void loop() override;

 protected:
  // No row count beside the title's page on the small panels
  // (pagedListPosition(), Texts.h).
  ListPosition _getListPosition() const override;
  // A row: that algorithm on the area's RAM. MENU: the menu of the area.
  Screen* _getSelectedMenuItemScreen(int index) override;
  // "Again?" on the row that asks about a held line.
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // Row n is algorithm n; the only item with a name is MENU's.
  enum Item : int8_t { ITEM_BACK = -1 };  // what the menu reports for MENU

  uint8_t _titlePage = 0xFF;  // the page the title says (showMenuPage)
  TestArea _area;
  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // RAM_SINGLE_TEST_MENU_H
