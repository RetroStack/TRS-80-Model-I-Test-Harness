#ifndef EXPANSION_MENU_H
#define EXPANSION_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"

// Exp Interface: what the harness can ask an Expansion Interface, with a
// Model I on its cable or without one: EI Check, the checks that write to its
// latches once the operator agrees (EI Writes), the RAM suite on its memory
// (EI RAM), one algorithm of it (EI Single), that memory in the viewer (EI
// Viewer), and a read of every port (Port Scan). Beside EI Check, EI Writes
// and EI RAM is what each said when it last ran.
//
// The menu does not touch the Model I or the interface: EI RAM's row asks
// first where the run would drive a line the last Bus Check found held, and
// that question reads only what Bus Check stored (HeldLineGate.h). MENU
// leads back to the main menu.
class ExpansionMenu : public MenuScreen {
 public:
  ExpansionMenu();
  // An unanswered held-line question lapses (HeldLineGate::lapsed()).
  void loop() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_CHECK,
    ITEM_WRITES,
    ITEM_RAM_TESTS,
    ITEM_SINGLE_TEST,
    ITEM_VIEWER,
    ITEM_SCAN,
    ITEM_COUNT
  };

  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // EXPANSION_MENU_H
