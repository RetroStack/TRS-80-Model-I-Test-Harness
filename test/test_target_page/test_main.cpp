// Target's page (TargetPage.h, TargetConsole.cpp) on every panel the
// harness is built for: once it has asked, and after each UP or DOWN, what it
// looked like, what the operator says, the prompt and the warning are one
// page that does not wait - a page that runs over waits for a button, and
// the press meant for Target only turns it.
#include <stdint.h>
#include <unity.h>

#include "ConsoleFit.h"
#include "PackedTexts.cpp"  // the packed texts, as the firmware has them
#include "Paging.h"
#include "Panels.h"
#include "Sentence.h"
#include "TargetPage.h"
#include "TextWrap.h"

void setUp() {}
void tearDown() {}

namespace {

// The lines a packed text takes on `columns`, broken as printWrapped()
// breaks it (Texts.cpp), each within the line.
uint16_t linesOf(PackedText text, uint8_t columns) {
  SentenceReader source(text, Sentence::PACKED);
  char piece[ConsoleFit::MAX_COLUMNS + 1];
  TextWrap::Window<SentenceReader> lines(source, piece, (uint8_t)sizeof(piece));
  uint16_t count = 0;
  while (lines(0) != 0) {
    const TextWrap::Line line = TextWrap::firstLineAt(lines, columns);
    TEST_ASSERT_LESS_OR_EQUAL_UINT8(columns, line.length);
    lines.advance(line.next);
    count++;
  }
  return count;
}

// The lines a page that waits for a button holds on a panel.
uint16_t pageOf(const Panels::Panel& panel) {
  return Paging::pageLines(Panels::content(panel).height, Panels::chromeOf(panel).footerHeight,
                           false);
}

// The prompt and the warning where it is shown.
uint16_t buttonsLines(bool small, bool onRequest, bool ledger, bool otherTarget, uint8_t columns) {
  uint16_t lines = linesOf(TargetPage::prompt(small, onRequest), columns);
  if (TargetPage::warns(small, onRequest, ledger, otherTarget)) {
    lines = (uint16_t)(lines + linesOf(TargetPage::ledgerWarning(small), columns));
  }
  return lines;
}

}  // namespace

// After UP or DOWN, on a page of its own: "LOOKS LIKE:" and "YOU SAY:", a
// line each (20 and 21 characters at most in their short form, "LOOKS: Model
// I + EI?" and "YOU SAY: Model I + EI"), the prompt and the warning - one
// page on every panel, at the start and from the main menu, with and without
// a ledger to forget.
void test_the_page_after_up_or_down_is_one_page_on_every_panel() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const bool small = Panels::isSmall(panel);
    const uint8_t columns = ConsoleFit::columns(panel.width);
    for (uint8_t form = 0; form < 8; form++) {
      const bool onRequest = (form & 1) != 0;
      const bool ledger = (form & 2) != 0;
      const bool otherTarget = (form & 4) != 0;
      const uint16_t lines =
          (uint16_t)(2 + buttonsLines(small, onRequest, ledger, otherTarget, columns));
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(pageOf(panel), lines, panel.name);
    }
  }
  // On 128x64, from the main menu, another target with a ledger: all five.
  const Panels::Panel& oled = Panels::ALL[Panels::OLED];
  TEST_ASSERT_EQUAL_UINT16(pageOf(oled), 2 + buttonsLines(true, true, true, true, 21));
}

// On a small panel the questions' page is turned, and the next holds a line
// on what stopped the questions, if anything did ("Move the cable."), the
// proposal, the prompt, and the warning - or at the start "Next screen in 5
// s", once nothing waits for the operator: one page that waits, so that
// the timer is armed and a press takes the proposal.
void test_the_small_page_after_the_questions_is_one_page() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    if (!Panels::isSmall(panel)) {
      continue;
    }
    const uint8_t columns = ConsoleFit::columns(panel.width);
    for (uint8_t form = 0; form < 8; form++) {
      const bool onRequest = (form & 1) != 0;
      const bool ledger = (form & 2) != 0;
      const bool otherTarget = (form & 4) != 0;
      const uint16_t lines =
          (uint16_t)(1 + 1 + buttonsLines(true, onRequest, ledger, otherTarget, columns) +
                     (onRequest ? 0 : 1));
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(pageOf(panel), lines, panel.name);
    }
  }
}

// The short forms on 21 columns: the prompt in two lines, whole words, the
// warning in one.
void test_the_short_forms_on_21_columns() {
  TEST_ASSERT_EQUAL_UINT16(2, linesOf(TargetPage::prompt(true, true), 21));
  TEST_ASSERT_EQUAL_UINT16(2, linesOf(TargetPage::prompt(true, false), 21));
  TEST_ASSERT_EQUAL_UINT16(1, linesOf(TargetPage::ledgerWarning(true), 21));
  // The larger panels keep their sentences: three lines and two on the
  // 240-pixel panels' 39 columns.
  TEST_ASSERT_EQUAL_UINT16(3, linesOf(TargetPage::prompt(false, true), 39));
  TEST_ASSERT_EQUAL_UINT16(2, linesOf(TargetPage::ledgerWarning(false), 39));
}

// The warning comes from the main menu only, with something in the ledger.
// The short one says that taking the choice forgets the ledger: not where
// the choice is the target that is set, which taking keeps.
void test_the_warning_says_what_taking_the_choice_does() {
  TEST_ASSERT_TRUE(TargetPage::warns(true, true, true, true));
  TEST_ASSERT_FALSE(TargetPage::warns(true, true, true, false));
  TEST_ASSERT_TRUE(TargetPage::warns(false, true, true, false));
  TEST_ASSERT_TRUE(TargetPage::warns(false, true, true, true));
  for (uint8_t form = 0; form < 4; form++) {
    const bool small = (form & 1) != 0;
    const bool otherTarget = (form & 2) != 0;
    TEST_ASSERT_FALSE(TargetPage::warns(small, false, true, otherTarget));  // at the start
    TEST_ASSERT_FALSE(TargetPage::warns(small, true, false, otherTarget));  // nothing to forget
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_page_after_up_or_down_is_one_page_on_every_panel);
  RUN_TEST(test_the_small_page_after_the_questions_is_one_page);
  RUN_TEST(test_the_short_forms_on_21_columns);
  RUN_TEST(test_the_warning_says_what_taking_the_choice_does);
  return UNITY_END();
}
