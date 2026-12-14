#include "./VideoMenu.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "../common/MemoryViewerConsole.h"
#include "../common/RAMTestSuiteConsole.h"
#include "../common/RamSingleTestMenu.h"
#include "./ScreenMirror.h"
#include "./VideoTestScreensMenu.h"

VideoMenu::VideoMenu() : MenuScreen() {
  setMenuFooter(*this);
  setTitleF(ScreenName::video());

  // The labels stay in flash. setMenuItemsF() copies them to the heap, so
  // this array may go out of scope.
  const __FlashStringHelper* menuItems[] = {
      ScreenName::screenMirror(), F("VRAM Viewer"),         ScreenName::vramTests(),
      ScreenName::vramSingle(),   F("Char Mode"),           F("Char Gen"),
      F("Lowercase Mod"),         ScreenName::testScreens()};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::VIDEO));  // where it was left

  _charMode = CharMode::UNKNOWN;  // until open() has read the port
}

bool VideoMenu::open() {
  // Take the bus to read the current character mode. Without the bus
  // nothing is read, and the row says why until the next press.
  BusScope bus;
  const bool busTaken = bus.acquire(F("video menu"));
  if (busTaken) {
    _charMode = Globals.cassette.is64CharacterMode() ? CharMode::CHARS_64 : CharMode::CHARS_32;
    bus.release();
  } else {
    _refused.mark(ITEM_CHARACTER_MODE);
  }

  // Call parent implementation
  const bool result = MenuScreen::open();
  if (!busTaken) {
    notifyIfShown(*this, busRefusedText());
  }
  return result;
}

