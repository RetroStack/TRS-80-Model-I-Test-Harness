#include "./Texts.h"

#include <ConsoleScreen.h>
#include <ContentScreen.h>
#include <M1Shield.h>
#include <MenuScreen.h>

#include "./ConsoleFit.h"
#include "./ConsoleStyle.h"
#include "./FlashList.h"
#include "./Ledger.h"
#include "./MenuPages.h"
#include "./TextWrap.h"
#include "./globals.h"

namespace Text {

const __FlashStringHelper* productName() {
  return F("TRS-80 Model I Test Harness");
}

PackedText repositoryHost() {
  return TX("github.com/RetroStack/");
}

PackedText repositoryName() {
  return TX("TRS-80-Model-I-Test-Harness");
}

PackedText pressForMainMenu() {
  return TX("Press any button for the main menu.");
}

PackedText pressForDiagnosis() {
  return TX("Press any button for Diagnosis.");
}

PackedText pressForWayBack() {
  return Globals.isOpenedFromDiagnosis() ? pressForDiagnosis() : pressForMainMenu();
}

PackedText pressMenuForBack() {
  return TX("Press MENU to go back.");
}

PackedText isModelIOn() {
  return TX("Is the Model I on, and the connector seated?");
}

PackedText isInterfaceOn() {
  return TX(
      "Is the Expansion Interface on the cable, and does it have power? It has a supply of its "
      "own.");
}

PackedText dramSizeNotSet() {
  return TX("DRAM size is not set. Set DRAM > DRAM Size, or run HW Detection.");
}

PackedText diagnosisNamesParts() {
  return TX("Diagnosis in the main menu names the parts.");
}

PackedText notKeptForDiagnosis() {
  return TX(
      "Not kept for Diagnosis: Target does not have this board. If it is on the cable, set "
      "Main menu > Target.");
}

namespace {

// By a last result as Globals keeps it (keptOf(), test_types.h): none, the
// three verdicts by TestOutcome, then the two runs without one. A list, not
// a switch: the compiler would turn a switch that only returns addresses
// into a table of its own, in RAM.
constexpr char KEPT_WORDS[] PROGMEM =
    "none\0"
    "PASS\0"
    "FAIL\0"
    "INCONCLUSIVE\0"
    "skipped\0"
    "aborted\0";
static_assert(FlashList::entries(KEPT_WORDS) == KEPT_KINDS && KEPT_NONE == 0 &&
                  (uint8_t)TestOutcome::PASS == 0 && (uint8_t)TestOutcome::INCONCLUSIVE == 2,
              "KEPT_WORDS is in the order of the kept results");
// By TestOutcome: a row's value.
const char OUTCOME_MARKS[3][5] PROGMEM = {"PASS", "FAIL", "INC."};

}  // namespace

const __FlashStringHelper* outcomeWord(TestOutcome outcome) {
  return keptWord(keptOf(outcome));
}

const __FlashStringHelper* keptWord(uint8_t kept) {
  return (const __FlashStringHelper*)FlashList::nth(KEPT_WORDS, kept < KEPT_KINDS ? kept : 0);
}

const __FlashStringHelper* outcomeMark(TestOutcome outcome) {
  return (const __FlashStringHelper*)OUTCOME_MARKS[(uint8_t)outcome];
}

const __FlashStringHelper* again() {
  return F("Again?");
}

const __FlashStringHelper* keyboardScanOnBus() {
  return F("keyboard scan on the bus");
}

const __FlashStringHelper* yesNo(bool yes) {
  return yes ? F("Yes") : F("No");
}

const __FlashStringHelper* onOff(bool on) {
  return on ? F("On") : F("Off");
}

const __FlashStringHelper* aborted() {
  return F("ABORTED");
}

const __FlashStringHelper* powerCycleShort() {
  return F("Power-cycle Model I");
}

const __FlashStringHelper* powerCycleNotice() {
  return F("Power-cycle Model I after tests");
}

}  // namespace Text

