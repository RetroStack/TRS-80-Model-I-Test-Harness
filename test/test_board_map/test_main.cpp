// The board map (BoardMap.h, BoardMaps.h): every part of the ledger has a
// place on its board, every place is on the board, each board fits each
// colour panel the right way round, the states look apart, and the texts
// around the board end within every colour panel.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "BoardMap.h"
#include "FaultDictionary.h"
#include "LedgerText.h"
#include "Panels.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

using BoardMap::Board;
using BoardMap::Layout;

void setUp() {}
void tearDown() {}

namespace {

void assertEveryPartPlaced(const FaultDictionary::Dictionary& dictionary, const char* name) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    char message[64];
    snprintf(message, sizeof(message), "%s: %s has no place on its board", name, part.ref);
    TEST_ASSERT_TRUE_MESSAGE(
        BoardMap::find(BoardMap::layoutOf(BoardMap::boardOf(part.board)), part.ref) >= 0, message);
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
  for (uint8_t a = 0; a < Panels::COUNT; a++) {
    const Panels::Panel& panel = Panels::ALL[a];
    if (!panel.colour) {
      continue;  // no board map on the 128x64 panels
    }
    const BoardMap::Area area = BoardMap::boardArea(panel.width, panel.height);
    const bool portrait = panel.height > panel.width;
    for (uint8_t b = 0; b < (uint8_t)Board::COUNT; b++) {
      const Layout layout = BoardMap::layoutOf((Board)b);
      const BoardMap::Fit fit = BoardMap::fit(area.left, area.top, area.width, area.height, layout);
      TEST_ASSERT_EQUAL_MESSAGE(portrait, fit.turned, panel.name);
      TEST_ASSERT_TRUE_MESSAGE(fit.scale > 0, panel.name);
      TEST_ASSERT_TRUE_MESSAGE(
          fit.left >= area.left && fit.left + fit.width <= area.left + area.width, panel.name);
      TEST_ASSERT_TRUE_MESSAGE(
          fit.top >= area.top && fit.top + fit.height <= area.top + area.height, panel.name);
      // As large as fits: one side of the area is filled to within a pixel.
      TEST_ASSERT_TRUE_MESSAGE(fit.width + 2 >= area.width || fit.height + 2 >= area.height,
                               panel.name);
      for (uint8_t i = 0; i < layout.count; i++) {
        const BoardMap::Pixels p = BoardMap::place(fit, layout, BoardMap::boxAt(layout, i));
        TEST_ASSERT_TRUE_MESSAGE(p.x >= fit.left && p.x + p.w <= fit.left + fit.width + 1,
                                 panel.name);
        TEST_ASSERT_TRUE_MESSAGE(p.y >= fit.top && p.y + p.h <= fit.top + fit.height + 1,
                                 panel.name);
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
  const Panels::Panel& panel = Panels::ALL[Panels::HX8357];
  const BoardMap::Area area = BoardMap::boardArea(panel.width, panel.height);  // 318 x 429
  const BoardMap::Fit fit = BoardMap::fit(area.left, area.top, area.width, area.height, layout);
  TEST_ASSERT_TRUE(fit.turned);
  const BoardMaps::Box corner = {0, 0, 3, 3};
  const BoardMap::Pixels p = BoardMap::place(fit, layout, corner);
  TEST_ASSERT_TRUE(p.x + p.w >= fit.left + fit.width - 1);
  TEST_ASSERT_TRUE(p.y <= fit.top + 1);
}

// Problems red, pending yellow, passed green: and the states that need
// telling apart - unchecked from pending, a problem from what failed with
// it - look different. The states of one hue differ in shape too, for a
// reader who does not tell orange, yellow and green apart.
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
  // Red, orange and grey have a state each; yellow and green two or three,
  // and their shapes differ - but Seen working's and By eye's, which the
  // legend shows side by side.
  for (uint8_t a = 0; a < 8; a++) {
    for (uint8_t b = (uint8_t)(a + 1); b < 8; b++) {
      const BoardMap::Look one = BoardMap::lookOf(a);
      const BoardMap::Look other = BoardMap::lookOf(b);
      const bool seenAndByEye = a == (uint8_t)Diagnosis::PartState::SEEN_WORKING &&
                                b == (uint8_t)Diagnosis::PartState::BY_EYE;
      if (one.colour == other.colour && !seenAndByEye) {
        TEST_ASSERT_NOT_EQUAL(one.style, other.style);
      }
    }
  }
  TEST_ASSERT_EQUAL(BoardMap::DIAGONAL, undecided.style);
  TEST_ASSERT_EQUAL(BoardMap::HALF, partly.style);
  TEST_ASSERT_EQUAL(BoardMap::DOTTED, BoardMap::lookOf(5).style);
  TEST_ASSERT_EQUAL(BoardMap::DOTTED, BoardMap::lookOf(6).style);
}

// A shape from 4 pixels each way; a smaller box shows the colour as before
// the shapes: filled, or the frame of the outlined states.
void test_a_shape_is_drawn_on_a_box_of_four_pixels_or_more() {
  const uint8_t shaped[] = {BoardMap::HALF, BoardMap::DIAGONAL, BoardMap::DOTTED};
  const uint8_t plain[] = {BoardMap::FILLED, BoardMap::FILLED, BoardMap::OUTLINE};
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL_UINT8(shaped[i], BoardMap::styleIn(shaped[i], 4, 4));
    TEST_ASSERT_EQUAL_UINT8(shaped[i], BoardMap::styleIn(shaped[i], 7, 26));
    TEST_ASSERT_EQUAL_UINT8(plain[i], BoardMap::styleIn(shaped[i], 3, 26));
    TEST_ASSERT_EQUAL_UINT8(plain[i], BoardMap::styleIn(shaped[i], 26, 3));
  }
  const uint8_t kept[] = {BoardMap::FILLED, BoardMap::OUTLINE, BoardMap::FRAMED};
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL_UINT8(kept[i], BoardMap::styleIn(kept[i], 2, 2));
    TEST_ASSERT_EQUAL_UINT8(kept[i], BoardMap::styleIn(kept[i], 9, 9));
  }
  // The filled half and the dot lie inside the frame and leave some of the
  // inside free: a half filled box is not a filled one, a dotted one not a
  // frame, from the smallest box with a shape up; the others fill the box.
  for (uint16_t w = BoardMap::SHAPE_LEAST; w <= 40; w++) {
    for (uint16_t h = BoardMap::SHAPE_LEAST; h <= 40; h++) {
      const BoardMap::Pixels box = {10, 20, w, h};
      BoardMap::Pixels half = box;
      BoardMap::fill(half, BoardMap::HALF);
      TEST_ASSERT_TRUE(half.x == box.x && half.w == box.w);
      TEST_ASSERT_TRUE(half.y > box.y + 1);  // a free row inside the frame above it
      TEST_ASSERT_TRUE(half.h >= h / 2);
      TEST_ASSERT_EQUAL_INT16(box.y + (int16_t)box.h, half.y + (int16_t)half.h);
      BoardMap::Pixels dot = box;
      BoardMap::fill(dot, BoardMap::DOTTED);
      TEST_ASSERT_TRUE(dot.w >= 1 && dot.w == dot.h);
      TEST_ASSERT_TRUE(dot.x > box.x && dot.x + (int16_t)dot.w <= box.x + (int16_t)box.w - 1);
      TEST_ASSERT_TRUE(dot.y > box.y && dot.y + (int16_t)dot.h <= box.y + (int16_t)box.h - 1);
      TEST_ASSERT_TRUE(dot.w * dot.h < (w - 2) * (h - 2));
      const uint8_t whole[] = {BoardMap::FILLED, BoardMap::FRAMED, BoardMap::DIAGONAL};
      for (uint8_t i = 0; i < 3; i++) {
        BoardMap::Pixels all = box;
        BoardMap::fill(all, whole[i]);
        TEST_ASSERT_TRUE(all.x == box.x && all.y == box.y && all.w == w && all.h == h);
      }
    }
  }
}

