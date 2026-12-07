#include "./BoardMapView.h"

#if HARNESS_BOARD_MAP

#include <M1Shield.h>
#include <string.h>

#include "../../BoardMap.h"
#include "../../ConsoleStyle.h"
#include "../../FaultDictionary.h"
#include "../../Ledger.h"
#include "../../LedgerMap.h"
#include "../../QrCode.h"
#include "../../QrPicture.h"
#include "../common/QrDraw.h"

namespace {

const uint8_t LINE = 10;  // a line of text, size 1, with its gap
const uint8_t SUSPECTS_TEXT = 40;

// The map's names of the boards, by FaultDictionary::Board.
const __FlashStringHelper* boardName(uint8_t board) {
  return board == FaultDictionary::KEYBOARD              ? F("Keyboard")
         : board == FaultDictionary::EXPANSION_INTERFACE ? F("Expansion Interface")
                                                         : F("Main board");
}

BoardMap::Board mapBoardOf(uint8_t board) {
  return board == FaultDictionary::KEYBOARD              ? BoardMap::Board::KEYBOARD
         : board == FaultDictionary::EXPANSION_INTERFACE ? BoardMap::Board::EI
                                                         : BoardMap::Board::MAIN;
}

uint16_t colour(uint16_t rgb565) {
  return M1Shield.convertColor(rgb565);
}

// What drawing a board needs while the ledger visits its parts.
struct Drawing {
  BoardMap::Layout layout;
  BoardMap::Fit fit;
  char suspects[SUSPECTS_TEXT];
  uint8_t named;
  uint8_t more;
};

void drawPart(const char* ref, uint8_t state, void* context) {
  Drawing& drawing = *(Drawing*)context;
  const int16_t index = BoardMap::find(drawing.layout, ref);
  if (index < 0) {
    return;
  }
  const BoardMap::Pixels p =
      BoardMap::place(drawing.fit, drawing.layout, BoardMap::boxAt(drawing.layout, (uint8_t)index));
  const BoardMap::Look look = BoardMap::lookOf(state);
  Adafruit_GFX& gfx = M1Shield.getGFX();
  if (look.style == BoardMap::OUTLINE) {
    gfx.drawRect(p.x, p.y, (int16_t)p.w, (int16_t)p.h, colour(look.colour));
  } else {
    gfx.fillRect(p.x, p.y, (int16_t)p.w, (int16_t)p.h, colour(look.colour));
    if (look.style == BoardMap::FRAMED) {
      gfx.drawRect(p.x, p.y, (int16_t)p.w, (int16_t)p.h, colour(BoardMap::WHITE));
    }
  }
  if (state == (uint8_t)Diagnosis::PartState::SUSPECT) {
    const uint8_t used = (uint8_t)strlen(drawing.suspects);
    if (used + strlen(ref) + 2 < sizeof(drawing.suspects) - 4) {
      if (used != 0) {
        drawing.suspects[used] = ' ';
        drawing.suspects[used + 1] = '\0';
      }
      strcat(drawing.suspects, ref);
      drawing.named++;
    } else {
      drawing.more++;
    }
  }
}

// One entry of the legend: a swatch in the state's look, and its word.
int16_t legendEntry(int16_t x, int16_t y, uint8_t state, const __FlashStringHelper* word) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const BoardMap::Look look = BoardMap::lookOf(state);
  gfx.fillRect(x, y, 7, 7, colour(BoardMap::PCB));
  if (look.style == BoardMap::OUTLINE) {
    gfx.drawRect(x, y, 7, 7, colour(look.colour));
  } else {
    gfx.fillRect(x, y, 7, 7, colour(look.colour));
    if (look.style == BoardMap::FRAMED) {
      gfx.drawRect(x, y, 7, 7, colour(BoardMap::WHITE));
    }
  }
  gfx.setCursor((int16_t)(x + 9), y);
  gfx.setTextColor(colour(Ink::TEXT));
  gfx.print(word);
  return (int16_t)(gfx.getCursorX() + 6);
}

// The states' looks along the bottom, in two lines where one is too narrow.
void drawLegend(int16_t top) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const bool wide = gfx.width() >= 400;
  int16_t x = 1;
  x = legendEntry(x, top, (uint8_t)Diagnosis::PartState::SUSPECT, F("Suspect"));
  x = legendEntry(x, top, (uint8_t)Diagnosis::PartState::UNDECIDED, F("Undecided"));
  x = legendEntry(x, top, (uint8_t)Diagnosis::PartState::PARTLY_TESTED, F("Partly"));
  x = legendEntry(x, top, (uint8_t)Diagnosis::PartState::NOT_TESTED, F("Untested"));
  if (!wide) {
    x = 1;
    top = (int16_t)(top + LINE);
  }
  x = legendEntry(x, top, (uint8_t)Diagnosis::PartState::TESTED_GOOD, F("Good"));
  x = legendEntry(x, top, (uint8_t)Diagnosis::PartState::SEEN_WORKING, F("Seen"));
  legendEntry(x, top, (uint8_t)Diagnosis::PartState::NOT_REACHED, F("Out of reach"));
}

}  // namespace

