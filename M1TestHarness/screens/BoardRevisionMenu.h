#ifndef BOARD_REVISION_MENU_H
#define BOARD_REVISION_MENU_H

#include <MenuScreen.h>

#include "../Timing.h"

enum class BoardRevisionSource { MAIN_MENU };

class BoardRevisionMenu : public MenuScreen {
 public:
  BoardRevisionMenu(BoardRevisionSource source = BoardRevisionSource::MAIN_MENU);
  void loop() override;

 protected:
  Screen *_getSelectedMenuItemScreen(int index) override;
  const __FlashStringHelper *_getMenuItemConfigValueF(uint8_t index) override;

 private:
  BoardRevisionSource _source;

  // Selecting Revision A takes two presses: the first shows the caution and
  // starts this window, a second one inside it selects. See the definition.
  OneShotTimer _revACaution;
};

#endif  // BOARD_REVISION_MENU_H
