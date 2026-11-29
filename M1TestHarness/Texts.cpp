#include "./Texts.h"

#include <ConsoleScreen.h>
#include <ContentScreen.h>
#include <M1Shield.h>

#include "./ConsoleFit.h"
#include "./ConsoleStyle.h"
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

}  // namespace

const __FlashStringHelper* outcomeWord(TestOutcome outcome) {
  return (const __FlashStringHelper*)OUTCOME_WORDS[(uint8_t)outcome];
}

}  // namespace Text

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

void printWrapped(ConsoleScreen& console, const __FlashStringHelper* text, uint8_t indent) {
  printWrappedOf(console, (const char*)text, indent, TextWrap::flashChar);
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

namespace Hint {

const __FlashStringHelper* back() {
  return F("M:Back");
}

}  // namespace Hint

void setMenuFooter(ContentScreen& menu, bool withBack) {
  const __FlashStringHelper* hints[] = {Hint::back(), F("LT/RT:Select")};
  if (withBack) {
    menu.setButtonItemsF(hints, 2);
  } else {
    menu.setButtonItemsF(hints + 1, 1);
  }
}
