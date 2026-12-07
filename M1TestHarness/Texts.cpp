#include "./Texts.h"

#include <ConsoleScreen.h>
#include <ContentScreen.h>
#include <M1Shield.h>
#include <MenuScreen.h>

#include "./ConsoleFit.h"
#include "./ConsoleStyle.h"
#include "./Ledger.h"
#include "./MenuPages.h"
#include "./TextWrap.h"

namespace Text {

const __FlashStringHelper* productName() {
  return F("TRS-80 Model I Test Harness");
}

const __FlashStringHelper* repositoryHost() {
  return F("github.com/RetroStack/");
}

const __FlashStringHelper* repositoryName() {
  return F("TRS-80-Model-I-Test-Harness");
}

const __FlashStringHelper* pressForMainMenu() {
  return F("Press any button for the main menu.");
}

const __FlashStringHelper* pressMenuForBack() {
  return F("Press MENU to go back.");
}

const __FlashStringHelper* isModelIOn() {
  return F("Is the Model I on, and the connector seated?");
}

const __FlashStringHelper* dramSizeNotSet() {
  return F("DRAM size is not set. Set DRAM > DRAM Size, or run HW Detection.");
}

const __FlashStringHelper* diagnosisNamesParts() {
  return F("Diagnosis in the main menu names the parts.");
}

const __FlashStringHelper* notKeptForDiagnosis() {
  return F("Not kept for Diagnosis: Target is not one with this board.");
}

namespace {

// By TestOutcome. A table, not a switch: the compiler would turn a switch
// that only returns addresses into a table of its own, in RAM.
const char OUTCOME_WORDS[3][13] PROGMEM = {"PASS", "FAIL", "INCONCLUSIVE"};
// By TestOutcome: a row's value.
const char OUTCOME_MARKS[3][5] PROGMEM = {"PASS", "FAIL", "INC."};

}  // namespace

const __FlashStringHelper* outcomeWord(TestOutcome outcome) {
  return (const __FlashStringHelper*)OUTCOME_WORDS[(uint8_t)outcome];
}

const __FlashStringHelper* outcomeMark(TestOutcome outcome) {
  return (const __FlashStringHelper*)OUTCOME_MARKS[(uint8_t)outcome];
}

}  // namespace Text

const __FlashStringHelper* powerCycleShort() {
  return F("Power-cycle Model I");
}

const __FlashStringHelper* powerCycleNotice() {
  return F("Power-cycle Model I after tests");
}

uint8_t consoleColumns() {
  return ConsoleFit::columns(M1Shield.getScreenWidth());
}

namespace {

// At most `limit` lines.
template <typename Read>
void printWrappedOf(ConsoleScreen& console, const char* at, uint8_t indent, Read read,
                    uint8_t limit = 0xFF) {
  uint8_t columns = consoleColumns();
  if (indent >= columns) {
    indent = 0;  // no room to indent on this display
  }
  columns = (uint8_t)(columns - indent);

  for (; read(at) != 0 && limit != 0; limit--) {
    const TextWrap::Line line = TextWrap::firstLineOf(at, columns, read);

    // A line goes to the console in one piece: it draws a piece faster than
    // the characters one by one.
    char piece[ConsoleFit::MAX_COLUMNS + 1];
    memset(piece, ' ', indent);
    for (uint8_t i = 0; i < line.length; i++) {
      piece[indent + i] = read(at + i);
    }
    console.write((const uint8_t*)piece, (size_t)(indent + line.length));
    console.println();

    at += line.next;
  }
}

}  // namespace

__attribute__((noinline)) void printWrapped(ConsoleScreen& console, const __FlashStringHelper* text,
                                            uint8_t indent) {
  printWrappedOf(console, (const char*)text, indent, TextWrap::flashChar);
}

__attribute__((noinline)) void printWrapped(ConsoleScreen& console,
                                            const __FlashStringHelper* text) {
  printWrapped(console, text, 0);
}

void printWrappedIn(ConsoleScreen& console, uint16_t ink, const __FlashStringHelper* text) {
  setInk(console, ink);
  printWrapped(console, text, 0);
}

void printWrappedIn(ConsoleScreen& console, uint16_t ink, const __FlashStringHelper* text,
                    uint8_t indent) {
  setInk(console, ink);
  printWrapped(console, text, indent);
}

void printLineIn(ConsoleScreen& console, uint16_t ink, const __FlashStringHelper* text) {
  setInk(console, ink);
  console.println(text);
}

void printWrappedRam(ConsoleScreen& console, const char* text, uint8_t indent) {
  printWrappedOf(console, text, indent, TextWrap::ramChar);
}

uint8_t printWrappedLines(ConsoleScreen& console, const __FlashStringHelper* text, uint8_t first,
                          uint8_t count) {
  const char* at = (const char*)text;
  const uint8_t columns = consoleColumns();
  printWrappedOf(console, at + TextWrap::offsetOfLineOf(at, columns, first, TextWrap::flashChar), 0,
                 TextWrap::flashChar, count);
  return TextWrap::lineCountOf(at, columns, TextWrap::flashChar);
}

namespace {

void printResultLine(ConsoleScreen& console, const __FlashStringHelper* what,
                     const __FlashStringHelper* outcome, uint16_t ink) {
  const bool framed =
      ConsoleFit::verdictFramed(consoleColumns(), (uint8_t)strlen_P((const char*)what),
                                (uint8_t)strlen_P((const char*)outcome));
  setInk(console, ink);
  if (framed) {
    console.print(F("=== "));
  }
  console.print(what);
  console.print(F(": "));
  console.print(outcome);
  console.println(framed ? F(" ===") : F(""));
  setInk(console, Ink::TEXT);
}

}  // namespace

