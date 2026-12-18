#ifndef SIGNAL_GENERATOR_MENU_H
#define SIGNAL_GENERATOR_MENU_H

#include <MenuScreen.h>

#include "../../Timing.h"
#include "./AdvancedSignalController.h"

// The signal generator: a menu in which each row sets what the harness puts
// on a part of the Model I's bus - TEST*, Walk all, a pattern on the
// address bus and one on the data bus with their step rates, and a level on
// each of nine control lines (floating, LOW or HIGH). The rows are the controller's
// settings, in its order (SignalRules::GeneratorSetting); RIGHT or SELECT on
// one chooses its next option, LEFT the one before. The settings live in
// AdvancedSignalController and stay in force in the oscilloscope.
// AdvancedMenu starts the controller and ends it when the operator leaves the
// menu; a second way into this screen would have to start it as well.
//
// What it does to the Model I. Whatever the operator sets. With TEST* on, the
// CPU is off the bus and DRAM is not refreshed: the machine's memory is lost.
// WAIT* and INT* can be set without TEST*; they are requests to a running
// CPU. The rows that would drive the bus need TEST* first and say so.
//
// What it guards (SignalRules.h). It asks for a second press before a
// setting that makes the harness and the Model I drive the data bus against
// each other, before a write strobe is asserted, and on a Rev A before RAS*,
// CAS* or MUX is driven to the level the board does not drive itself. While
// WR* is asserted the address does not enter 37E0-37FF, where a write is a
// command to the floppy controller. While RAS* is asserted and the data bus
// is driven it does not enter 3800-3BFF, where the keyboard would drive the
// data bus as well. Everything else is the operator's to know.
//
// MENU leads back to the Advanced menu, with every setting still in force.
class SignalGeneratorMenu : public MenuScreen {
 public:
  SignalGeneratorMenu();

  void loop() override;
  // Notes whether LEFT chose the row, before the menu acts on it.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  // No row count beside the title's page on the small panels
  // (pagedListPosition(), Texts.h).
  ListPosition _getListPosition() const override;
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;
  const char* _getMenuItemConfigValue(uint8_t index) override;
  bool _isMenuItemEnabled(uint8_t index) const override;

 private:
  // Row n is setting n (SignalRules::GeneratorSetting); the only item with a
  // name is MENU's.
  enum Item : int8_t { ITEM_BACK = -1 };  // what the menu reports for MENU
  // A moving bus's value is drawn again at most this often (_showsLive()).
  static const uint16_t LIVE_VALUE_MS = 1000;

  // Hazardous presses take two; see _confirmPress().
  bool _confirmPress(SignalRules::GeneratorSetting setting, uint8_t option);
  static bool _showsLive(SignalRules::GeneratorSetting setting);

  uint8_t _titlePage = 0xFF;  // the page the title says (showMenuPage)
  PendingChoice _pending;     // the row and the option waiting for a second press
  bool _stepBack = false;     // LEFT chose the row: the option before
  // A moving bus shows its value: the text of that row, and the values the
  // menu was last drawn with, and when.
  char _valueText[14];  // "Sweep1 0x0100"
  uint32_t _shownAt;
  uint16_t _shownAddress;
  uint8_t _shownData;
  uint8_t _shownWalk;
};

#endif  // SIGNAL_GENERATOR_MENU_H