uint8_t consoleColumns() {
  return ConsoleFit::columns(M1Shield.getScreenWidth());
}

namespace {

// The columns a line has after `indent`, which is made 0 on a display that
// has no room for it.
uint8_t columnsAfter(uint8_t& indent) {
  const uint8_t columns = consoleColumns();
  if (indent >= columns) {
    indent = 0;  // no room to indent on this display
  }
  return (uint8_t)(columns - indent);
}

// A text of `kind`, or a sentence where `sentence` is not null, broken for
// the columns there are after `indent`, each line after `indent` spaces. One
// reader for them all (Sentence.h), so that the line breaker is in the
// firmware once. Each line is read into its place in `piece`, after the
// indent, and goes to the console from there in one piece: it draws a piece
// faster than the characters one by one.
__attribute__((noinline)) void printLines(ConsoleScreen& console, const void* text,
                                          Sentence::Kind kind, const Sentence* sentence,
                                          uint8_t indent) {
  SentenceReader source =
      sentence != nullptr ? SentenceReader(*sentence) : SentenceReader(text, kind);
  const uint8_t columns = columnsAfter(indent);
  char piece[ConsoleFit::MAX_COLUMNS + 1];
  memset(piece, ' ', indent);
  TextWrap::Window<SentenceReader> lines(source, piece + indent, (uint8_t)(sizeof(piece) - indent));
  while (lines(0) != 0) {
    const TextWrap::Line line = TextWrap::firstLineAt(lines, columns);
    console.write((const uint8_t*)piece, (size_t)(indent + line.length));
    console.println();
    lines.advance(line.next);
  }
}

// A packed text, and a line end after it if asked: in parts of up to 32
// characters, each one write(), as ConsoleScreen::print() writes a text in
// flash - with the line end in the last part where it fits.
__attribute__((noinline)) void printPacked(ConsoleScreen& console, PackedText text, bool lineEnd) {
  TextReader reader(text);
  uint8_t part[32];
  char c = reader.next();
  while (c != '\0' || lineEnd) {
    uint8_t length = 0;
    while (length < sizeof(part) && c != '\0') {
      part[length++] = (uint8_t)c;
      c = reader.next();
    }
    if (c == '\0' && lineEnd && length <= sizeof(part) - 2) {
      part[length++] = '\r';
      part[length++] = '\n';
      lineEnd = false;
    }
    if (console.write(part, length) < (size_t)length) {
      break;  // the console is not active: nothing is shown
    }
  }
}

}  // namespace

__attribute__((noinline)) void printWrapped(ConsoleScreen& console, const __FlashStringHelper* text,
                                            uint8_t indent) {
  printLines(console, text, Sentence::FLASH, nullptr, indent);
}

__attribute__((noinline)) void printWrapped(ConsoleScreen& console,
                                            const __FlashStringHelper* text) {
  printWrapped(console, text, 0);
}

void printWrappedIn(ConsoleScreen& console, uint16_t ink, const __FlashStringHelper* text) {
  setInk(console, ink);
  printWrapped(console, text, 0);
}

void printLineIn(ConsoleScreen& console, uint16_t ink, const __FlashStringHelper* text) {
  setInk(console, ink);
  console.println(text);
}

void printText(ConsoleScreen& console, PackedText text) {
  printPacked(console, text, false);
}

void printLine(ConsoleScreen& console, PackedText text) {
  printPacked(console, text, true);
}

__attribute__((noinline)) void printWrapped(ConsoleScreen& console, PackedText text,
                                            uint8_t indent) {
  printLines(console, text, Sentence::PACKED, nullptr, indent);
}

__attribute__((noinline)) void printWrapped(ConsoleScreen& console, PackedText text) {
  printWrapped(console, text, 0);
}

void printWrappedIn(ConsoleScreen& console, uint16_t ink, PackedText text) {
  setInk(console, ink);
  printWrapped(console, text, 0);
}

void printWrappedIn(ConsoleScreen& console, uint16_t ink, PackedText text, uint8_t indent) {
  setInk(console, ink);
  printWrapped(console, text, indent);
}

