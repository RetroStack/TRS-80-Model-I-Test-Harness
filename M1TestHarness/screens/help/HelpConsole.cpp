#include "./HelpConsole.h"

#include <Arduino.h>

#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../MainMenu.h"

namespace {

// A page: what it is about, and its text. A '\n' in the text begins a new
// paragraph; the lines are broken for the display there is.
struct HelpPage {
  char title[10];
  const char* text;
};

const char HELP_BUTTONS[] PROGMEM =
    "MENU goes back; where it does something else the screen says so. A full page waits: any "
    "button but SELECT shows the rest.\n"
    "In a menu UP and DOWN move; LEFT or RIGHT opens the row, or changes its setting.\n"
    "On the other screens the line at the bottom says what the buttons do there. A small "
    "display has no such line: the screen says it in its text.";

const char HELP_START[] PROGMEM =
    "After the welcome screen, Target says what is on the cable: UP and DOWN change it, "
    "any other button takes it. Opened from the main menu, MENU leaves the setting as it "
    "was.\n"
    "Then the bus check takes the Model I's bus, looks for stuck lines and asks you to press "
    "RESET on the Model I.\n"
    "Then hardware detection finds the DRAM size and the lower-case modification.\n"
    "Each step moves on by itself or on a button. MENU on the welcome screen goes straight "
    "to the main menu.";

const char HELP_TESTS[] PROGMEM =
    "Tests take the Model I's bus and overwrite its memory. Power-cycle the Model I after "
    "testing.\n"
    "The RAM tests say what they will overwrite and wait for RIGHT. Holding MENU stops a "
    "run.\n"
    "A result is PASS, FAIL or INCONCLUSIVE: the check could not decide. Run an inconclusive "
    "test again.";

const char HELP_LED[] PROGMEM =
    "Blue: a test is working, or the harness holds the bus.\n"
    "Yellow: you are asked to do something, or a result is inconclusive.\n"
    "Green: PASS.\n"
    "Red: FAIL.\n"
    "Off: nothing to report.";

const char HELP_DIAGNOSIS[] PROGMEM =
    "Diagnosis in the main menu is the parts ledger: what the tests so far say about each "
    "part.\n"
    "Tested good: every fault of it a test would see is ruled out. Suspect: a fault of it "
    "explains a failure. Undecided: it failed along with a suspect. Out of reach: nothing "
    "the harness does passes through it.\n"
    "It names the test to run next; RIGHT opens it. LEFT clears the ledger, for another "
    "machine: it asks first, RIGHT clears and MENU keeps.\n"
    "When no test is left to tell the suspects apart it offers a swap with a part that is "
    "tested good: SELECT. After the swap it says whether the fault went with the chip.\n"
    "Set Board Rev and Target first: the parts are those of a Rev G, of an Expansion "
    "Interface, or of the two together.";

const char HELP_EXPANSION[] PROGMEM =
    "Exp Interface in the main menu is for an Expansion Interface, with a Model I or alone.\n"
    "Alone: the cable goes onto the interface's own bus connector, never the one on its "
    "other side, and Target is set to EI alone. The interface needs its own power.\n"
    "EI Check asks its clock at 37E0, the INT* line and its RAM. It writes nothing to "
    "37E0-37FF. EI RAM is the RAM test from 8000, on the banks where memory answers.\n"
    "What they find goes to Diagnosis, whose parts of the interface begin with ei.";

const char HELP_REPORTS[] PROGMEM =
    "The serial port, at 115200 baud, has a line for every test and its RESULT. Connect "
    "first: opening the port restarts the harness.\n"
    "About, RIGHT: a report on this unit and what its tests said.\n"
    "RIGHT in a memory viewer: that memory as text.\n"
    "SELECT in the oscilloscope: the bus as one line.";

const char HELP_TROUBLE[] PROGMEM =
    "Nothing passes: is the Model I on and the connector seated? Then run Bus Check from "
    "the main menu.\n"
    "A button or the LED in doubt: Shield Test in the main menu.\n"
    "After any test the Model I's program is gone: switch it off and on.";

const HelpPage HELP_PAGES[] PROGMEM = {
    {"Buttons", HELP_BUTTONS},     {"Start-up", HELP_START},      {"Tests", HELP_TESTS},
    {"Diagnosis", HELP_DIAGNOSIS}, {"Interface", HELP_EXPANSION}, {"LED", HELP_LED},
    {"Reports", HELP_REPORTS},     {"Trouble", HELP_TROUBLE},
};
constexpr uint8_t HELP_PAGE_COUNT = sizeof(HELP_PAGES) / sizeof(HELP_PAGES[0]);

}  // namespace

