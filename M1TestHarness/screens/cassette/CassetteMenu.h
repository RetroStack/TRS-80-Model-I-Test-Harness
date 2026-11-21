#ifndef CASSETTE_MENU_H
#define CASSETTE_MENU_H

#include <MenuScreen.h>

class CassetteMenu : public MenuScreen {
 private:
  bool _remoteActive;

 public:
  CassetteMenu();
  void close() override;

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper *_getMenuItemConfigValueF(uint8_t index) override;
  bool _isMenuItemEnabled(uint8_t index) const override;

 private:
  void toggleRemote();

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_TEST_SUITE,
    ITEM_SONG_PLAYER,
    ITEM_REMOTE_CONTROL,
    ITEM_COUNT
  };
};

#endif  // CASSETTE_MENU_H