// The suspects' digits: in every main-board DRAM's box - where a stuck bit
// puts its suspects - on every colour panel but the 160x128 one, whose
// boxes are 3 to 5 pixels wide; centred, a pixel in from the box's edge.
void test_a_suspects_digit_fits_a_dram_on_every_colour_panel_but_the_smallest() {
  const char* const DRAMS[] = {"Z13", "Z14", "Z15", "Z16", "Z17", "Z18", "Z19", "Z20"};
  const Layout main = BoardMap::layoutOf(Board::MAIN);
  for (uint8_t a = 0; a < Panels::COUNT; a++) {
    const Panels::Panel& panel = Panels::ALL[a];
    if (!panel.colour) {
      continue;
    }
    const BoardMap::Area area = BoardMap::boardArea(panel.width, panel.height);
    const BoardMap::Fit fit = BoardMap::fit(area.left, area.top, area.width, area.height, main);
    for (uint8_t d = 0; d < 8; d++) {
      const BoardMap::Pixels box = BoardMap::place(
          fit, main, BoardMap::boxAt(main, (uint8_t)BoardMap::find(main, DRAMS[d])));
      char message[64];
      snprintf(message, sizeof(message), "%s: %s %ux%u", panel.name, DRAMS[d], box.w, box.h);
      TEST_ASSERT_EQUAL_MESSAGE(a != Panels::ST7735, BoardMap::digitFits(box), message);
      if (BoardMap::digitFits(box)) {
        const int16_t x = (int16_t)(box.x + (box.w - BoardMap::DIGIT_WIDTH) / 2);
        const int16_t y = (int16_t)(box.y + (box.h - BoardMap::DIGIT_HEIGHT) / 2);
        TEST_ASSERT_TRUE_MESSAGE(x > box.x && x + BoardMap::DIGIT_WIDTH < box.x + box.w, message);
        TEST_ASSERT_TRUE_MESSAGE(y > box.y && y + BoardMap::DIGIT_HEIGHT < box.y + box.h, message);
      }
      // A shape on every one of them, the smallest panel's narrowest too
      // where it has 4 pixels.
      TEST_ASSERT_TRUE_MESSAGE(
          a == Panels::ST7735 || BoardMap::styleIn(BoardMap::HALF, box.w, box.h) == BoardMap::HALF,
          message);
    }
  }
}

