#ifndef ROM_MENU_H
#define ROM_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"

// The ROM menu: detection (checksums and the ROM set), the viewer, and the
// dump of the four ROM areas to the serial port. The menu itself does not
// touch the Model I. ROM Dump holds the bus for seconds: its row asks first
// where that would drive a line the last Bus Check found held
// (HeldLineGate.h). Beside ROM Detection is what it said when it last ran.
// MENU leads back to the main menu.
class ROMMenu : public MenuScreen {
 public:
  ROMMenu();
  // An unanswered held-line question lapses (HeldLineGate::lapsed()).
  void loop() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  // "Again?" on the row that asks about a held line, and ROM Detection's
  // last result beside its row.
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_DETECTION,
    ITEM_CONTENTS,
    ITEM_DUMP,
    ITEM_COUNT
  };

  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

// The start of a ROM screen's line for a socket: "ROM A 0000-0FFF", or
// "ROM A" without its range.
void printRomSocket(Print& out, uint8_t socket, uint16_t first, uint16_t last, bool range = true);
// A ROM area's sum, as ROM Detection and ROM Dump show it: four digits, after
// "0x" where `prefixed` (ConsoleFit::romSumPrefixed()).
void printRomSum(Print& out, uint16_t sum, bool prefixed);

#endif  // ROM_MENU_H
