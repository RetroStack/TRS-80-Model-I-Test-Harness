#ifndef VIDEO_MENU_H
#define VIDEO_MENU_H

#include <MenuScreen.h>

class VideoMenu : public MenuScreen {
 private:
  // Which character generator was selected last. It cannot be read back from
  // the machine, so it is unknown until this menu has selected one.
  enum class CharGen : uint8_t { UNKNOWN, A, B };
  CharGen _charGen;
  bool _is64CharMode;      // Track current character mode state
  bool _hasLowerCaseMod;   // Track current lower-case mod state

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