// A place of the runs gives back the reference it was found by, for every
// part of every board.
void test_a_place_gives_back_its_reference() {
  for (uint8_t b = 0; b < (uint8_t)Board::COUNT; b++) {
    const Layout layout = BoardMap::layoutOf((Board)b);
    uint8_t index = 0;
    for (uint8_t r = 0; r < layout.runCount; r++) {
      for (uint8_t n = 0; n < layout.runs[r].count; n++, index++) {
        char ref[16];
        snprintf(ref, sizeof(ref), "%s%u", layout.runs[r].prefix,
                 (unsigned)(layout.runs[r].first + n));
        BoardMaps::Run run;
        const uint16_t number = BoardMap::refAt(layout, index, run);
        char back[16];
        snprintf(back, sizeof(back), "%s%u", run.prefix, (unsigned)number);
        TEST_ASSERT_EQUAL_STRING(ref, back);
        TEST_ASSERT_EQUAL_UINT8(strlen(ref), BoardMap::refLength(run, number));
        TEST_ASSERT_EQUAL_INT16(index, BoardMap::find(layout, ref));
      }
    }
  }
}

namespace {

uint16_t textWidth(const char* text) {
  return (uint16_t)(DisplayBasics::FONT_WIDTH * strlen(text));
}

// What the legend takes on each panel, by Panels::Index: its lines, all
// eight states' words in Diagnosis's order (0 for the 128x64 panels, which
// have no map).
const uint8_t LEGEND_LINES[Panels::COUNT] = {2, 2, 2, 3, 2, 4, 0};

}  // namespace

