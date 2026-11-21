#ifndef VIDEO_MENU_H
#define VIDEO_MENU_H

#include <MenuScreen.h>

class VideoMenu : public MenuScreen {
 private:
  // The character mode as port 0xFF last read. It is read when the menu
  // opens and after a toggle, and shown from here in between: reading it
  // takes the bus. The other two settings are kept in Globals.
  bool _is64CharMode;

 public:
  VideoMenu();
  bool open() override;

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper *_getMenuItemConfigValueF(uint8_t index) override;

 private:
  void toggleCharacterMode();
  void toggleCharacterGen();
  void toggleLowerCaseMod();

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_MIRROR,
    ITEM_VRAM_VIEWER,
    ITEM_VRAM_TEST_SUITE,
    ITEM_CHARACTER_MODE,
    ITEM_CHARACTER_GEN,
    ITEM_LOWER_CASE_MOD,
    ITEM_TEST_SCREENS,
    ITEM_COUNT
  };
};

#endif  // VIDEO_MENU_H
