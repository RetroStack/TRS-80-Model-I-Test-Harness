#ifndef BOARD_MAP_H
#define BOARD_MAP_H

// The board map: where each part of the ledger sits on its board, and how a
// part in each state is drawn. The layouts are BoardMaps.h, generated from
// RetroStack's KiCad boards; the screen is Diagnosis's MAP mode
// (screens/diagnosis/BoardMapView.cpp), on the colour panels only
// (HARNESS_BOARD_MAP, config.h).
//
// No Arduino dependency: test/test_board_map fits every board to every
// colour panel and holds the layouts to the fault dictionaries.

#include <stdint.h>
#include <string.h>

#include "./BoardMaps.h"
#include "./Diagnosis.h"
#include "./DisplayBasics.h"
#include "./FaultDictionary.h"
#include "./FlashData.h"
#include "./FlashList.h"
#include "./LedgerText.h"
#include "./PartRef.h"

namespace BoardMap {

enum class Board : uint8_t { MAIN, KEYBOARD, EI, COUNT };

// The map's board of a FaultDictionary::Board, which numbers them its own
// way (comparisons, not a switch).
inline Board boardOf(uint8_t dictionaryBoard) {
  return dictionaryBoard == FaultDictionary::KEYBOARD              ? Board::KEYBOARD
         : dictionaryBoard == FaultDictionary::EXPANSION_INTERFACE ? Board::EI
                                                                   : Board::MAIN;
}

struct Layout {
  uint16_t width;  // in BoardMaps::MM_PER_UNIT
  uint16_t height;
  uint_farptr_t boxes;
  uint8_t count;
  const BoardMaps::Run* runs;  // in flash
  uint8_t runCount;
};

// (Comparisons, not a switch: a switch that maps values is a table in RAM.)
inline Layout layoutOf(Board board) {
  Layout layout;
  if (board == Board::KEYBOARD) {
    layout.width = BoardMaps::KEYBOARD_WIDTH;
    layout.height = BoardMaps::KEYBOARD_HEIGHT;
    layout.boxes = pgm_get_far_address(BoardMaps::KEYBOARD);
    layout.count = BoardMaps::KEYBOARD_COUNT;
    layout.runs = BoardMaps::KEYBOARD_RUNS;
    layout.runCount = BoardMaps::KEYBOARD_RUN_COUNT;
  } else if (board == Board::EI) {
    layout.width = BoardMaps::EI_WIDTH;
    layout.height = BoardMaps::EI_HEIGHT;
    layout.boxes = pgm_get_far_address(BoardMaps::EI);
    layout.count = BoardMaps::EI_COUNT;
    layout.runs = BoardMaps::EI_RUNS;
    layout.runCount = BoardMaps::EI_RUN_COUNT;
  } else {
    layout.width = BoardMaps::MAIN_WIDTH;
    layout.height = BoardMaps::MAIN_HEIGHT;
    layout.boxes = pgm_get_far_address(BoardMaps::MAIN);
    layout.count = BoardMaps::MAIN_COUNT;
    layout.runs = BoardMaps::MAIN_RUNS;
    layout.runCount = BoardMaps::MAIN_RUN_COUNT;
  }
  return layout;
}

// Not inlined: two callers.
__attribute__((noinline)) inline BoardMaps::Box boxAt(const Layout& layout, uint8_t index) {
  BoardMaps::Box box;
  memcpy_PF(&box, layout.boxes + (uint_farptr_t)index * sizeof(BoardMaps::Box), sizeof(box));
  return box;
}

// A part by its reference - its place in the board's runs - or -1.
inline int16_t find(const Layout& layout, const char* ref) {
  char letters[PartRef::LETTERS_SIZE];
  uint16_t number = 0;
  if (!PartRef::split(ref, letters, number)) {
    return -1;
  }
  uint8_t index = 0;
  for (uint8_t r = 0; r < layout.runCount; r++) {
    BoardMaps::Run run;
    memcpy_P(&run, &layout.runs[r], sizeof(run));
    if (strcmp(run.prefix, letters) == 0 && number >= run.first &&
        number < (uint16_t)(run.first + run.count)) {
      return (int16_t)(index + (number - run.first));
    }
    index = (uint8_t)(index + run.count);
  }
  return -1;
}

// ---------------------------------------------------------------------------
// The board on the panel
// ---------------------------------------------------------------------------

// How a board is laid on an area of the panel: as large as fits, centred,
// and turned a quarter where that makes it larger - a board wider than
// high on a panel higher than wide. `scale` is pixels per thousand units.
struct Fit {
  int16_t left;
  int16_t top;
  uint16_t width;  // the board's size on the panel
  uint16_t height;
  uint16_t scale;
  bool turned;  // the board's x runs down the panel, its y right to left
};

// Not inlined: fit() asks it twice.
__attribute__((noinline)) inline uint16_t scaleFor(uint16_t areaWidth, uint16_t areaHeight,
                                                   uint16_t boardWidth, uint16_t boardHeight) {
  const uint32_t across = (uint32_t)areaWidth * 1000 / boardWidth;
  const uint32_t down = (uint32_t)areaHeight * 1000 / boardHeight;
  return (uint16_t)(across < down ? across : down);
}

__attribute__((noinline)) inline Fit fit(int16_t areaLeft, int16_t areaTop, uint16_t areaWidth,
                                         uint16_t areaHeight, const Layout& layout) {
  Fit result;
  const uint16_t flat = scaleFor(areaWidth, areaHeight, layout.width, layout.height);
  const uint16_t turned = scaleFor(areaWidth, areaHeight, layout.height, layout.width);
  result.turned = turned > flat;
  result.scale = result.turned ? turned : flat;
  const uint16_t across = result.turned ? layout.height : layout.width;
  const uint16_t down = result.turned ? layout.width : layout.height;
  result.width = (uint16_t)((uint32_t)across * result.scale / 1000);
  result.height = (uint16_t)((uint32_t)down * result.scale / 1000);
  result.left = (int16_t)(areaLeft + (areaWidth - result.width) / 2);
  result.top = (int16_t)(areaTop + (areaHeight - result.height) / 2);
  return result;
}

// A box of the board on the panel: its corner and size, at least a pixel.
struct Pixels {
  int16_t x;
  int16_t y;
  uint16_t w;
  uint16_t h;
};

inline Pixels place(const Fit& at, const Layout& layout, const BoardMaps::Box& box) {
  uint16_t x0 = box.x0;
  uint16_t y0 = box.y0;
  uint16_t x1 = box.x1;
  uint16_t y1 = box.y1;
  if (at.turned) {
    // A quarter turn clockwise: the board's top edge is the panel's right.
    x0 = (uint16_t)(layout.height - box.y1);
    x1 = (uint16_t)(layout.height - box.y0);
    y0 = box.x0;
    y1 = box.x1;
  }
  Pixels pixels;
  pixels.x = (int16_t)(at.left + (int32_t)x0 * at.scale / 1000);
  pixels.y = (int16_t)(at.top + (int32_t)y0 * at.scale / 1000);
  const int32_t right = at.left + (int32_t)x1 * at.scale / 1000;
  const int32_t bottom = at.top + (int32_t)y1 * at.scale / 1000;
  pixels.w = (uint16_t)(right > pixels.x ? right - pixels.x : 1);
  pixels.h = (uint16_t)(bottom > pixels.y ? bottom - pixels.y : 1);
  return pixels;
}

// ---------------------------------------------------------------------------
// How a part in each state looks
// ---------------------------------------------------------------------------

// In the order of Diagnosis::PartState. RGB565.
const uint16_t BACKGROUND = DisplayBasics::BLACK;
const uint16_t PCB = 0x0300;  // a dark green
const uint16_t WHITE = DisplayBasics::WHITE;

// Each state of a hue its own shape, so that a reader who does not tell
// orange, yellow and green apart tells the states apart all the same.
enum Style : uint8_t {
  FILLED,    // the colour, filled
  OUTLINE,   // the colour, as a frame on the board's green
  FRAMED,    // filled, with a white frame round it
  HALF,      // a frame, its lower half filled
  DIAGONAL,  // filled, crossed by a dark line from its top left
  DOTTED     // a frame with a dot in its middle
};

struct Look {
  uint16_t colour;
  uint8_t style;
};

const Look LOOKS[8] PROGMEM = {
    {DisplayBasics::RED, FRAMED},      // suspect
    {0xFC00, DIAGONAL},                // undecided: orange, crossed
    {DisplayBasics::YELLOW, OUTLINE},  // not tested: a frame
    {DisplayBasics::YELLOW, HALF},     // partly tested: half filled
    {DisplayBasics::GREEN, FILLED},    // tested good
    {DisplayBasics::GREEN, DOTTED},    // seen working: a frame and a dot
    {DisplayBasics::GREEN, DOTTED},    // by eye: a frame and a dot
    {DisplayBasics::GREY, FILLED},     // out of reach
};

inline Look lookOf(uint8_t state) {
  Look look;
  memcpy_P(&look, &LOOKS[state & 7], sizeof(look));
  return look;
}

// A shape needs a box of SHAPE_LEAST pixels each way; a smaller one shows
// the style its shape is drawn on - a frame, or the colour filled.
const uint8_t SHAPE_LEAST = 4;

inline uint8_t styleIn(uint8_t style, uint16_t w, uint16_t h) {
  if (w >= SHAPE_LEAST && h >= SHAPE_LEAST) {
    return style;
  }
  return style == DOTTED                      ? (uint8_t)OUTLINE
         : style == HALF || style == DIAGONAL ? (uint8_t)FILLED
                                              : style;
}

// What a style fills of its box, in place: HALF the lower half, the middle
// row with it where the rows are odd; DOTTED a square of a quarter of the
// box's shorter side, a pixel at least, in its middle; the others all of it
// (OUTLINE draws no fill; FRAMED and DIAGONAL draw over it).
inline void fill(Pixels& box, uint8_t style) {
  if (style == HALF) {
    box.y = (int16_t)(box.y + box.h / 2);
    box.h = (uint16_t)(box.h - box.h / 2);
  } else if (style == DOTTED) {
    uint16_t side = (box.w < box.h ? box.w : box.h) / 4;
    side = side > 0 ? side : 1;
    box.x = (int16_t)(box.x + (box.w - side) / 2);
    box.y = (int16_t)(box.y + (box.h - side) / 2);
    box.w = side;
    box.h = side;
  }
}

// The suspects are numbered 1 to NUMBERED in the order the ledger visits
// them: a digit in the box of each where one fits - 5 by 7 pixels with a
// pixel round it - and the same number before its reference in the
// suspects' line.
const uint8_t NUMBERED = 9;
const uint8_t DIGIT_WIDTH = 5;
const uint8_t DIGIT_HEIGHT = 7;

inline bool digitFits(const Pixels& box) {
  return box.w >= DIGIT_WIDTH + 2 && box.h >= DIGIT_HEIGHT + 2;
}

// The part at a place of the runs, find()'s inverse: its run, and its
// number in it.
inline uint16_t refAt(const Layout& layout, uint8_t index, BoardMaps::Run& run) {
  for (uint8_t r = 0; r < layout.runCount; r++) {
    memcpy_P(&run, &layout.runs[r], sizeof(run));
    if (index < run.count) {
      return (uint16_t)(run.first + index);
    }
    index = (uint8_t)(index - run.count);
  }
  run.prefix[0] = '\0';
  return 0;
}

// The characters of a reference: "Z19" 3.
inline uint8_t refLength(const BoardMaps::Run& run, uint16_t number) {
  return (uint8_t)(strlen(run.prefix) + (number >= 100 ? 3 : number >= 10 ? 2 : 1));
}

// ---------------------------------------------------------------------------
// The texts around the board
// ---------------------------------------------------------------------------
//
// The map takes the whole panel (BoardMapView.cpp, drawMap()): the board's
// name and the buttons in two lines at the top, the board, the legend in as
// many lines as the panel's width needs, and the suspects in the last line.
// Text is size 1, from a pixel in, and never wraps: each text is laid out
// here so that it ends within the panel.

const uint8_t LINE = 10;      // a line of text with its gap
const int16_t TEXT_LEFT = 1;  // where a line starts

// The length of a text in flash.
inline uint8_t flashLength(const char* text) {
  uint8_t length = 0;
  while (pgm_read_byte(text + length) != '\0') {
    length++;
  }
  return length;
}

// The characters a line holds on a panel this wide.
inline uint8_t columnsOf(uint16_t width) {
  const uint16_t columns = (uint16_t)(width - TEXT_LEFT) / DisplayBasics::FONT_WIDTH;
  return columns > 255 ? 255 : (uint8_t)columns;
}

// The boards' names by Board; the interface's is "EI" where a line of this
// many columns has no room for it (conventions 2.1: where a column is too
// narrow).
__attribute__((noinline)) inline const char* boardName(Board board, uint8_t columns) {
  static constexpr char NAMES[] PROGMEM =
      "Main board\0"
      "Keyboard\0"
      "Expansion Interface\0"
      "EI\0";
  static_assert(FlashList::entries(NAMES) == (uint8_t)Board::COUNT + 1, "a name a board, and EI");
  const char* name = FlashList::nth(NAMES, (uint8_t)board);
  return board != Board::EI || flashLength(name) <= columns
             ? name
             : FlashList::nth(NAMES, (uint8_t)Board::COUNT);
}

// The first line: "Map: " and the board's name, written out.
const char TITLE[] PROGMEM = "Map: ";

// The second line, the buttons: with more than one board LEFT and RIGHT
// change it.
const char BUTTONS[] PROGMEM = "M:Back LT/RT:Brd SEL:Link";
const char BUTTONS_ONE_BOARD[] PROGMEM = "M:Back SEL:Link";

// The legend: a swatch in each state's look and its word on the Diagnosis
// page (LedgerText::stateWord()), in that page's order. An entry goes on
// the line of the one before where it ends within the panel, else at the
// start of the next line; the lines are counted before the board is placed.
const Diagnosis::PartState LEGEND[] PROGMEM = {
    Diagnosis::PartState::SUSPECT,      Diagnosis::PartState::UNDECIDED,
    Diagnosis::PartState::TESTED_GOOD,  Diagnosis::PartState::PARTLY_TESTED,
    Diagnosis::PartState::NOT_TESTED,   Diagnosis::PartState::NOT_REACHED,
    Diagnosis::PartState::SEEN_WORKING, Diagnosis::PartState::BY_EYE};
const uint8_t LEGEND_COUNT = sizeof(LEGEND) / sizeof(LEGEND[0]);
static_assert(LEGEND_COUNT == (uint8_t)Diagnosis::PartState::COUNT, "every state in the legend");
const uint8_t SWATCH = 7;                              // a swatch's side
const uint8_t SWATCH_ROOM = SWATCH + 2;                // and the gap before its word
const uint8_t LEGEND_GAP = DisplayBasics::FONT_WIDTH;  // between two entries

inline Diagnosis::PartState legendState(uint8_t entry) {
  return (Diagnosis::PartState)pgm_read_byte(&LEGEND[entry]);
}

inline uint16_t legendWidth(uint8_t entry) {
  return (uint16_t)(SWATCH_ROOM + DisplayBasics::FONT_WIDTH *
                                      flashLength(LedgerText::stateWord(legendState(entry))));
}

// Where an entry of the legend goes on a panel this wide: its left edge,
// and its line from the legend's first.
struct LegendSpot {
  int16_t x;
  uint8_t line;
};

inline LegendSpot legendSpot(uint16_t width, uint8_t entry) {
  LegendSpot spot = {TEXT_LEFT, 0};
  for (uint8_t i = 0;; i++) {
    const uint16_t room = legendWidth(i);
    if (spot.x != TEXT_LEFT && (uint16_t)spot.x + room > width) {
      spot.x = TEXT_LEFT;
      spot.line++;
    }
    if (i == entry) {
      return spot;
    }
    spot.x = (int16_t)(spot.x + room + LEGEND_GAP);
  }
}

inline uint8_t legendLines(uint16_t width) {
  return (uint8_t)(legendSpot(width, LEGEND_COUNT - 1).line + 1);
}

// The legend's top, under the board: the legend's lines and the suspects'
// above the bottom of the panel.
inline int16_t legendTop(uint16_t width, uint16_t height) {
  return (int16_t)(height - (legendLines(width) + 1) * LINE);
}

// The area the board is fitted to (fit()): the panel less a pixel each side,
// the two lines at the top, and below a pixel and the legend.
struct Area {
  int16_t left;
  int16_t top;
  uint16_t width;
  uint16_t height;
};

inline Area boardArea(uint16_t width, uint16_t height) {
  Area area;
  area.left = 1;
  area.top = (int16_t)(2 * LINE);
  area.width = (uint16_t)(width - 2);
  area.height = (uint16_t)(legendTop(width, height) - 2 * LINE - 1);
  return area;
}

// The suspects' line: "Suspects: 1 Z19 2 Z33 3 Z34 +1", the references as
// many as fit, numbered where a digit is drawn on the board, the count of
// the others last. A board has fewer than 100 parts.
const char SUSPECTS[] PROGMEM = "Suspects: ";
const uint8_t MORE_ROOM = 4;  // " +NN"
static_assert(BoardMaps::MAIN_COUNT < 100 && BoardMaps::KEYBOARD_COUNT < 100 &&
                  BoardMaps::EI_COUNT < 100,
              "the count of the suspects not named has two digits at most");

// The characters the references take at most on a panel this wide, their
// numbers and spaces included.
inline uint8_t suspectsRoom(uint16_t width) {
  const uint8_t columns = columnsOf(width);
  const uint8_t used = (uint8_t)(sizeof(SUSPECTS) - 1 + MORE_ROOM);
  return columns > used ? (uint8_t)(columns - used) : 0;
}

// The suspects' line after "Suspects: ", written to `out` - the panel, or a
// host test's text: of `suspects`, the numbered ones at `places` as many as
// end within a panel this wide (suspectsRoom()) - "1 Z19" where a digit
// marks them on the board, "Z19" where none does - and " +N" for the rest.
template <class Out>
void writeSuspects(Out& out, const Layout& layout, const uint8_t* places, uint8_t suspects,
                   bool numbered, uint16_t width) {
  const uint8_t count = suspects < NUMBERED ? suspects : NUMBERED;
  const uint8_t room = suspectsRoom(width);
  uint8_t named = 0;
  for (uint8_t used = 0; named < count; named++) {
    BoardMaps::Run run;
    const uint16_t number = refAt(layout, places[named], run);
    used = (uint8_t)(used + (named != 0 ? 1 : 0) + (numbered ? 2 : 0) + refLength(run, number));
    if (used > room) {
      break;
    }
    if (named != 0) {
      out.print(' ');
    }
    if (numbered) {
      out.print((char)('1' + named));
      out.print(' ');
    }
    out.print(run.prefix);
    out.print(number);
  }
  if (named < suspects) {
    out.print(' ');
    out.print('+');
    out.print((uint16_t)(suspects - named));
  }
}

}  // namespace BoardMap

#endif  // BOARD_MAP_H
