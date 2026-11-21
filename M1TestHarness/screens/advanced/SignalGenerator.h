
#ifndef SIGNAL_GENERATOR_H
#define SIGNAL_GENERATOR_H

#include <MenuScreen.h>

#include "./AdvancedSignalController.h"

class SignalGenerator : public MenuScreen {
 public:
  SignalGenerator();

  bool open() override;
  void loop() override;

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper *_getMenuItemConfigValueF(uint8_t index) override;
  const char *_getMenuItemConfigValue(uint8_t index) override;
  bool _isMenuItemEnabled(uint8_t index) const override;

 private:
  // Hazardous presses take two; see _confirmPress().
  bool _confirmPress(int index);
  int8_t _pendingIndex;         // row waiting for its second press, -1 if none
  unsigned long _pendingSince;  // millis() of the first press

  static GeneratorLine _lineOfItem(int index);

  // A counting bus shows its value: the text of that row, and the values the
  // menu was last drawn with.
  char _valueText[13];  // "Count 0x1234"
  uint16_t _shownAddress;
  uint8_t _shownData;
  void _toggleTestSignal();

 private:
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

#endif  // SIGNAL_GENERATOR_H
