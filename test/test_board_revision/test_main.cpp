// What the harness takes from the board revision the operator has set: which
// family of main board it is, and with that whether bit 6 of the video RAM is
// memory.
//
// The facts are from the netlists of the US boards (Rev A, D, E, G) and of
// the Japanese ones (Jap20, Jap50) in the Model I reference: a US board has
// seven 2102 chips and makes bit 6 from bits 5 and 7; a Japanese board has
// two 2114 chips and stores all eight bits.
#include <stdint.h>
#include <unity.h>

#include "BoardRevision.h"

void setUp() {}
void tearDown() {}

void test_the_revisions_are_the_positions_of_the_menu() {
  // The Board Rev menu shows revision n in row n.
  TEST_ASSERT_EQUAL_UINT8(10, BOARD_REVISION_COUNT);
  TEST_ASSERT_EQUAL_UINT8(0, (uint8_t)BoardRevision::UNKNOWN);
  TEST_ASSERT_EQUAL_UINT8(1, (uint8_t)BoardRevision::REV_A);
  TEST_ASSERT_EQUAL_UINT8(4, (uint8_t)BoardRevision::REV_G);
  TEST_ASSERT_EQUAL_UINT8(5, (uint8_t)BoardRevision::REV_TEC_10);
  TEST_ASSERT_EQUAL_UINT8(9, (uint8_t)BoardRevision::REV_TEC_50);
}

void test_the_us_boards() {
  TEST_ASSERT_TRUE(BoardFamily::US == familyOf(BoardRevision::REV_A));
  TEST_ASSERT_TRUE(BoardFamily::US == familyOf(BoardRevision::REV_D));
  TEST_ASSERT_TRUE(BoardFamily::US == familyOf(BoardRevision::REV_E));
  TEST_ASSERT_TRUE(BoardFamily::US == familyOf(BoardRevision::REV_G));
}

void test_every_tec_board_is_japanese() {
  for (uint8_t r = (uint8_t)BoardRevision::REV_TEC_10; r <= (uint8_t)BoardRevision::REV_TEC_50;
       r++) {
    TEST_ASSERT_TRUE(BoardFamily::JAPANESE == familyOf((BoardRevision)r));
  }
}

void test_a_revision_that_is_not_set_is_taken_for_a_us_board() {
  // What the harness assumed before it looked at the revision at all, and
  // the board most machines have.
  TEST_ASSERT_TRUE(BoardFamily::US == familyOf(BoardRevision::UNKNOWN));
  // A value that is no revision is no reason for another table either.
  TEST_ASSERT_TRUE(BoardFamily::US == familyOf((BoardRevision)200));
}

void test_bit_6_of_the_video_ram_on_a_us_board_follows_the_lower_case_mod() {
  TEST_ASSERT_FALSE(storesVideoBit6(BoardRevision::REV_G, false));
  TEST_ASSERT_TRUE(storesVideoBit6(BoardRevision::REV_G, true));
  TEST_ASSERT_FALSE(storesVideoBit6(BoardRevision::UNKNOWN, false));
  TEST_ASSERT_TRUE(storesVideoBit6(BoardRevision::UNKNOWN, true));
}

void test_a_japanese_board_stores_bit_6_whatever_the_setting_says() {
  TEST_ASSERT_TRUE(storesVideoBit6(BoardRevision::REV_TEC_20, false));
  TEST_ASSERT_TRUE(storesVideoBit6(BoardRevision::REV_TEC_20, true));
  TEST_ASSERT_TRUE(storesVideoBit6(BoardRevision::REV_TEC_50, false));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_revisions_are_the_positions_of_the_menu);
  RUN_TEST(test_the_us_boards);
  RUN_TEST(test_every_tec_board_is_japanese);
  RUN_TEST(test_a_revision_that_is_not_set_is_taken_for_a_us_board);
  RUN_TEST(test_bit_6_of_the_video_ram_on_a_us_board_follows_the_lower_case_mod);
  RUN_TEST(test_a_japanese_board_stores_bit_6_whatever_the_setting_says);
  return UNITY_END();
}
