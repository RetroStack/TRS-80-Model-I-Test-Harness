#include "./ExpansionMenu.h"

#include <Arduino.h>

#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "./EiCheckConsole.h"

ExpansionMenu::ExpansionMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(F("Exp Interface"));
  const __FlashStringHelper* menuItems[] = {F("EI Check")};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::EXPANSION));  // where it was left
}

Screen* ExpansionMenu::_getSelectedMenuItemScreen(int index) {
  if (index >= 0) {
    Globals.setMenuItem(MenuId::EXPANSION, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_CHECK:
      return makeScreen<EiCheckConsole>();

    case ITEM_BACK:
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

// The result of the last run beside its row.
const __FlashStringHelper* ExpansionMenu::_getMenuItemConfigValueF(uint8_t index) {
  return index == ITEM_CHECK ? Globals.getLastOutcomeMark(TestArea::EI_CHECK) : nullptr;
}
