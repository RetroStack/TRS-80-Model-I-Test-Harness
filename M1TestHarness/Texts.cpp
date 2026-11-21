#include "./Texts.h"

#include <ConsoleScreen.h>
#include <ContentScreen.h>

#include "./ConsoleStyle.h"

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

namespace {

// By TestOutcome. A table, not a switch: the compiler would turn a switch
// that only returns addresses into a table of its own, in RAM.
const char OUTCOME_WORDS[3][13] PROGMEM = {"PASS", "FAIL", "INCONCLUSIVE"};

}  // namespace

const __FlashStringHelper* outcomeWord(TestOutcome outcome) {
  return (const __FlashStringHelper*)OUTCOME_WORDS[(uint8_t)outcome];
}

}  // namespace Text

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
