// The keyboard tester's hands-off watch (M1TestHarness/KeyWatch.h).
//
// The tester logs every key that goes down, but cannot tell a press from a
// key that closed by itself: an intermittent contact was only seen by
// someone watching the screen. LEFT starts a watch of a minute in which
// nobody touches the keyboard; what closes then is listed, and is never
// counted as a key tested - the Done page and the ledger take the tally.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "KeyKit.h"
#include "KeyWatch.h"
#include "KeyboardLayout.h"

void setUp() {}
void tearDown() {}

namespace {

const uint32_t START = 5000;  // millis() as LEFT is pressed

// What the tester's end lines name for a row (KeyTest::formatLabels()).
const char* rowLabels(const KeyWatch::Watch& watch, uint8_t row) {
  static char labels[KeyTest::ROW_LABELS_SIZE];
  KeyTest::formatLabels(row, watch.closedIn(row), labels);
  return labels;
}

// Closes the first `count` keys of the matrix, in its order.
void closeKeys(KeyWatch::Watch& watch, uint8_t count) {
  for (uint8_t row = 0; row < KeyboardLayout::ROWS && count > 0; row++) {
    for (uint8_t column = 0; column < KeyboardLayout::COLUMNS && count > 0; column++) {
      if (KeyboardLayout::hasKeyAt(row, column)) {
        watch.closed(row, column);
        count--;
      }
    }
  }
}

}  // namespace

void test_a_key_that_closes_during_the_watch_is_noted_and_named() {
  KeyWatch::Watch watch;
  watch.start(START);
  TEST_ASSERT_TRUE(watch.on());
  TEST_ASSERT_TRUE(watch.closed(2, 1));  // Q
  TEST_ASSERT_EQUAL_UINT8(1, watch.count());
  TEST_ASSERT_EQUAL_HEX8(0x02, watch.closedIn(2));
  TEST_ASSERT_EQUAL_STRING("Q", rowLabels(watch, 2));
}

// Each key once, however often it closes, named row by row as the
// tester's other lists are.
void test_the_count_and_the_labels_name_each_key_once() {
  KeyWatch::Watch watch;
  watch.start(START);
  watch.closed(6, 0);  // ENT
  watch.closed(2, 1);  // Q
  watch.closed(6, 0);
  watch.closed(0, 1);  // A
  watch.closed(2, 1);
  watch.closed(6, 3);  // UP
  TEST_ASSERT_EQUAL_UINT8(4, watch.count());
  TEST_ASSERT_EQUAL_STRING("A", rowLabels(watch, 0));
  TEST_ASSERT_EQUAL_STRING("Q", rowLabels(watch, 2));
  TEST_ASSERT_EQUAL_STRING("ENT UP", rowLabels(watch, 6));
  TEST_ASSERT_EQUAL_HEX8(0, watch.closedIn(1));
}

// A position of the matrix without a key - a data line that twitched - is
// no key: the watch takes it, so the tally does not, and counts nothing.
void test_a_position_without_a_key_is_not_counted() {
  KeyWatch::Watch watch;
  watch.start(START);
  TEST_ASSERT_TRUE(watch.closed(3, 5));
  TEST_ASSERT_EQUAL_UINT8(0, watch.count());
  TEST_ASSERT_EQUAL_HEX8(0, watch.closedIn(3));
}

// Outside a watch a key that goes down is the tally's, and the watch counts
// nothing: before the first, and after one has ended.
void test_no_count_outside_a_watch() {
  KeyWatch::Watch watch;
  TEST_ASSERT_FALSE(watch.on());
  TEST_ASSERT_FALSE(watch.closed(2, 1));
  TEST_ASSERT_EQUAL_UINT8(0, watch.count());
  watch.start(START);
  watch.closed(0, 1);
  watch.stop();
  TEST_ASSERT_FALSE(watch.closed(2, 1));
  // What closed during the watch stays for its last line.
  TEST_ASSERT_EQUAL_UINT8(1, watch.count());
  TEST_ASSERT_EQUAL_STRING("A", rowLabels(watch, 0));
}

// A key that closed by itself was not tested: during a watch the tester's
// tally - what the Done page and the ledger take - does not change, and the
// key is not shown as pressed. After the watch the same key counts.
void test_the_tally_does_not_change_during_a_watch() {
  KeyTest::State keys = KeyKit::freshKeys();
  keys.press(0, 1);  // A, pressed before the watch
  keys.release(0, 1);
  KeyWatch::Watch watch;
  watch.start(START);
  TEST_ASSERT_FALSE(KeyWatch::keyDown(watch, keys, 2, 1));  // Q
  TEST_ASSERT_FALSE(KeyWatch::keyDown(watch, keys, 0, 2));  // B
  TEST_ASSERT_EQUAL_UINT8(1, keys.testedCount());
  TEST_ASSERT_TRUE(KeyTest::Look::UNTESTED == keys.look(2, 1));
  TEST_ASSERT_EQUAL_HEX8(0xFF, keys.notPressed(2));  // nothing of Q's row pressed
  keys.release(2, 1);                                // released during the watch: still not pressed
  TEST_ASSERT_EQUAL_UINT8(1, keys.testedCount());
  watch.stop();
  TEST_ASSERT_TRUE(KeyWatch::keyDown(watch, keys, 2, 1));
  TEST_ASSERT_EQUAL_UINT8(2, keys.testedCount());
  TEST_ASSERT_EQUAL_UINT8(2, watch.count());  // the watch's list as it ended
}