void printLineIn(ConsoleScreen& console, uint16_t ink, PackedText text) {
  setInk(console, ink);
  printLine(console, text);
}

void printPrompt(ConsoleScreen& console, PackedText text) {
  printWrappedIn(console, Ink::PROMPT, text);
}

void printPromptOr(ConsoleScreen& console, PackedText first) {
  setInk(console, Ink::PROMPT);
  printWrapped(console,
               Sentence()
                   .add(first)
                   .add(TX(" Any other button: "))
                   .add(Globals.isOpenedFromDiagnosis() ? TX("Diagnosis.") : TX("the main menu.")));
}

void printLabel(ConsoleScreen& console, PackedText label, uint16_t valueInk) {
  setTextInk(console);
  printText(console, label);
  setInk(console, valueInk);
}

void printLabel(ConsoleScreen& console, const __FlashStringHelper* label, uint16_t valueInk) {
  setTextInk(console);
  console.print(label);
  setInk(console, valueInk);
}

void printWrappedRam(ConsoleScreen& console, const char* text, uint8_t indent) {
  printLines(console, text, Sentence::RAM, nullptr, indent);
}

void printWrapped(ConsoleScreen& console, const Sentence& sentence, uint8_t indent) {
  printLines(console, nullptr, Sentence::RAM, &sentence, indent);
}

uint8_t textLength(PackedText text) {
  TextReader reader(text);
  uint8_t length = 0;
  while (reader.next() != '\0') {
    length++;
  }
  return length;
}

namespace {

void printSpaces(ConsoleScreen& console, uint8_t count) {
  for (; count != 0; count--) {
    console.print(' ');
  }
}

}  // namespace

void breakForValue(ConsoleScreen& console, uint8_t used, uint8_t valueLength) {
  const uint8_t indent = ConsoleFit::valueBreak(consoleColumns(), used, valueLength);
  if (indent != ConsoleFit::SAME_LINE) {
    console.println();
    printSpaces(console, indent);
  }
}

void printLabelFor(ConsoleScreen& console, PackedText label, uint16_t valueInk,
                   uint8_t valueLength) {
  printLabel(console, label, valueInk);
  breakForValue(console, textLength(label), valueLength);
}

void printLabelled(ConsoleScreen& console, PackedText label, const __FlashStringHelper* value,
                   uint16_t valueInk) {
  printLabelFor(console, label, valueInk, (uint8_t)strlen_P((PGM_P)value));
  console.println(value);
}

void printLabelled(ConsoleScreen& console, PackedText label, PackedText value, uint16_t valueInk) {
  printLabelFor(console, label, valueInk, textLength(value));
  printLine(console, value);
}

uint8_t printStep(ConsoleScreen& console, PackedText label, PackedText shortLabel,
                  PackedText longest) {
  const uint8_t length = textLength(label);
  if (!ConsoleFit::stepLabelFits(consoleColumns(), length,
                                 longest != nullptr ? textLength(longest) : 0)) {
    label = shortLabel;
  }
  printText(console, label);
  return textLength(label);
}

void printStepResult(ConsoleScreen& console, uint8_t used, PackedText result) {
  // Its length, and where its detail in brackets begins: " (".
  uint8_t length = 0;
  uint8_t detail = 0xFF;
  char previous = '\0';
  TextReader measure(result);
  for (char c = measure.next(); c != '\0'; c = measure.next()) {
    if (c == '(' && previous == ' ' && detail == 0xFF) {
      detail = (uint8_t)(length - 1);
    }
    previous = c;
    length++;
  }
  const uint8_t columns = consoleColumns();
  const uint8_t at =
      ConsoleFit::stepResultBreak(columns, used, detail == 0xFF ? length : detail, length);
  if (at == length) {
    printLine(console, result);
    return;
  }
  // The space at `at` becomes the line's end and the indent of the rest.
  TextReader reader(result);
  for (uint8_t i = 0; i < length; i++) {
    const char c = reader.next();
    if (i == at) {
      console.println();
      printSpaces(console, ConsoleFit::valueIndent(columns, (uint16_t)(length - at - 1)));
    } else {
      console.print(c);
    }
  }
  console.println();
}

