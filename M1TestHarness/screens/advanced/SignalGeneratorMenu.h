#ifndef SIGNAL_GENERATOR_MENU_H
#define SIGNAL_GENERATOR_MENU_H

#include <MenuScreen.h>

#include "../../Timing.h"
#include "./AdvancedSignalController.h"

// The signal generator: a menu in which each row sets what the harness puts
// on a part of the Model I's bus - TEST*, a pattern on the address bus and
// one on the data bus with their step rates, and a level on each of nine
// control lines (floating, LOW or HIGH). The settings live in
// AdvancedSignalController and stay in force in the oscilloscope. AdvancedMenu
// starts the controller and ends it when the operator leaves the menu; a
// second way into this screen would have to start it as well.
//
// What it does to the Model I. Whatever the operator sets. With TEST* on, the
// CPU is off the bus and DRAM is not refreshed: the machine's memory is lost.
// WAIT* and INT* can be set without TEST*; they are requests to a running
// CPU. The rows that would drive the bus need TEST* first and say so.
//
// What it guards (SignalRules.h). It asks for a second press before a
// setting that makes the harness and the Model I drive the data bus against
// each other, and before a write strobe is asserted. While WR* is asserted
// the address does not enter 0x37E0-0x37FF, where a write is a command to
// the floppy controller. While RAS* is asserted and the data bus is driven it
// does not enter 0x3800-0x3BFF, where the keyboard would drive the data bus
// as well. Everything else is the operator's to know.
class SignalGeneratorMenu : public MenuScreen {
 public:
  SignalGeneratorMenu();

  void loop() override;

 protected:
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;
  const char* _getMenuItemConfigValue(uint8_t index) override;
  bool _isMenuItemEnabled(uint8_t index) const override;

 private:
  uint8_t _titlePage = 0xFF;  // the page the title says (showMenuPage)
  // Hazardous presses take two; see _confirmPress().
  bool _confirmPress(int index);
  int8_t _pendingIndex;    // row waiting for its second press, -1 if none
  ConfirmWindow _pending;  // from the first press

  static GeneratorLine _lineOfItem(int index);

  // A counting bus shows its value: the text of that row, and the values the
  // menu was last drawn with.
  char _valueText[13];  // "Count 0x1234"
  uint16_t _shownAddress;
  uint8_t _shownData;
  void _toggleTestSignal();

  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_TEST_SIGNAL,
    ITEM_ADDRESS,
    ITEM_ADDRESS_COUNT,
    ITEM_DATA,
    ITEM_DATA_COUNT,
    ITEM_RAS,
    ITEM_CAS,
    ITEM_MUX,
    ITEM_READ,
    ITEM_WRITE,
    ITEM_IN,
    ITEM_OUT,
    ITEM_WAIT,
    ITEM_INTERRUPT,
    ITEM_COUNT
  };
};

#endif  // SIGNAL_GENERATOR_MENU_H
