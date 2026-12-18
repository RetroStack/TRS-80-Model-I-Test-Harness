#include "./BoardRevisionMenu.h"

#include <Arduino.h>

#include "../../Buttons.h"
#include "../../RevisionHints.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"

namespace {

// A notification (Texts.h); the log line says it in full.
const char REV_A_NOTICE[] PROGMEM = "Rev A: press again";
static_assert(fitsNotification(sizeof(REV_A_NOTICE)), "a notification fits every panel");

}  // namespace

BoardRevisionMenu::BoardRevisionMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::boardRev());

  // Item n is the revision with the value n (BoardRevision.h). The menu copies the
  // list.
  const __FlashStringHelper* menuItems[BOARD_REVISION_COUNT];
  for (uint8_t i = 0; i < BOARD_REVISION_COUNT; i++) {
    menuItems[i] = Globals.getBoardRevisionString((BoardRevision)i);
  }
  setMenuItemsF(menuItems, BOARD_REVISION_COUNT);

  // The list opens on the revision that is set, not on its first row.
  _setSelectedMenuItemIndex((uint8_t)Globals.getBoardRevision());
}

void BoardRevisionMenu::loop() {
  MenuScreen::loop();
  showMenuPage(*this, ScreenName::boardRev(), BOARD_REVISION_COUNT, _titlePage);

  // An unanswered caution lapses, and the row shows its value again.
  if (_revACaution.lapsed(millis())) {
    refreshMenu();
  }
}

ListPosition BoardRevisionMenu::_getListPosition() const {
  return pagedListPosition(*this, MenuScreen::_getListPosition());
}

Screen* BoardRevisionMenu::_getSelectedMenuItemScreen(int index) {
  if (index == ITEM_BACK) {  // nothing changed
    return makeScreen<MainMenu>();
  }
  if (index < 0 || index >= BOARD_REVISION_COUNT) {
    return nullptr;
  }
  const BoardRevision revision = (BoardRevision)index;

  // On a Rev A main board the buffer that drives RAS*, CAS* and MUX onto
  // the expansion connector is permanently enabled, so those lines stay
  // driven while the harness holds the bus and drives them too
  // (docs/constraints.md, section 19). Nothing is blocked, but the
  // operator is told before the choice takes effect: the first press
  // shows the caution, a second one within ConfirmWindow::WINDOW_MS selects.
  if (revision == BoardRevision::REV_A) {
    const Confirm press = _revACaution.press(millis(), pressIsDeliberate);
    if (press == Confirm::IGNORED) {
      return nullptr;  // the stick that asked, still held: it does not answer
    }
    if (press == Confirm::ASKED) {
      oneActionPerPress();  // the press that asked does not also answer
      logWarn(TX("Config: Rev A keeps driving RAS*, CAS* and MUX under TEST* - press again"));
      refreshMenu();
      notifyOnEveryPanel(*this, (const __FlashStringHelper*)REV_A_NOTICE, ConfirmWindow::WINDOW_MS);
      return nullptr;  // not leaving yet
    }
  }

  Globals.setBoardRevision(revision);  // logs the change
  return makeScreen<MainMenu>();
}

const __FlashStringHelper* BoardRevisionMenu::_getMenuItemConfigValueF(uint8_t index) {
  if (index == (uint8_t)BoardRevision::REV_A && _revACaution.isArmed()) {
    return Text::again();  // caution shown, waiting for the second press
  }
  // The current selection is marked, and the rows that fit what HW
  // Detection saw say so: a hint, which sets nothing (RevisionHints.h).
  if (index == (uint8_t)Globals.getBoardRevision()) {
    return F("<");
  }
  return RevisionHints::fits((BoardRevision)index, Globals.getFittingBoards()) ? F("fits")
                                                                               : nullptr;
}