// The two lines at the top: "Map: " and the longest board's name, and the
// buttons, whole on the narrowest colour panel too.
void test_the_name_and_the_buttons_fit_every_colour_panel() {
  for (uint8_t a = 0; a < Panels::COUNT; a++) {
    const Panels::Panel& panel = Panels::ALL[a];
    if (!panel.colour) {
      continue;
    }
    const uint8_t columns = BoardMap::columnsOf(panel.width);
    for (uint8_t b = 0; b < (uint8_t)Board::COUNT; b++) {
      const char* name = BoardMap::boardName((Board)b, 255);
      TEST_ASSERT_TRUE_MESSAGE(strlen(BoardMap::TITLE) + strlen(name) <= columns, panel.name);
    }
    TEST_ASSERT_TRUE_MESSAGE(strlen(BoardMap::BUTTONS) <= columns, panel.name);
    TEST_ASSERT_TRUE_MESSAGE(strlen(BoardMap::BUTTONS_ONE_BOARD) <= columns, panel.name);
  }
  TEST_ASSERT_EQUAL_STRING("Expansion Interface", BoardMap::boardName(Board::EI, 19));
  TEST_ASSERT_EQUAL_STRING("EI", BoardMap::boardName(Board::EI, 18));
  TEST_ASSERT_EQUAL_STRING("Main board", BoardMap::boardName(Board::MAIN, 2));
}

// The legend names every state once, in the Diagnosis page's words; each
// entry - its swatch and word - ends within the panel, an entry starts a
// line only where it would not end within the one before, and the lines
// are those the board's area leaves room for.
void test_the_legend_ends_within_every_colour_panel() {
  uint8_t named = 0;
  for (uint8_t entry = 0; entry < BoardMap::LEGEND_COUNT; entry++) {
    named = (uint8_t)(named | (1u << (uint8_t)BoardMap::legendState(entry)));
    TEST_ASSERT_EQUAL_UINT16(
        BoardMap::SWATCH_ROOM + textWidth(LedgerText::stateWord(BoardMap::legendState(entry))),
        BoardMap::legendWidth(entry));
  }
  TEST_ASSERT_EQUAL_HEX8(0xFF, named);
  TEST_ASSERT_EQUAL_STRING("Partly", LedgerText::stateWord(Diagnosis::PartState::PARTLY_TESTED));
  TEST_ASSERT_EQUAL_STRING("By eye", LedgerText::stateWord(Diagnosis::PartState::BY_EYE));

  for (uint8_t a = 0; a < Panels::COUNT; a++) {
    const Panels::Panel& panel = Panels::ALL[a];
    if (!panel.colour) {
      continue;
    }
    BoardMap::LegendSpot before = {0, 0};
    for (uint8_t entry = 0; entry < BoardMap::LEGEND_COUNT; entry++) {
      const BoardMap::LegendSpot spot = BoardMap::legendSpot(panel.width, entry);
      char message[80];
      snprintf(message, sizeof(message), "%s: %s", panel.name,
               LedgerText::stateWord(BoardMap::legendState(entry)));
      TEST_ASSERT_TRUE_MESSAGE(spot.x >= BoardMap::TEXT_LEFT, message);
      TEST_ASSERT_TRUE_MESSAGE(spot.x + BoardMap::legendWidth(entry) <= panel.width, message);
      if (entry > 0 && spot.line == before.line) {
        TEST_ASSERT_TRUE_MESSAGE(
            spot.x >= before.x + BoardMap::legendWidth((uint8_t)(entry - 1)) + BoardMap::LEGEND_GAP,
            message);
      } else if (entry > 0) {
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(before.line + 1, spot.line, message);
        TEST_ASSERT_EQUAL_INT16_MESSAGE(BoardMap::TEXT_LEFT, spot.x, message);
        TEST_ASSERT_TRUE_MESSAGE(before.x + BoardMap::legendWidth((uint8_t)(entry - 1)) +
                                         BoardMap::LEGEND_GAP + BoardMap::legendWidth(entry) >
                                     panel.width,
                                 message);
      }
      before = spot;
    }
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(LEGEND_LINES[a], BoardMap::legendLines(panel.width),
                                    panel.name);
    // The legend and the suspects' line under the board, the last line's
    // glyphs within the panel.
    const BoardMap::Area area = BoardMap::boardArea(panel.width, panel.height);
    const int16_t top = BoardMap::legendTop(panel.width, panel.height);
    TEST_ASSERT_TRUE_MESSAGE(area.top + (int16_t)area.height < top, panel.name);
    TEST_ASSERT_EQUAL_INT16_MESSAGE(panel.height - BoardMap::LINE,
                                    top + BoardMap::legendLines(panel.width) * BoardMap::LINE,
                                    panel.name);
  }
}

