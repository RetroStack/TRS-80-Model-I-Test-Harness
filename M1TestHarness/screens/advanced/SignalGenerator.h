
#ifndef SIGNAL_GENERATOR_H
#define SIGNAL_GENERATOR_H

#include <MenuScreen.h>

class SignalGenerator : public MenuScreen {
 public:
  SignalGenerator();

  bool open() override;
  void loop() override;

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper *_getMenuItemConfigValueF(uint8_t index) override;
  bool _isMenuItemEnabled(uint8_t index) const override;

 private:
  // Hazardous presses take two; see _confirmPress().
  bool _confirmPress(int index);
  int8_t _pendingIndex;         // row waiting for its second press, -1 if none
  unsigned long _pendingSince;  // millis() of the first press

  // Helper methods
  void _toggleAddressMode();
  void _toggleAddressCountDuration();
  void _toggleDataMode();
  void _toggleDataCountDuration();
  void _toggleRasSignal();
  void _toggleCasSignal();
  void _toggleMuxSignal();
  void _toggleReadSignal();
  void _toggleWriteSignal();
  void _toggleInSignal();
  void _toggleOutSignal();
  void _toggleWaitSignal();
  void _toggleInterruptSignal();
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