void printVerdict(ConsoleScreen& console, const __FlashStringHelper* what, TestOutcome outcome) {
  printResultLine(console, what, Text::outcomeWord(outcome), inkOf(outcome));
}

void printNoVerdict(ConsoleScreen& console, const __FlashStringHelper* what,
                    const __FlashStringHelper* reason) {
  printResultLine(console, what, reason, Ink::WARN);
}

namespace ScreenName {

const __FlashStringHelper* boardRev() {
  return F("Board Rev");
}

const __FlashStringHelper* target() {
  return F("Target");
}

const __FlashStringHelper* busCheck() {
  return Ledger::areaName(TestArea::BUS_CHECK);
}

const __FlashStringHelper* hwDetection() {
  return Ledger::areaName(TestArea::DETECTION);
}

const __FlashStringHelper* diagnosis() {
  return F("Diagnosis");
}

const __FlashStringHelper* dram() {
  return F("DRAM");
}

const __FlashStringHelper* dramTests() {
  return Ledger::areaName(TestArea::DRAM);
}

const __FlashStringHelper* dramSingle() {
  return F("DRAM Single");
}

const __FlashStringHelper* rom() {
  return F("ROM");
}

const __FlashStringHelper* romDetection() {
  return Ledger::areaName(TestArea::ROM);
}

const __FlashStringHelper* romDump() {
  return F("ROM Dump");
}

const __FlashStringHelper* cassette() {
  return F("Cassette");
}

const __FlashStringHelper* cassTests() {
  return F("Cass. Tests");
}

const __FlashStringHelper* songPlayer() {
  return F("Song Player");
}

const __FlashStringHelper* video() {
  return F("Video");
}

const __FlashStringHelper* screenMirror() {
  return F("Screen Mirror");
}

const __FlashStringHelper* vramTests() {
  return Ledger::areaName(TestArea::VRAM);
}

const __FlashStringHelper* vramSingle() {
  return F("VRAM Single");
}

const __FlashStringHelper* testScreens() {
  return F("Test Screens");
}

const __FlashStringHelper* keyboard() {
  return F("Keyboard");
}

const __FlashStringHelper* advanced() {
  return F("Advanced");
}

const __FlashStringHelper* signalGen() {
  return F("Signal Gen");
}

const __FlashStringHelper* expInterface() {
  return F("Exp Interface");
}

const __FlashStringHelper* eiCheck() {
  return Ledger::areaName(TestArea::EI_CHECK);
}

const __FlashStringHelper* eiWrites() {
  return Ledger::areaName(TestArea::EI_WRITES);
}

const __FlashStringHelper* eiRam() {
  return Ledger::areaName(TestArea::EI_RAM);
}

const __FlashStringHelper* eiSingle() {
  return F("EI Single");
}

const __FlashStringHelper* about() {
  return F("About");
}

const __FlashStringHelper* shieldTest() {
  return F("Shield Test");
}

const __FlashStringHelper* help() {
  return F("Help");
}

}  // namespace ScreenName

namespace Hint {

const __FlashStringHelper* back() {
  return F("M:Back");
}

const __FlashStringHelper* holdToStop() {
  return F("Hold M:Stop");
}

}  // namespace Hint

namespace {

// What a menu's page depends on the library keeps protected (MenuScreen.h). A
// class of the sketch's own reaches it through member pointers, the way C++
// allows from outside: it is never made, so no table of virtual functions
// comes of it to take static RAM.
struct MenuAccess : MenuScreen {
  static uint8_t selected(const MenuScreen& menu) {
    return (uint8_t)(menu.*&MenuAccess::_getSelectedMenuItemIndex)();
  }
  static uint16_t contentHeight(const MenuScreen& menu) {
    return (menu.*&MenuAccess::_getContentHeight)();
  }
  static void drawHeader(MenuScreen& menu) {
    (menu.*&MenuAccess::_drawHeader)();
  }
};

}  // namespace

void showMenuPage(MenuScreen& menu, const __FlashStringHelper* name, uint8_t rows, uint8_t& shown) {
  if (!menu.isSmallDisplay()) {
    return;
  }
  const uint8_t perPage = MenuPages::rowsPerPage(MenuAccess::contentHeight(menu));
  const uint8_t pages = MenuPages::pageCount(rows, perPage);
  const uint8_t page = (uint8_t)(MenuAccess::selected(menu) / perPage);
  if (pages < 2 || page == shown) {
    return;
  }
  shown = page;
  char title[MenuPages::TITLE_SIZE];
  MenuPages::titleOf(title, (const char*)name, page, pages);
  menu.setTitle(title);
  MenuAccess::drawHeader(menu);
  M1Shield.display();
}

void notifyIfShown(ContentScreen& screen, const __FlashStringHelper* text,
                   unsigned long durationMs) {
  if (!screen.isSmallDisplay()) {
    screen.notifyF(text, durationMs);
  }
}

void setMenuFooter(ContentScreen& menu, bool withBack) {
  const __FlashStringHelper* hints[] = {Hint::back(), F("LT/RT:Select")};
  if (withBack) {
    menu.setButtonItemsF(hints, 2);
  } else {
    menu.setButtonItemsF(hints + 1, 1);
  }
}