// The watch ends at 60 s, or sooner on LEFT (stop()). The progress bar and
// the seconds follow its time; a watch over millis()'s wrap is as long.
void test_the_watch_ends_at_sixty_seconds_or_on_left() {
  KeyWatch::Watch watch;
  TEST_ASSERT_FALSE(watch.over(START + KeyWatch::LENGTH_MS));  // none begun
  watch.start(START);
  TEST_ASSERT_FALSE(watch.over(START + 59999));
  TEST_ASSERT_TRUE(watch.over(START + 60000));
  TEST_ASSERT_EQUAL_UINT8(0, watch.percent(START));
  TEST_ASSERT_EQUAL_UINT8(0, watch.percent(START + 599));
  TEST_ASSERT_EQUAL_UINT8(1, watch.percent(START + 1000));
  TEST_ASSERT_EQUAL_UINT8(50, watch.percent(START + 30000));
  TEST_ASSERT_EQUAL_UINT8(98, watch.percent(START + 59999));
  TEST_ASSERT_EQUAL_UINT8(100, watch.percent(START + 60000));
  TEST_ASSERT_EQUAL_UINT8(100, watch.percent(START + 61000));
  watch.stop();  // LEFT
  TEST_ASSERT_FALSE(watch.on());
  TEST_ASSERT_FALSE(watch.over(START + 60000));

  const uint32_t nearWrap = 0xFFFFF000UL;
  watch.start(nearWrap);
  TEST_ASSERT_FALSE(watch.over(nearWrap + 59999));
  TEST_ASSERT_TRUE(watch.over(nearWrap + 60000));
  TEST_ASSERT_EQUAL_UINT8(30, watch.second(nearWrap + 30500));
}

// The WATCH line says when in the watch a key closed: the whole seconds
// since LEFT, 0 to 59; the end's line how long it ran, at most 60.
void test_the_second_a_key_closed_at() {
  KeyWatch::Watch watch;
  watch.start(START);
  TEST_ASSERT_EQUAL_UINT8(0, watch.second(START));
  TEST_ASSERT_EQUAL_UINT8(0, watch.second(START + 999));
  TEST_ASSERT_EQUAL_UINT8(12, watch.second(START + 12345));
  TEST_ASSERT_EQUAL_UINT8(59, watch.second(START + 59999));
  TEST_ASSERT_EQUAL_UINT8(60, watch.second(START + 60000));
  TEST_ASSERT_EQUAL_UINT8(60, watch.second(START + 60150));  // loop() a poll late
}

// A new watch starts with nothing closed.
void test_a_new_watch_forgets_the_last() {
  KeyWatch::Watch watch;
  watch.start(START);
  watch.closed(2, 1);
  watch.stop();
  watch.start(START + 70000);
  TEST_ASSERT_EQUAL_UINT8(0, watch.count());
  TEST_ASSERT_FALSE(watch.over(START + 70000 + 59999));
}

// The end's lines stay within 100 characters (conventions 3.3) however many
// keys closed - a data line held would close a whole column: the count, and
// a row a line with every key of the row named. A key counts once in all.
void test_the_last_lines_fit_with_any_number_of_keys() {
  const uint8_t keyCount = KeyTest::State::keyCount();
  for (uint8_t closedKeys = 0; closedKeys <= keyCount; closedKeys++) {
    KeyWatch::Watch watch;
    watch.start(START);
    closeKeys(watch, closedKeys);
    closeKeys(watch, closedKeys);  // each once, however often
    TEST_ASSERT_EQUAL_UINT8(closedKeys, watch.count());
    char line[200];
    TEST_ASSERT_LESS_OR_EQUAL_INT(
        100, snprintf(line, sizeof(line), "Keyboard: watch %u s, %u keys closed by themselves",
                      (unsigned)KeyWatch::SECONDS, (unsigned)watch.count()));
    uint8_t named = 0;
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      const char* labels = rowLabels(watch, row);
      TEST_ASSERT_LESS_OR_EQUAL_INT(
          100, snprintf(line, sizeof(line), "Keyboard: closed by itself, row %u (%04X): %s",
                        (unsigned)row, (unsigned)KeyboardLayout::rowAddress(row), labels));
      for (const char* c = labels; *c != '\0'; c++) {
        named = (uint8_t)(named + (c == labels || *c == ' ' ? 1 : 0));
      }
    }
    TEST_ASSERT_EQUAL_UINT8(closedKeys, named);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_key_that_closes_during_the_watch_is_noted_and_named);
  RUN_TEST(test_the_count_and_the_labels_name_each_key_once);
  RUN_TEST(test_a_position_without_a_key_is_not_counted);
  RUN_TEST(test_no_count_outside_a_watch);
  RUN_TEST(test_the_tally_does_not_change_during_a_watch);
  RUN_TEST(test_the_watch_ends_at_sixty_seconds_or_on_left);
  RUN_TEST(test_the_second_a_key_closed_at);
  RUN_TEST(test_a_new_watch_forgets_the_last);
  RUN_TEST(test_the_last_lines_fit_with_any_number_of_keys);
  return UNITY_END();
}
