// The serial port's commands (M1TestHarness/SerialCommands.h).
//
// Two characters answer: 'r' writes the system report, '?' lists the
// commands. The report is the deepest the stack goes, so 'r' is answered
// only from a menu with the bus let go, and otherwise with one line saying
// it is busy. Nothing a terminal sends by itself - a line's end, the noise of
// a port opening - may start anything, and no command may take the bus.
#include <stdint.h>
#include <unity.h>

#include "SerialCommands.h"

using SerialCommands::Answer;
using SerialCommands::answerTo;

void setUp() {}
void tearDown() {}

namespace {

// The four states the reader can find the harness in, as answerTo() takes
// them: the bus held or not, a menu shown or not.
const struct {
  bool busHeld;
  bool menuShown;
} STATES[] = {{false, true}, {false, false}, {true, true}, {true, false}};
const unsigned STATE_COUNT = sizeof(STATES) / sizeof(STATES[0]);

}  // namespace

// The one state in which the report is written: a menu, the bus let go.
void test_r_writes_the_report_from_a_menu_with_the_bus_released() {
  TEST_ASSERT_EQUAL_INT((int)Answer::REPORT, (int)answerTo('r', false, true));
}

// Signal Gen leaves TEST* LOW behind it in its menus: a menu alone is not
// enough.
void test_r_is_busy_in_a_menu_while_the_bus_is_held() {
  TEST_ASSERT_EQUAL_INT((int)Answer::BUSY, (int)answerTo('r', true, true));
}

// A test, a viewer, the keyboard tester: their work may be what the stack
// is deep with, and the keyboard tester holds the bus from start to end.
void test_r_is_busy_on_any_screen_but_a_menu() {
  TEST_ASSERT_EQUAL_INT((int)Answer::BUSY, (int)answerTo('r', false, false));
  TEST_ASSERT_EQUAL_INT((int)Answer::BUSY, (int)answerTo('r', true, false));
}

// The list asks for nothing and costs a line: in every state.
void test_question_mark_lists_the_commands_in_every_state() {
  for (unsigned i = 0; i < STATE_COUNT; i++) {
    TEST_ASSERT_EQUAL_INT((int)Answer::HELP,
                          (int)answerTo('?', STATES[i].busHeld, STATES[i].menuShown));
  }
}

// Every other byte, in every state: a line's end, NUL and FF as a port
// opening sends them, a capital R, letters and digits. None of them answers,
// so none of them can start anything.
void test_every_other_byte_is_passed_over_in_every_state() {
  unsigned answered = 0;
  for (unsigned byte = 0; byte <= 0xFF; byte++) {
    for (unsigned i = 0; i < STATE_COUNT; i++) {
      const Answer answer = answerTo((uint8_t)byte, STATES[i].busHeld, STATES[i].menuShown);
      if (byte == 'r' || byte == '?') {
        TEST_ASSERT_NOT_EQUAL_INT((int)Answer::NOTHING, (int)answer);
        answered++;
      } else {
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)Answer::NOTHING, (int)answer,
                                      "a byte that is no command");
      }
    }
  }
  TEST_ASSERT_EQUAL_UINT(2 * STATE_COUNT, answered);
  TEST_ASSERT_EQUAL_INT((int)Answer::NOTHING, (int)answerTo('R', false, true));
  TEST_ASSERT_EQUAL_INT((int)Answer::NOTHING, (int)answerTo('\r', false, true));
  TEST_ASSERT_EQUAL_INT((int)Answer::NOTHING, (int)answerTo('\n', false, true));
}

// Of 1,024 bytes and states, the report is written for one alone.
void test_the_report_has_one_way_in() {
  unsigned reports = 0;
  for (unsigned byte = 0; byte <= 0xFF; byte++) {
    for (unsigned i = 0; i < STATE_COUNT; i++) {
      reports += answerTo((uint8_t)byte, STATES[i].busHeld, STATES[i].menuShown) == Answer::REPORT;
    }
  }
  TEST_ASSERT_EQUAL_UINT(1, reports);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_r_writes_the_report_from_a_menu_with_the_bus_released);
  RUN_TEST(test_r_is_busy_in_a_menu_while_the_bus_is_held);
  RUN_TEST(test_r_is_busy_on_any_screen_but_a_menu);
  RUN_TEST(test_question_mark_lists_the_commands_in_every_state);
  RUN_TEST(test_every_other_byte_is_passed_over_in_every_state);
  RUN_TEST(test_the_report_has_one_way_in);
  return UNITY_END();
}
