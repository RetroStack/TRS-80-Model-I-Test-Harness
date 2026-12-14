#include "./AdvancedMenu.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "./AdvancedSignalController.h"
#include "./SignalGeneratorMenu.h"
#include "./SignalOscilloscope.h"

AdvancedMenu::AdvancedMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::advanced());

  const __FlashStringHelper* menuItems[] = {F("Oscilloscope"), ScreenName::signalGen()};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::ADVANCED));  // where it was left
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

Screen* AdvancedMenu::_getSelectedMenuItemScreen(int index) {
  if (_refused.any()) {
    _refused.clear();  // any press: the row shows its setting again
    refreshMenu();
  }
  if (index >= 0) {
    Globals.setMenuItem(MenuId::ADVANCED, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_OSCILLOSCOPE:
      return makeScreen<SignalOscilloscope>();
    case ITEM_SIGNAL_GENERATOR:
      // It drives whatever line the operator points it at.
      if (busMustNotBeTaken(AdvancedSignalController::who())) {
        _refused.mark(ITEM_SIGNAL_GENERATOR);
        refreshMenu();
        notifyIfShown(*this, busRefusedText());
        return nullptr;
      }
      return makeScreen<SignalGeneratorMenu>();

    case ITEM_BACK: {  // Back to Main
      // Stop the signal controller when leaving Advanced - but only when
      // actually leaving.
      Screen* next = makeScreen<MainMenu>();
      if (next != nullptr) {
        AdvancedSignals.end();
      }
      return next;
    }

    default:
      return nullptr;
  }
}

// "LOW" beside Signal Gen while it holds TEST* LOW: the Model I's CPU is off
// its bus and DRAM is not refreshed, here and in the oscilloscope too.
const __FlashStringHelper* AdvancedMenu::_getMenuItemConfigValueF(uint8_t index) {
  if (_refused.is(index)) {
    return busRefusedRowValue();
  }
  if (index == ITEM_SIGNAL_GENERATOR && AdvancedSignals.isTestSignalActive()) {
    return F("LOW");
  }
  return nullptr;
}
