#include "./MainMenu.h"

#include <Arduino.h>

#include "../Buttons.h"
#include "../CountOf.h"
#include "../ScreenFactory.h"
#include "../Texts.h"
#include "../globals.h"
#include "./BusCheckConsole.h"
#include "./HardwareDetectionConsole.h"
#include "./about/AboutConsole.h"
#include "./advanced/AdvancedMenu.h"
#include "./board/BoardRevisionMenu.h"
#include "./cassette/CassetteMenu.h"
#include "./diagnosis/DiagnosisConsole.h"
#include "./dram/DRAMMenu.h"
#include "./expansion/ExpansionMenu.h"
#include "./keyboard/KeyboardTester.h"
#include "./rom/ROMMenu.h"
#include "./shield/ShieldTestConsole.h"
#include "./target/TargetConsole.h"
#include "./video/VideoMenu.h"

MainMenu::MainMenu() {
  Globals.setOpenedFromDiagnosis(false);  // the way back is through here now
  setMenuFooter(*this, false);            // nothing is above the main menu
  setTitleF(ScreenName::mainMenu());
  const __FlashStringHelper* menuItems[] = {ScreenName::boardRev(),     F("TESTMod"),
                                            ScreenName::target(),       ScreenName::busCheck(),
                                            ScreenName::hwDetection(),  ScreenName::diagnosis(),
                                            ScreenName::dram(),         ScreenName::rom(),
                                            ScreenName::cassette(),     ScreenName::video(),
                                            ScreenName::keyboard(),     ScreenName::advanced(),
                                            ScreenName::expInterface(), ScreenName::about(),
                                            ScreenName::shieldTest(),   ScreenName::help()};
  static_assert(countOf(menuItems) == ITEM_COUNT, "menu items and Item enum differ");
  setMenuItemsF(menuItems, countOf(menuItems));
  _setSelectedMenuItemIndex(Globals.getMenuItem(MenuId::MAIN));  // where it was left
}

Screen* MainMenu::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  _stepBack = (action & LEFT_ANY) != 0;
  return MenuScreen::actionTaken(action, offsetX, offsetY);
}

Screen* MainMenu::_getSelectedMenuItemScreen(int index) {
  if (index >= 0) {
    Globals.setMenuItem(MenuId::MAIN, (uint8_t)index);  // to come back to this row
  }
  switch (index) {
    case ITEM_BOARD_REVISION:
      return makeScreen<BoardRevisionMenu>();

    // What the operator says of the TESTMod fix, once a press: RIGHT and
    // SELECT go Unknown, No, Yes and round again, LEFT back as far as Unknown
    // (stepTestMod, SettingsStore.h). No first, and LEFT does not come round:
    // a press too many does not say the fix is there.
    case ITEM_TEST_MOD:
      Globals.setTestMod(stepTestMod(Globals.getTestMod(), _stepBack));
      oneActionPerPress();
      refreshMenu();
      return nullptr;

    case ITEM_TARGET:  // what is on the cable, asked again
      return makeScreen<TargetConsole>(true);

    case ITEM_BUS_CHECK:  // the boot check, run again on request
      return makeScreen<BusCheckConsole>(true);

    case ITEM_HARDWARE_DETECTION:
      if (!_heldLineGate.allows(*this, index, false)) {
        return nullptr;  // a line found held: asked first
      }
      return makeScreen<HardwareDetectionConsole>(true);

    case ITEM_DIAGNOSIS:  // the parts ledger
      return makeScreen<DiagnosisConsole>();

    case ITEM_DRAM:  // DRAM
      return makeScreen<DRAMMenu>();

    case ITEM_ROM:  // ROM
      return makeScreen<ROMMenu>();

    case ITEM_CASSETTE:  // Cassette
      return makeScreen<CassetteMenu>();

    case ITEM_VIDEO:  // Video
      return makeScreen<VideoMenu>();

    case ITEM_KEYBOARD:  // Keyboard
      if (!_heldLineGate.allows(*this, index, false)) {
        return nullptr;
      }
      return makeScreen<KeyboardTester>();

    case ITEM_ADVANCED:  // Advanced
      return makeScreen<AdvancedMenu>();

    case ITEM_EXPANSION:  // the Expansion Interface's own checks
      return makeScreen<ExpansionMenu>();

    case ITEM_ABOUT:  // About
      return makeScreen<AboutConsole>();

    case ITEM_SHIELD_TEST:  // the harness's own buttons and LED
      return makeScreen<ShieldTestConsole>();

    case ITEM_HELP:  // a page of About: the guide's QR code and the LED's colours
      return makeScreen<AboutConsole>(AboutConsole::Mode::HELP);

    default:
      // No action for invalid index
      return nullptr;
  }
}

const __FlashStringHelper* MainMenu::_getMenuItemConfigValueF(uint8_t index) {
  const __FlashStringHelper* asking = _heldLineGate.value(index);
  if (asking != nullptr) {
    return asking;
  }
  switch (index) {
    case ITEM_BOARD_REVISION:
      return Globals.getBoardRevisionString();
    case ITEM_TEST_MOD:
      return Globals.getTestModString();
    case ITEM_TARGET:
      // The target's name, short where label and value would not fit a
      // 240-pixel panel; the log and the Target screen keep the long names.
      return Globals.getTargetString(Globals.getTarget(), true);
    // What the test behind a row said when it last ran.
    case ITEM_BUS_CHECK:
      return Globals.getLastOutcomeMark(TestArea::BUS_CHECK);
    case ITEM_HARDWARE_DETECTION:
      return Globals.getLastOutcomeMark(TestArea::DETECTION);
    case ITEM_DRAM:
      return Globals.getLastOutcomeMark(TestArea::DRAM);
    case ITEM_ROM:
      return Globals.getLastOutcomeMark(TestArea::ROM);
    case ITEM_CASSETTE:
      return Globals.getLastOutcomeMark(TestArea::CASSETTE);
    case ITEM_VIDEO:
      return Globals.getLastOutcomeMark(TestArea::VRAM);
    case ITEM_KEYBOARD:  // what its Done page recorded
      return Globals.getLastOutcomeMark(TestArea::KEYBOARD);
    case ITEM_EXPANSION:  // the judged tests behind it: a FAIL of any is the row's
      return Globals.getExpansionRowMark();
    default:
      return nullptr;
  }
}

void MainMenu::loop() {
  MenuScreen::loop();
  showMenuPage(*this, ScreenName::mainMenu(), ITEM_COUNT, _titlePage);

  // An unanswered question lapses, and the row shows its value again.
  if (_heldLineGate.lapsed(millis())) {
    refreshMenu();
  }
}

ListPosition MainMenu::_getListPosition() const {
  return pagedListPosition(*this, MenuScreen::_getListPosition());
}
