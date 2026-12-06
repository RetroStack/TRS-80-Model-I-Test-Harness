// The board map (BoardMap.h, BoardMaps.h): every part of the ledger has a
// place on its board, every place is on the board, each board fits each
// colour panel the right way round, and the states look apart.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "BoardMap.h"
#include "FaultDictionary.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

using BoardMap::Board;
using BoardMap::Layout;

void setUp() {}
void tearDown() {}

namespace {

// The map's area on each colour panel: the content area less two lines of
// legend.
struct Area {
  const char* name;
  uint16_t width;
  uint16_t height;
  bool portrait;
};

const Area AREAS[] = {
    {"ST7735 160x128", 158, 96, false},  {"ST7789 240x240", 238, 150, false},
    {"ST7789 320x170", 318, 94, false},  {"ILI9341, ST7789 320x240", 318, 150, false},
    {"ST7796 480x320", 478, 230, false}, {"HX8357 320x480", 318, 390, true},
};

Board boardOf(uint8_t dictionaryBoard) {
  return dictionaryBoard == FaultDictionary::KEYBOARD              ? Board::KEYBOARD
         : dictionaryBoard == FaultDictionary::EXPANSION_INTERFACE ? Board::EI
                                                                   : Board::MAIN;
}

void assertEveryPartPlaced(const FaultDictionary::Dictionary& dictionary, const char* name) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    char message[64];
    snprintf(message, sizeof(message), "%s: %s has no place on its board", name, part.ref);
    TEST_ASSERT_TRUE_MESSAGE(BoardMap::find(BoardMap::layoutOf(boardOf(part.board)), part.ref) >= 0,
                             message);
  }
}

}  // namespace

// The map holds the parts the ledger names, from all three tables.
void test_every_part_of_the_ledger_has_a_place() {
  assertEveryPartPlaced(DictionaryRevG::dictionary(), "Rev G");
  assertEveryPartPlaced(DictionaryRevGEi::dictionary(), "Rev G + EI");
  assertEveryPartPlaced(DictionaryEi::dictionary(), "EI alone");
}

void test_every_place_is_on_its_board_and_has_a_size() {
  for (uint8_t b = 0; b < (uint8_t)Board::COUNT; b++) {
    const Layout layout = BoardMap::layoutOf((Board)b);
    TEST_ASSERT_TRUE(layout.count > 0);
    uint8_t runParts = 0;
    for (uint8_t r = 0; r < layout.runCount; r++) {
      runParts = (uint8_t)(runParts + layout.runs[r].count);
    }
    TEST_ASSERT_EQUAL_UINT8(layout.count, runParts);  // a box for each part of the runs
    for (uint8_t i = 0; i < layout.count; i++) {
      const BoardMaps::Box box = BoardMap::boxAt(layout, i);
      TEST_ASSERT_TRUE(box.x1 > box.x0 && box.y1 > box.y0);
      TEST_ASSERT_TRUE(box.x1 <= layout.width && box.y1 <= layout.height);
    }
  }
}

// The boards are all wider than high: turned only on the portrait panel,
// where that makes them larger; centred, and inside the area.
void test_each_board_fits_each_panel_the_right_way_round() {
  for (uint8_t a = 0; a < sizeof(AREAS) / sizeof(AREAS[0]); a++) {
    for (uint8_t b = 0; b < (uint8_t)Board::COUNT; b++) {
      const Layout layout = BoardMap::layoutOf((Board)b);
      const BoardMap::Fit fit = BoardMap::fit(1, 20, AREAS[a].width, AREAS[a].height, layout);
      TEST_ASSERT_EQUAL_MESSAGE(AREAS[a].portrait, fit.turned, AREAS[a].name);
      TEST_ASSERT_TRUE_MESSAGE(fit.scale > 0, AREAS[a].name);
      TEST_ASSERT_TRUE_MESSAGE(fit.left >= 1 && fit.left + fit.width <= 1 + AREAS[a].width,
                               AREAS[a].name);
      TEST_ASSERT_TRUE_MESSAGE(fit.top >= 20 && fit.top + fit.height <= 20 + AREAS[a].height,
                               AREAS[a].name);
      // As large as fits: one side of the area is filled to within a pixel.
      TEST_ASSERT_TRUE_MESSAGE(fit.width + 2 >= AREAS[a].width || fit.height + 2 >= AREAS[a].height,
                               AREAS[a].name);
      for (uint8_t i = 0; i < layout.count; i++) {
        const BoardMap::Pixels p = BoardMap::place(fit, layout, BoardMap::boxAt(layout, i));
        TEST_ASSERT_TRUE_MESSAGE(p.x >= fit.left && p.x + p.w <= fit.left + fit.width + 1,
                                 AREAS[a].name);
        TEST_ASSERT_TRUE_MESSAGE(p.y >= fit.top && p.y + p.h <= fit.top + fit.height + 1,
                                 AREAS[a].name);
      }
    }
  }
}

