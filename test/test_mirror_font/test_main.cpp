// The Screen Mirror's character shapes and block graphics (MirrorFont.h):
// stored five bytes a shape and computed, they draw what the eight-byte
// tables of 1.6.0 drew.
#include <stdint.h>
#include <unity.h>

#include "MirrorFont.h"

void setUp() {}
void tearDown() {}

namespace {

uint32_t fnv(uint32_t hash, uint8_t byte) {
  return (hash ^ byte) * 16777619u;
}

}  // namespace

// Every row of every character of both fonts, in the order of the old table
// (font, code, row): its checksum was taken from the 1.6.0 table.
void test_every_shape_is_the_one_the_old_table_held() {
  uint32_t hash = 2166136261u;
  for (uint8_t font = 0; font < 2; font++) {
    for (uint8_t code = 0; code < 128; code++) {
      uint8_t rows[MirrorFont::ROWS];
      MirrorFont::rowsOf(font, code, rows);
      for (uint8_t r = 0; r < MirrorFont::ROWS; r++) {
        TEST_ASSERT_LESS_THAN_UINT8(32, rows[r]);  // five pixels
        hash = fnv(hash, rows[r]);
      }
    }
  }
  TEST_ASSERT_EQUAL_HEX32(0xAB11BEFF, hash);
}

// Font 0's first 32 codes are its codes 64-95.
void test_font_0_shows_codes_0_to_31_as_64_to_95() {
  for (uint8_t code = 0; code < 32; code++) {
    uint8_t low[MirrorFont::ROWS];
    uint8_t high[MirrorFont::ROWS];
    MirrorFont::rowsOf(0, code, low);
    MirrorFont::rowsOf(0, (uint8_t)(code + 64), high);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(high, low, MirrorFont::ROWS);
  }
}

// The 64 block graphics, three rows each, as the old table held them; and
// codes 128-255 show them modulo 64.
void test_the_block_graphics_are_the_ones_the_old_table_held() {
  uint32_t hash = 2166136261u;
  for (uint8_t code = 0; code < 64; code++) {
    for (uint8_t row = 0; row < 3; row++) {
      hash = fnv(hash, MirrorFont::graphicsRow(code, row));
      TEST_ASSERT_EQUAL_UINT8(MirrorFont::graphicsRow(code, row),
                              MirrorFont::graphicsRow((uint8_t)(code + 128), row));
      TEST_ASSERT_EQUAL_UINT8(MirrorFont::graphicsRow(code, row),
                              MirrorFont::graphicsRow((uint8_t)(code + 192), row));
    }
  }
  TEST_ASSERT_EQUAL_HEX32(0xA705D3D5, hash);
  // The top left block alone, and every block.
  TEST_ASSERT_EQUAL_UINT8(0x38, MirrorFont::graphicsRow(1, 0));
  TEST_ASSERT_EQUAL_UINT8(0x3F, MirrorFont::graphicsRow(63, 2));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_shape_is_the_one_the_old_table_held);
  RUN_TEST(test_font_0_shows_codes_0_to_31_as_64_to_95);
  RUN_TEST(test_the_block_graphics_are_the_ones_the_old_table_held);
  return UNITY_END();
}
