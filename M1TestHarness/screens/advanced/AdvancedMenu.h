#ifndef ADVANCED_MENU_H
#define ADVANCED_MENU_H

#include <MenuScreen.h>

#include "../../RefusedRow.h"

// The Advanced menu: the oscilloscope and the signal generator, the two
// tools that work on the bus pins directly.
//
// What it does to the Model I. Opening this menu stops the library and hands
// the pins to AdvancedSignalController; from then on they are what the signal
// generator sets, and they stay so while the operator moves between the two
// tools. Leaving for the main menu releases every line and starts the library
// again. Nothing is driven until the operator sets it.
class AdvancedMenu : public MenuScreen {
 public:
  AdvancedMenu();

  bool open() override;
  void loop() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_OSCILLOSCOPE,
    ITEM_SIGNAL_GENERATOR,
    ITEM_COUNT
  };

  // Signal Gen refused on an interface's outward connector reads "No bus"
  // until the next press (RefusedRow.h).
  RefusedRow _refused;
};

#endif  // ADVANCED_MENU_H