Screen* VideoMenu::_getSelectedMenuItemScreen(int index) {
  if (_refused.any()) {
    _refused.clear();  // any press: the row shows its setting again
    refreshMenu();
  }
  if (index >= 0) {
    Globals.setMenuItem(MenuId::VIDEO, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_MIRROR:  // the Model I's screen, shown on the harness (ScreenMirror)
      // It reads video RAM again and again, for as long as it is shown.
      if (!_heldLineGate.allows(*this, index, false)) {
        return nullptr;  // a line found held: asked first
      }
      return makeScreen<ScreenMirror>();

    case ITEM_VRAM_VIEWER:  // VRAM Viewer
      return makeScreen<MemoryViewerConsole>(MemoryViewer::Region::VIDEO_RAM);

    case ITEM_VRAM_TEST_SUITE:
      if (!_heldLineGate.allows(*this, index, true)) {
        return nullptr;  // a line found held: asked first
      }
      return makeScreen<RAMTestSuiteConsole>(TestArea::VRAM);

    case ITEM_VRAM_SINGLE_TEST:  // one algorithm of the suite
      return makeScreen<RamSingleTestMenu>(TestArea::VRAM);

    // A toggle switches once a press, however long it is held.
    case ITEM_CHARACTER_MODE:  // 64 or 32 characters to the line
      _toggleCharacterMode();
      oneActionPerPress();
      return nullptr;  // Stay on this screen

    case ITEM_CHARACTER_GEN:  // character generator A or B
      _toggleCharacterGen();
      oneActionPerPress();
      return nullptr;  // Stay on this screen

    case ITEM_LOWER_CASE_MOD:  // whether the lower-case modification is fitted
      _toggleLowerCaseMod();
      oneActionPerPress();
      return nullptr;  // Stay on this screen

    case ITEM_TEST_SCREENS:  // Test Screens
      return makeScreen<VideoTestScreensMenu>();

    case ITEM_BACK:  // Back to Main
      return makeScreen<MainMenu>();

    default:
      return nullptr;
  }
}

const __FlashStringHelper* VideoMenu::_getMenuItemConfigValueF(uint8_t index) {
  const __FlashStringHelper* asking = _heldLineGate.value(index);
  if (asking != nullptr) {
    return asking;
  }
  if (_refused.is(index)) {
    return busRefusedRowValue();
  }
  switch (index) {
    case ITEM_VRAM_TEST_SUITE:  // the result of the last run
      return Globals.getLastOutcomeMark(TestArea::VRAM);
    case ITEM_CHARACTER_MODE:
      return _charMode == CharMode::CHARS_64   ? F("64")
             : _charMode == CharMode::CHARS_32 ? F("32")
                                               : F("?");  // not read yet
    case ITEM_CHARACTER_GEN:  // the last one this menu selected; it cannot be read back
      switch (Globals.getCharGenWritten()) {
        case CharGen::A:
          return F("A");
        case CharGen::B:
          return F("B");
        case CharGen::UNKNOWN:
          break;
      }
      return F("Not set");  // the report's "not written"
    case ITEM_LOWER_CASE_MOD:
      return Globals.getHasLowerCaseMod() ? F("Yes") : F("No");
  }
  return nullptr;  // No config value for other indices
}

void VideoMenu::_toggleCharacterMode() {
  // Briefly activate test signal for video operations
  BusScope bus;
  if (!bus.acquire(F("character mode"))) {
    _refused.mark(ITEM_CHARACTER_MODE);
    refreshMenu();
    notifyIfShown(*this, busRefusedText());
    return;
  }

  // Toggle from the mode this menu wrote last. The port is only asked when
  // nothing has been written yet: its read-back has a settle time in the
  // library that no board has confirmed (docs/constraints.md, section 16),
  // and a port that always read "64" would make every press switch to 32.
  bool is64 = Globals.cassette.is64CharacterMode();
  if (Globals.getCharModeWritten() != CharMode::UNKNOWN) {
    is64 = Globals.getCharModeWritten() == CharMode::CHARS_64;
  }
  const bool want64 = !is64;

  if (want64) {
    Globals.cassette.set64CharacterMode();
  } else {
    Globals.cassette.set32CharacterMode();
  }
  Globals.setCharModeWritten(want64 ? CharMode::CHARS_64 : CharMode::CHARS_32);

  // What the menu shows is what the port reads now.
  const bool reads64 = Globals.cassette.is64CharacterMode();
  _charMode = reads64 ? CharMode::CHARS_64 : CharMode::CHARS_32;
  bus.release();

  // One line, after the fact. A read-back that differs from what was written
  // is the evidence that settles the timing question, so it is a warning.
  if (reads64 == want64) {
    logInfo(TX("Video: character mode %u set, port reads %u"), want64 ? 64 : 32, reads64 ? 64 : 32);
  } else {
    logWarn(TX("Video: character mode %u set, but port reads %u"), want64 ? 64 : 32,
            reads64 ? 64 : 32);
  }

  // Redraw the menu to show updated config value
  refreshMenu();
}

void VideoMenu::_toggleCharacterGen() {
  // Briefly activate test signal for video operations
  BusScope bus;
  if (!bus.acquire(F("character generator"))) {
    _refused.mark(ITEM_CHARACTER_GEN);
    refreshMenu();
    notifyIfShown(*this, busRefusedText());
    return;
  }

  // A to B, and anything else - B, or not selected yet - to A.
  const bool toB = Globals.getCharGenWritten() == CharGen::A;
  if (toB) {
    Globals.cassette.setCharGenB();
  } else {
    Globals.cassette.setCharGenA();
  }
  Globals.setCharGenWritten(toB ? CharGen::B : CharGen::A);
  bus.release();

  // The selection is written and cannot be read back.
  logInfo(TX("Video: character generator %S written"), toB ? F("B") : F("A"));

  // Redraw the menu to show updated config value
  refreshMenu();
}

void VideoMenu::_toggleLowerCaseMod() {
  Globals.setHasLowerCaseMod(!Globals.getHasLowerCaseMod());  // logs the change

  // Redraw the menu to show updated config value
  refreshMenu();
}

void VideoMenu::loop() {
  MenuScreen::loop();
  showMenuPage(*this, ScreenName::video(), ITEM_COUNT, _titlePage);

  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}