namespace BoardMapView {

uint8_t boardCount() {
  const uint8_t boards = Ledger::mapBoards();
  uint8_t count = 0;
  for (uint8_t board = 0; board < FaultDictionary::BOARD_COUNT; board++) {
    count = (uint8_t)(count + ((boards >> board) & 1));
  }
  return count;
}

uint8_t boardAt(uint8_t n) {
  const uint8_t boards = Ledger::mapBoards();
  for (uint8_t board = 0; board < FaultDictionary::BOARD_COUNT; board++) {
    if ((boards >> board) & 1) {
      if (n == 0) {
        return board;
      }
      n--;
    }
  }
  return FaultDictionary::MAIN_BOARD;
}

__attribute__((noinline)) void drawMap(uint8_t n) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const uint8_t board = boardAt(n);
  gfx.fillScreen(colour(BoardMap::BACKGROUND));
  gfx.setTextSize(1);
  gfx.setTextWrap(false);
  gfx.setTextColor(colour(Ink::TEXT));
  gfx.setCursor(1, 1);
  gfx.print(F("Reading the ledger..."));
  M1Shield.display();

  const bool wide = gfx.width() >= 400;
  const int16_t legendLines = wide ? 1 : 2;
  const int16_t bottom = (int16_t)(gfx.height() - (legendLines + 1) * LINE);
  Drawing drawing;
  drawing.layout = BoardMap::layoutOf(mapBoardOf(board));
  drawing.fit = BoardMap::fit(1, (int16_t)(2 * LINE), (uint16_t)(gfx.width() - 2),
                              (uint16_t)(bottom - 2 * LINE - 1), drawing.layout);
  drawing.suspects[0] = '\0';
  drawing.named = 0;
  drawing.more = 0;

  gfx.fillRect(0, 0, gfx.width(), (int16_t)(2 * LINE), colour(BoardMap::BACKGROUND));
  gfx.setCursor(1, 1);
  gfx.setTextColor(colour(Ink::STEP));
  gfx.print(F("Map: "));
  gfx.print(boardName(board));
  gfx.setCursor(1, (int16_t)(1 + LINE));
  gfx.setTextColor(colour(Ink::TEXT));
  gfx.print(boardCount() > 1 ? F("L/R:Board SEL:Link M:Back") : F("SEL:Link M:Back"));
  gfx.fillRect(drawing.fit.left, drawing.fit.top, (int16_t)drawing.fit.width,
               (int16_t)drawing.fit.height, colour(BoardMap::PCB));
  Ledger::visitBoard(board, drawPart, &drawing);

  drawLegend(bottom);
  gfx.setCursor(1, (int16_t)(bottom + legendLines * LINE));
  gfx.setTextColor(colour(drawing.named != 0 ? Ink::FAIL : Ink::TEXT));
  if (drawing.named == 0) {
    gfx.print(F("No suspect"));
  } else {
    gfx.print(F("Suspects: "));
    gfx.print(drawing.suspects);
    if (drawing.more != 0) {
      gfx.print(F(" +"));
      gfx.print(drawing.more);
    }
  }
  M1Shield.display();
}

bool drawLink(uint8_t n) {
  const uint8_t board = boardAt(n);
  char link[Ledger::MAP_LINK_SIZE];
  if (!Ledger::mapLinkOf(board, link, sizeof(link))) {
    return false;
  }
  QrCode::Matrix matrix;
  if (!QrCode::encode(link, (uint16_t)strlen(link), matrix)) {
    return false;
  }
  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.fillScreen(colour(BoardMap::BACKGROUND));
  const uint16_t width = (uint16_t)gfx.width();
  const uint16_t height = (uint16_t)gfx.height();
  const uint8_t module = QrPicture::moduleFor(width, height, matrix.size);
  const int16_t side = (int16_t)((matrix.size + 2 * QrPicture::QUIET) * module);
  const bool besides = width >= height;
  const int16_t x = besides ? 0 : (int16_t)((width - side) / 2);
  const int16_t y = besides ? (int16_t)((height - side) / 2) : 0;
  drawQrCode(matrix.bits, false, matrix.size, x, y, module);
  // The board and the site where there is room: beside the code on a wide
  // panel, under it on a tall one.
  const int16_t textX = besides ? (int16_t)(side + 4) : 2;
  const int16_t textY = besides ? 2 : (int16_t)(side + 4);
  if ((besides && (int16_t)width - side >= 60) || (!besides && (int16_t)height - side >= 30)) {
    gfx.setTextSize(1);
    gfx.setTextWrap(false);
    gfx.setTextColor(colour(Ink::STEP));
    gfx.setCursor(textX, textY);
    gfx.print(boardName(board));
    gfx.setTextColor(colour(Ink::TEXT));
    gfx.setCursor(textX, (int16_t)(textY + LINE));
    gfx.print(F("retrostack.github.io/h"));
    gfx.setCursor(textX, (int16_t)(textY + 2 * LINE));
    gfx.print(F("Any key: back"));
  }
  M1Shield.display();
  return true;
}

}  // namespace BoardMapView

#endif  // HARNESS_BOARD_MAP
