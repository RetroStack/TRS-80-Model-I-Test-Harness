#ifndef ADVANCED_MENU_H
#define ADVANCED_MENU_H

#include <MenuScreen.h>

class AdvancedMenu : public MenuScreen {
 public:
  AdvancedMenu();

  bool open() override;
  void loop() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_OSCILLOSCOPE,
    ITEM_SIGNAL_GENERATOR,
    ITEM_COUNT
  };
};

#endif  // ADVANCED_MENU_H
