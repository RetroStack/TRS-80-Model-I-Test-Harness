// Which log lines pass their arguments to logWords() (M1TestHarness/LogWords.h,
// Log.h), and the word each argument is passed as: the bits a variadic call
// passes for it, which is what logPacked() reads either way.
//
// On the AVR an int is a word, so the word is all a variadic call passes; on
// the host it is the low half of what it passes, which is what is compared
// here.
#include <stdarg.h>
#include <stdint.h>
#include <unity.h>

#include "LogWords.h"

void setUp() {}
void tearDown() {}

namespace {

enum Plain : uint8_t { PLAIN_SEVEN = 7, PLAIN_LAST = 255 };
enum class Scoped : uint8_t { NINE = 9 };

struct ThreeBytes {
  uint8_t bytes[3];
};

// The low word of the int a variadic call passes for its argument: a char,
// a bool or a short is promoted to int on the way.
uint16_t passedWord(int count, ...) {
  va_list args;
  va_start(args, count);
  const int passed = va_arg(args, int);
  va_end(args);
  return (uint16_t)passed;
}

}  // namespace

// One to four arguments of two bytes or fewer go as words; none, five, or
// one wider than a word among them, as they are.
void test_one_to_four_word_arguments_go_as_words() {
  TEST_ASSERT_TRUE((WordArguments<uint8_t>::value));
  TEST_ASSERT_TRUE((WordArguments<char, bool>::value));
  TEST_ASSERT_TRUE((WordArguments<int16_t, uint16_t, Plain>::value));
  TEST_ASSERT_TRUE((WordArguments<uint16_t, int8_t, Scoped, uint8_t>::value));

  TEST_ASSERT_FALSE((WordArguments<>::value));
  TEST_ASSERT_FALSE((WordArguments<uint8_t, uint8_t, uint8_t, uint8_t, uint8_t>::value));
  TEST_ASSERT_FALSE((WordArguments<uint32_t>::value));
  TEST_ASSERT_FALSE((WordArguments<uint16_t, uint32_t>::value));
  TEST_ASSERT_FALSE((WordArguments<uint8_t, ThreeBytes>::value));
  TEST_ASSERT_FALSE((WordArguments<float, uint8_t>::value));
}

// Each argument's word is what a variadic call passes for it: a signed one
// with its sign carried into the high byte, as promotion carries it.
void test_a_word_is_what_a_variadic_call_passes() {
  const char letter = 'A';
  const char high = (char)-3;
  const signed char negative = -128;
  const uint8_t byte = 255;
  const int16_t below = -2;
  const uint16_t top = 0xBEEF;
  const bool yes = true;
  const bool no = false;
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, letter), wordOf(letter));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, high), wordOf(high));
  TEST_ASSERT_EQUAL_HEX16(0xFF80, wordOf(negative));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, negative), wordOf(negative));
  TEST_ASSERT_EQUAL_HEX16(0x00FF, wordOf(byte));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, byte), wordOf(byte));
  TEST_ASSERT_EQUAL_HEX16(0xFFFE, wordOf(below));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, below), wordOf(below));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, top), wordOf(top));
  TEST_ASSERT_EQUAL_HEX16(1, wordOf(yes));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, yes), wordOf(yes));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, no), wordOf(no));
  TEST_ASSERT_EQUAL_HEX16(passedWord(1, PLAIN_LAST), wordOf(PLAIN_LAST));
  TEST_ASSERT_EQUAL_HEX16(7, wordOf(PLAIN_SEVEN));
  TEST_ASSERT_EQUAL_HEX16(9, wordOf(Scoped::NINE));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_one_to_four_word_arguments_go_as_words);
  RUN_TEST(test_a_word_is_what_a_variadic_call_passes);
  return UNITY_END();
}