// The suspects' line: "Suspects: ", the references in the room it leaves
// and " +NN" end within every colour panel, and the room holds the longest
// reference of each board.
void test_the_suspects_line_ends_within_every_colour_panel() {
  const uint8_t ROOM[Panels::COUNT] = {65, 39, 39, 25, 39, 12, 0};
  for (uint8_t a = 0; a < Panels::COUNT; a++) {
    const Panels::Panel& panel = Panels::ALL[a];
    if (!panel.colour) {
      continue;
    }
    const uint8_t room = BoardMap::suspectsRoom(panel.width);
    TEST_ASSERT_TRUE_MESSAGE(
        BoardMap::TEXT_LEFT + DisplayBasics::FONT_WIDTH *
                                  (strlen(BoardMap::SUSPECTS) + room + BoardMap::MORE_ROOM) <=
            panel.width,
        panel.name);
    for (uint8_t b = 0; b < (uint8_t)Board::COUNT; b++) {
      const Layout layout = BoardMap::layoutOf((Board)b);
      for (uint8_t r = 0; r < layout.runCount; r++) {
        char ref[16];
        snprintf(ref, sizeof(ref), "%s%u", layout.runs[r].prefix,
                 (unsigned)(layout.runs[r].first + layout.runs[r].count - 1));
        TEST_ASSERT_TRUE_MESSAGE(strlen(ref) <= room, panel.name);
      }
    }
  }
  for (uint8_t a = 0; a < Panels::COUNT; a++) {
    if (Panels::ALL[a].colour) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(ROOM[a], BoardMap::suspectsRoom(Panels::ALL[a].width),
                                      Panels::ALL[a].name);
    }
  }
}

namespace {

// What BoardMap::writeSuspects() writes, as the panel would show it.
struct Text {
  char line[96];
  size_t used;
  void print(char c) {
    if (used + 1 < sizeof(line)) {
      line[used++] = c;
      line[used] = '\0';
    }
  }
  void print(const char* text) {
    for (; *text != '\0'; text++) {
      print(*text);
    }
  }
  void print(uint16_t number) {
    char digits[8];
    snprintf(digits, sizeof(digits), "%u", (unsigned)number);
    print((const char*)digits);
  }
};

// The suspects' line as drawSuspects() (BoardMapView.cpp) prints it.
const char* suspectsLine(Text& text, const Layout& layout, const uint8_t* places, uint8_t suspects,
                         bool numbered, uint16_t width) {
  snprintf(text.line, sizeof(text.line), "%s", BoardMap::SUSPECTS);
  text.used = strlen(text.line);
  BoardMap::writeSuspects(text, layout, places, suspects, numbered, width);
  return text.line;
}

}  // namespace

