#ifndef VIDEO_MENU_H
#define VIDEO_MENU_H

#include <MenuScreen.h>

#include "../../HeldLineGate.h"
#include "../../RefusedRow.h"
#include "../../globals.h"

// The Video menu: the screen mirror, the video RAM viewer and tests, the
// test screens, and three settings.
//
// What it does to the Model I. Opening the menu takes the bus once to read
// the character mode from port 0xFF: "?" until it is read, "No bus" until
// the next press where the bus was refused. "Char Mode" and "Char Gen" each
// write that port; the mode is read back afterwards, the character generator
// cannot be and is shown as last written, "Not set" before. "Lowercase Mod"
// is a setting of the harness alone: whether bit 6 of video RAM is tested as
// memory. Screen Mirror and VRAM Tests ask first where they would drive a
// line the last Bus Check found held (HeldLineGate.h); beside VRAM Tests is
// what the suite said when it last ran.
//
// MENU leads back to the main menu.
class VideoMenu : public MenuScreen {
 public:
  VideoMenu();
  bool open() override;

  // The page in the title on the small panels (showMenuPage).
  void loop() override;

 protected:
  // No row count beside the title's page on the small panels
  // (pagedListPosition(), Texts.h).
  ListPosition _getListPosition() const override;
  Screen* _getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper* _getMenuItemConfigValueF(uint8_t index) override;

 private:
  // The menu's items, in the order they are shown.
  enum Item : int8_t {
    ITEM_BACK = -1,  // what the menu reports for MENU
    ITEM_MIRROR,
    ITEM_VRAM_VIEWER,
    ITEM_VRAM_TEST_SUITE,
    ITEM_VRAM_SINGLE_TEST,
    ITEM_CHARACTER_MODE,
    ITEM_CHARACTER_GEN,
    ITEM_LOWER_CASE_MOD,
    ITEM_TEST_SCREENS,
    ITEM_COUNT
  };

  void _toggleCharacterMode();
  void _toggleCharacterGen();
  void _toggleLowerCaseMod();

  uint8_t _titlePage = 0xFF;  // the page the title says (showMenuPage)
  RefusedRow _refused;
  // The character mode as port 0xFF last read, UNKNOWN until it has been.
  // It is read when the menu opens and after a toggle, and shown from here
  // in between: reading it takes the bus. The other two settings are kept
  // in Globals.
  CharMode _charMode;
  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

#endif  // VIDEO_MENU_H