// A reference finds its place in the runs: Z19 is the main board's
// nineteenth Z after J4, Q1-6, R50-51, R58 and Y1; nothing else is found.
void test_a_reference_finds_its_place_in_the_runs() {
  const Layout main = BoardMap::layoutOf(Board::MAIN);
  TEST_ASSERT_EQUAL_INT16(0, BoardMap::find(main, "J4"));
  TEST_ASSERT_EQUAL_INT16(11 + 18, BoardMap::find(main, "Z19"));
  TEST_ASSERT_EQUAL_INT16(-1, BoardMap::find(main, "R52"));
  TEST_ASSERT_EQUAL_INT16(-1, BoardMap::find(main, "Z"));
  TEST_ASSERT_EQUAL_INT16(-1, BoardMap::find(main, "SW1"));
  TEST_ASSERT_EQUAL_INT16(0, BoardMap::find(BoardMap::layoutOf(Board::KEYBOARD), "SW1"));
}

// Turned a quarter clockwise: what is at the board's top left is at the
// panel's top right.
void test_a_turned_board_has_its_top_left_at_the_top_right() {
  const Layout layout = BoardMap::layoutOf(Board::MAIN);
  const BoardMap::Fit fit = BoardMap::fit(0, 0, 318, 390, layout);
  TEST_ASSERT_TRUE(fit.turned);
  const BoardMaps::Box corner = {0, 0, 3, 3};
  const BoardMap::Pixels p = BoardMap::place(fit, layout, corner);
  TEST_ASSERT_TRUE(p.x + p.w >= fit.left + fit.width - 1);
  TEST_ASSERT_TRUE(p.y <= fit.top + 1);
}

// Problems red, pending yellow, passed green: and the states that need
// telling apart - unchecked from pending, a problem from what failed with
// it - look different.
void test_the_states_look_apart() {
  const BoardMap::Look suspect = BoardMap::lookOf(0);
  const BoardMap::Look undecided = BoardMap::lookOf(1);
  const BoardMap::Look notTested = BoardMap::lookOf(2);
  const BoardMap::Look partly = BoardMap::lookOf(3);
  const BoardMap::Look good = BoardMap::lookOf(4);
  TEST_ASSERT_EQUAL_HEX16(0xF800, suspect.colour);
  TEST_ASSERT_EQUAL(BoardMap::FRAMED, suspect.style);
  TEST_ASSERT_NOT_EQUAL(suspect.colour, undecided.colour);
  TEST_ASSERT_EQUAL_HEX16(partly.colour, notTested.colour);
  TEST_ASSERT_NOT_EQUAL(partly.style, notTested.style);
  TEST_ASSERT_EQUAL_HEX16(0x07E0, good.colour);
  TEST_ASSERT_EQUAL(BoardMap::FILLED, good.style);
  for (uint8_t state = 0; state < 8; state++) {
    TEST_ASSERT_NOT_EQUAL(BoardMap::PCB, BoardMap::lookOf(state).colour);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_part_of_the_ledger_has_a_place);
  RUN_TEST(test_every_place_is_on_its_board_and_has_a_size);
  RUN_TEST(test_each_board_fits_each_panel_the_right_way_round);
  RUN_TEST(test_a_reference_finds_its_place_in_the_runs);
  RUN_TEST(test_a_turned_board_has_its_top_left_at_the_top_right);
  RUN_TEST(test_the_states_look_apart);
  return UNITY_END();
}
