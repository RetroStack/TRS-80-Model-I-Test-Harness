#include "./Texts.h"

#include <ConsoleScreen.h>
#include <ContentScreen.h>
#include <M1Shield.h>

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

void printWrapped(ConsoleScreen& console, const __FlashStringHelper* text, uint8_t indent) {
  // The console is the display's width less a pixel at each side, and its
  // text is 6 pixels to the character.
  const uint8_t maxColumns = 80;  // the widest panel shows 79
  const uint16_t displayColumns = (uint16_t)((M1Shield.getScreenWidth() - 2) / 6);
  uint8_t columns = displayColumns > maxColumns ? maxColumns : (uint8_t)displayColumns;
  if (indent >= columns) {
    indent = 0;  // no room to indent on this display
  }
  columns = (uint8_t)(columns - indent);

  const char* at = (const char*)text;
  while (pgm_read_byte(at) != 0) {
    const TextWrap::Line line = TextWrap::firstLine(at, columns);

    // A line goes to the console in one piece: it draws a piece faster than
    // the characters one by one.
    char piece[maxColumns + 1];
    memset(piece, ' ', indent);
    memcpy_P(piece + indent, at, line.length);
    console.write((const uint8_t*)piece, (size_t)(indent + line.length));
    console.println();

    at += line.next;
  }
}

namespace {

void printResultLine(ConsoleScreen& console, const __FlashStringHelper* what,
                     const __FlashStringHelper* outcome, uint16_t ink) {
  setInk(console, ink);
  console.print(F("=== "));
  console.print(what);
  console.print(F(": "));
  console.print(outcome);
  console.println(F(" ==="));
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
