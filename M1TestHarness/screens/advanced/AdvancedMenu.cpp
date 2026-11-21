#include "./AdvancedMenu.h"

#include <Arduino.h>

#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../MainMenu.h"
#include "./AdvancedSignalController.h"
#include "./SignalGenerator.h"
#include "./SignalOscilloscope.h"

AdvancedMenu::AdvancedMenu() : MenuScreen() {
  setTitleF(F("Advanced"));

  const __FlashStringHelper *menuItems[] = {F("Oscilloscope"), F("Signal Generator")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));

}

// The signal controller belongs to the screens of this menu: it takes the
// pins from the library when the menu opens and gives them back when the
// menu is left for the main menu (below). begin() does nothing when the
// controller is already running, which is the case on the way back from the
// oscilloscope or the signal generator.
bool AdvancedMenu::open() {
  AdvancedSignals.begin();
  return MenuScreen::open();
}

void AdvancedMenu::loop() {
  // Call parent loop first
  MenuScreen::loop();

  // Let the global signal controller handle signal updates
  AdvancedSignals.loop();
}

Screen *AdvancedMenu::_getSelectedMenuItemScreen(int index) {
  switch (index) {
    case ITEM_OSCILLOSCOPE:  // Signal Oscilloscope
      return makeScreen<SignalOscilloscope>();
    case ITEM_SIGNAL_GENERATOR:  // Change Signals
      return makeScreen<SignalGenerator>();

    case ITEM_BACK: {  // Back to Main
      // Stop the signal controller when leaving Advanced - but only when
      // actually leaving.
      Screen *next = makeScreen<MainMenu>();
      if (next != nullptr) {
        AdvancedSignals.end();
      }
      return next;
    }

    default:
      return nullptr;
  }
}