HelpConsole::HelpConsole() : ConsoleScreen() {
  setTitleF(ScreenName::help());
  _page = 0;
  _part = 0;
  _lines = 0;

  const __FlashStringHelper* buttons[] = {Hint::back(), F("UP:Prev"), F("DN:Next")};
  setButtonItemsF(buttons, countOf(buttons));
}

void HelpConsole::_executeOnce() {
  // A page that is longer than the display waits for a button where it is
  // full, and is not cleared by itself.
  setPagingMode(PAGING_WAIT_BUTTON);
  _showPage();
}

void HelpConsole::_showPage() {
  // Not cls(): after a page filled exactly it would wait for a button first.
  Paging::newPage(*this);
  const __FlashStringHelper* text =
      (const __FlashStringHelper*)pgm_read_ptr(&HELP_PAGES[_page].text);

  if (isSmallDisplay()) {
    // The page in the title, set when it is drawn: a title is copied to the
    // heap. Then the page's name, a screenful of it, and the buttons, which
    // have no footer here - on the last row, without a line break after it
    // that would make the console page.
    char title[9];  // from flash: an initialised array would be kept in RAM
    strcpy_P(title, PSTR("Help 1/8"));
    title[5] = (char)('1' + _page);
    title[7] = (char)('0' + HELP_PAGE_COUNT);
    setTitle(title);
    _drawHeader();
    setInk(*this, Ink::STEP);
    println((const __FlashStringHelper*)HELP_PAGES[_page].title);
    setInk(*this, Ink::TEXT);
    const uint8_t lines = _linesPerPart();
    _lines = printWrappedLines(*this, text, (uint8_t)(_part * lines), lines);
    setInk(*this, Ink::PROMPT);
    print(F("UP/DN:page M:back"));
    M1Shield.display();
    return;
  }

  // "2/8 Start-up"
  setInk(*this, Ink::STEP);
  print(_page + 1);
  print('/');
  print(HELP_PAGE_COUNT);
  print(' ');
  println((const __FlashStringHelper*)HELP_PAGES[_page].title);

  setInk(*this, Ink::TEXT);
  printWrapped(*this, text);
}

// The rows of text size 1 less the page's name and the buttons' line.
uint8_t HelpConsole::_linesPerPart() {
  const uint8_t rows = (uint8_t)(_getContentHeight() / 8);
  return rows > 3 ? (uint8_t)(rows - 2) : 1;
}

Screen* HelpConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<MainMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side steps once per interval
  }

  // On the small panels a screenful first, then the page: the page before
  // from its top.
  const bool small = isSmallDisplay();
  if (action & UP_ANY) {
    if (small && _part > 0) {
      _part--;
    } else if (_page > 0) {
      _page--;
      _part = 0;
    } else {
      return nullptr;
    }
    _showPage();
  } else if (action & DOWN_ANY) {
    if (small && (uint16_t)(_part + 1) * _linesPerPart() < _lines) {
      _part++;
    } else if (_page + 1 < HELP_PAGE_COUNT) {
      _page++;
      _part = 0;
    } else {
      return nullptr;
    }
    _showPage();
  }
  return nullptr;
}
