#ifndef ROM_MENU_H
#define ROM_MENU_H

#include <MenuScreen.h>

// The ROM menu: detection (checksums and the ROM set), the viewer, and the
// dump of the four ROM areas to the serial port. The menu itself does not
// touch the Model I.
class ROMMenu : public MenuScreen {
 public:
  ROMMenu();

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_DETECTION,
    ITEM_CONTENTS,
    ITEM_DUMP,
    ITEM_COUNT
  };
};

// The start of a ROM screen's line for a socket: "ROM A 0000-0FFF".
void printRomSocket(Print& out, uint8_t socket, uint16_t first, uint16_t last);

#endif  // ROM_MENU_H
