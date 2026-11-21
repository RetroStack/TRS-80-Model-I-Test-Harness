#ifndef ROM_MENU_H
#define ROM_MENU_H

#include <MenuScreen.h>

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

#endif  // ROM_MENU_H
