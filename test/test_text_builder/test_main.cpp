// Text put together in a bounded buffer, the hex digits and the bit count
// (M1TestHarness/TextBuilder.h, Bits.h).
//
// The ledger's lines and the board hints are built in buffers the size of a
// display line: a text that does not fit is cut, never written past the
// end, and always ended.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "Bits.h"
#include "TextBuilder.h"

void setUp() {}
void tearDown() {}

void test_pieces_are_joined_in_order_and_the_text_is_ended() {
  char out[16];
  memset(out, 'x', sizeof(out));
  TextBuilder text(out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("", out);
  text.add("Z");
  text.number(19);
  text.add(',');
  text.add(' ');
  text.hex4(0x3C0F);
  TEST_ASSERT_EQUAL_STRING("Z19, 3C0F", out);
  TEST_ASSERT_EQUAL_UINT8(9, text.used);
}

void test_a_text_that_does_not_fit_is_cut_and_still_ended() {
  // The builder gets the first eight bytes of one block; the four after them
  // are what a write past its end would change.
  char block[12];
  memset(block, 'x', sizeof(block));
  TextBuilder text(block, 8);
  text.add("0123456789");
  TEST_ASSERT_EQUAL_STRING("0123456", block);  // seven characters and the end
  text.number(42);
  text.add('!');
  TEST_ASSERT_EQUAL_STRING("0123456", block);
  TEST_ASSERT_EQUAL_MEMORY("xxxx", block + 8, 4);
}

void test_numbers_have_no_leading_zeros_and_zero_is_a_digit() {
  char out[24];
  TextBuilder text(out, sizeof(out));
  text.number(0);
  text.add(' ');
  text.number(7);
  text.add(' ');
  text.number(65535);
  TEST_ASSERT_EQUAL_STRING("0 7 65535", out);
}

void test_hex_is_four_upper_case_digits_with_leading_zeros() {
  char out[24];
  TextBuilder text(out, sizeof(out));
  text.hex4(0x0000);
  text.add(' ');
  text.hex4(0x00AB);
  text.add(' ');
  text.hex4(0xFFFF);
  TEST_ASSERT_EQUAL_STRING("0000 00AB FFFF", out);
}

void test_a_flash_text_is_added_as_it_is() {
  static const char NAME[] PROGMEM = "Japanese";
  char out[16];
  TextBuilder text(out, sizeof(out));
  text.add("Rev G or ");
  text.addFlash(NAME);
  TEST_ASSERT_EQUAL_STRING("Rev G or Japane", out);  // cut at fifteen
}

void test_every_nibble_has_its_digit() {
  const char* digits = "0123456789ABCDEF";
  for (uint8_t nibble = 0; nibble < 16; nibble++) {
    TEST_ASSERT_EQUAL_CHAR(digits[nibble], hexDigit(nibble));
  }
}

// The digits asked for, upper case and with leading zeros, and no end: the
// next text goes on where putHex() returns.
void test_put_hex_writes_the_digits_asked_for_and_returns_where_they_end() {
  char out[8];
  memset(out, 'x', sizeof(out));
  char* end = putHex(out, 0x0A, 2);
  TEST_ASSERT_EQUAL_PTR(out + 2, end);
  TEST_ASSERT_EQUAL_MEMORY("0Ax", out, 3);
  end = putHex(end, 0xF3, 4);
  TEST_ASSERT_EQUAL_PTR(out + 6, end);
  TEST_ASSERT_EQUAL_MEMORY("0A00F3xx", out, 8);
  TEST_ASSERT_EQUAL_PTR(out + 6, putHex(out + 6, 0xBEEF, 0));  // no digit asked, none written
  TEST_ASSERT_EQUAL_MEMORY("0A00F3xx", out, 8);
}

void test_bits_are_counted_in_both_bytes() {
  TEST_ASSERT_EQUAL_UINT8(0, bitCount(0));
  TEST_ASSERT_EQUAL_UINT8(1, bitCount(0x0001));
  TEST_ASSERT_EQUAL_UINT8(1, bitCount(0x8000));
  TEST_ASSERT_EQUAL_UINT8(8, bitCount(0x00FF));
  TEST_ASSERT_EQUAL_UINT8(4, bitCount(0xA0A0));
  TEST_ASSERT_EQUAL_UINT8(16, bitCount(0xFFFF));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_pieces_are_joined_in_order_and_the_text_is_ended);
  RUN_TEST(test_a_text_that_does_not_fit_is_cut_and_still_ended);
  RUN_TEST(test_numbers_have_no_leading_zeros_and_zero_is_a_digit);
  RUN_TEST(test_hex_is_four_upper_case_digits_with_leading_zeros);
  RUN_TEST(test_a_flash_text_is_added_as_it_is);
  RUN_TEST(test_every_nibble_has_its_digit);
  RUN_TEST(test_put_hex_writes_the_digits_asked_for_and_returns_where_they_end);
  RUN_TEST(test_bits_are_counted_in_both_bytes);
  return UNITY_END();
}