namespace {

void printResultLine(ConsoleScreen& console, const __FlashStringHelper* outcome, uint16_t ink) {
  const __FlashStringHelper* what = F("RESULT");
  const bool framed =
      ConsoleFit::verdictFramed(consoleColumns(), (uint8_t)strlen_P((const char*)what),
                                (uint8_t)strlen_P((const char*)outcome));
  setInk(console, ink);
  if (framed) {
    printText(console, TX("=== "));
  }
  console.print(what);
  console.print(F(": "));
  console.print(outcome);
  console.println(framed ? F(" ===") : F(""));
  setInk(console, Ink::TEXT);
}

}  // namespace

void printVerdict(ConsoleScreen& console, TestOutcome outcome) {
  printResultLine(console, Text::outcomeWord(outcome), inkOf(outcome));
}

void printNoVerdict(ConsoleScreen& console, const __FlashStringHelper* reason) {
  printResultLine(console, reason, Ink::WARN);
}

namespace ScreenName {

const __FlashStringHelper* mainMenu() {
  return F("Main Menu");
}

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

const __FlashStringHelper* dramViewer() {
  return F("DRAM Viewer");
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

const __FlashStringHelper* romViewer() {
  return F("ROM Viewer");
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

const __FlashStringHelper* vramViewer() {
  return F("VRAM Viewer");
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
  return Ledger::areaName(TestArea::KEYBOARD);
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

const __FlashStringHelper* eiViewer() {
  return F("EI Viewer");
}

const __FlashStringHelper* portScan() {
  return F("Port Scan");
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

const __FlashStringHelper* anyBack() {
  return F("Any:Back");
}

const __FlashStringHelper* again() {
  return F("RT:Again?");
}

}  // namespace Hint

namespace {

// What a menu's page depends on the library keeps protected (MenuScreen.h),
// and the header any screen draws (ContentScreen.h, for cueInTitle()). A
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
  static void drawHeader(ContentScreen& screen) {
    (screen.*&MenuAccess::_drawHeader)();
  }
};

// A notice in a notification where Notices::notifies() says it goes out.
void notifyWhere(ContentScreen& screen, Notices::Under under, const __FlashStringHelper* text,
                 unsigned long durationMs) {
  if (Notices::notifies(under, screen.isSmallDisplay())) {
    screen.notifyF(text, durationMs);
  }
}

}  // namespace

void showMenuPage(MenuScreen& menu, const __FlashStringHelper* name, uint8_t rows, uint8_t& shown) {
  if (!MenuPages::titleSaysPage(menu.isSmallDisplay())) {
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

void cueInTitle(ContentScreen& screen, const __FlashStringHelper* title) {
  if (Notices::footerShown(screen.isSmallDisplay())) {
    return;
  }
  screen.setTitleF(title);
  MenuAccess::drawHeader(screen);
  M1Shield.display();
}

ListPosition pagedListPosition(const MenuScreen& menu, ListPosition position) {
  if (MenuPages::showsRowPosition(menu.isSmallDisplay())) {
    return position;
  }
  return {0, 0, 0};
}

void notifyOnEveryPanel(ContentScreen& screen, const __FlashStringHelper* text,
                        unsigned long durationMs) {
  notifyWhere(screen, Notices::Under::REDRAWN, text, durationMs);
}

void notifyIfShown(ContentScreen& screen, const __FlashStringHelper* text,
                   unsigned long durationMs) {
  notifyWhere(screen, Notices::Under::TEXT, text, durationMs);
}

void setMenuFooter(ContentScreen& menu, bool withBack) {
  const __FlashStringHelper* hints[] = {Hint::back(), F("LT/RT:Select")};
  if (withBack) {
    menu.setButtonItemsF(hints, 2);
  } else {
    menu.setButtonItemsF(hints + 1, 1);
  }
}