// The suspects' line, numbered or not: of twelve suspects the first nine
// - DRAMs and a buffer - as many named as end within the panel, in the
// order of their numbers on the board, and the count of the others.
void test_the_numbered_suspects_line_ends_within_every_colour_panel() {
  const char* const REFS[] = {"Z13", "Z14", "Z15", "Z16", "Z17", "Z18", "Z19", "Z20", "Z68"};
  const Layout main = BoardMap::layoutOf(Board::MAIN);
  uint8_t places[BoardMap::NUMBERED];
  for (uint8_t i = 0; i < BoardMap::NUMBERED; i++) {
    places[i] = (uint8_t)BoardMap::find(main, REFS[i]);
  }
  // Named with numbers and without, by Panels::Index.
  const uint8_t NAMED[Panels::COUNT][2] = {{9, 9}, {6, 9}, {6, 9}, {4, 6}, {6, 9}, {2, 3}, {0, 0}};
  Text text;
  for (uint8_t a = 0; a < Panels::COUNT; a++) {
    const Panels::Panel& panel = Panels::ALL[a];
    if (!panel.colour) {
      continue;
    }
    for (uint8_t form = 0; form < 2; form++) {
      const char* line = suspectsLine(text, main, places, 12, form == 0, panel.width);
      TEST_ASSERT_TRUE_MESSAGE(
          BoardMap::TEXT_LEFT + DisplayBasics::FONT_WIDTH * strlen(line) <= panel.width, line);
      uint8_t named = 0;
      for (const char* c = line; *c != '\0'; c++) {
        named = (uint8_t)(named + (*c == 'Z' ? 1 : 0));
      }
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(NAMED[a][form], named, line);
      char more[8];
      snprintf(more, sizeof(more), " +%u", (unsigned)(12 - named));
      TEST_ASSERT_EQUAL_STRING_MESSAGE(more, line + strlen(line) - strlen(more), line);
    }
  }
  TEST_ASSERT_EQUAL_STRING("Suspects: 1 Z13 2 Z14 +10",
                           suspectsLine(text, main, places, 12, true, 160));
  TEST_ASSERT_EQUAL_STRING("Suspects: Z13 Z14 Z15 +9",
                           suspectsLine(text, main, places, 12, false, 160));
  TEST_ASSERT_EQUAL_STRING("Suspects: 1 Z13 2 Z14 3 Z15 4 Z16 5 Z17 6 Z18 7 Z19 8 Z20 9 Z68",
                           suspectsLine(text, main, places, 9, true, 480));
  TEST_ASSERT_EQUAL_STRING("Suspects: 1 Z13 2 Z14", suspectsLine(text, main, places, 2, true, 240));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_part_of_the_ledger_has_a_place);
  RUN_TEST(test_every_place_is_on_its_board_and_has_a_size);
  RUN_TEST(test_each_board_fits_each_panel_the_right_way_round);
  RUN_TEST(test_a_reference_finds_its_place_in_the_runs);
  RUN_TEST(test_a_turned_board_has_its_top_left_at_the_top_right);
  RUN_TEST(test_the_states_look_apart);
  RUN_TEST(test_a_shape_is_drawn_on_a_box_of_four_pixels_or_more);
  RUN_TEST(test_a_suspects_digit_fits_a_dram_on_every_colour_panel_but_the_smallest);
  RUN_TEST(test_a_place_gives_back_its_reference);
  RUN_TEST(test_the_name_and_the_buttons_fit_every_colour_panel);
  RUN_TEST(test_the_legend_ends_within_every_colour_panel);
  RUN_TEST(test_the_suspects_line_ends_within_every_colour_panel);
  RUN_TEST(test_the_numbered_suspects_line_ends_within_every_colour_panel);
  return UNITY_END();
}
