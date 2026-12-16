#include "./BoardMapView.h"

#if HARNESS_BOARD_MAP

#include <M1Shield.h>
#include <string.h>

#include "../../BoardMap.h"
#include "../../ConsoleStyle.h"
#include "../../FaultDictionary.h"
#include "../../Ledger.h"
#include "../../LedgerMap.h"
#include "../../LedgerText.h"
#include "../../QrCode.h"
#include "../../QrPicture.h"
#include "../common/QrDraw.h"

namespace BoardMapView {

// The helpers, in a namespace of their own: the Arduino IDE builds every
// screen source as one translation unit (docs/constraints.md, section 11).
namespace {

using BoardMap::LINE;
using BoardMap::TEXT_LEFT;

const uint8_t SUSPECTS_TEXT = 40;

uint16_t colour(uint16_t rgb565) {
  return M1Shield.convertColor(rgb565);
}

// A text in flash at the start of a line, and the line under it.
int16_t printLine(Adafruit_GFX& gfx, int16_t x, int16_t y, const char* text) {
  gfx.setCursor(x, y);
  gfx.print((const __FlashStringHelper*)text);
  return (int16_t)(y + LINE);
}

// A part's look in a box: its outline, or the box filled, with a white frame
// when FRAMED. The map and its legend draw it alike.
void drawLook(Adafruit_GFX& gfx, int16_t x, int16_t y, int16_t w, int16_t h, BoardMap::Look look) {
  if (look.style == BoardMap::OUTLINE) {
    gfx.drawRect(x, y, w, h, colour(look.colour));
    return;
  }
  gfx.fillRect(x, y, w, h, colour(look.colour));
  if (look.style == BoardMap::FRAMED) {
    gfx.drawRect(x, y, w, h, colour(BoardMap::WHITE));
  }
}

// What drawing a board needs while the ledger visits its parts.
struct Drawing {
  BoardMap::Layout layout;
  BoardMap::Fit fit;
  char suspects[SUSPECTS_TEXT];
  uint8_t room;  // the characters of the suspects' line the references take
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
  drawLook(M1Shield.getGFX(), p.x, p.y, (int16_t)p.w, (int16_t)p.h, BoardMap::lookOf(state));
  if (state == (uint8_t)Diagnosis::PartState::SUSPECT) {
    const uint8_t used = (uint8_t)strlen(drawing.suspects);
    if (used + (used != 0 ? 1 : 0) + strlen(ref) <= drawing.room) {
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

// The states' looks along the bottom, each with its word, in as many lines
// as the panel's width needs (BoardMap::legendSpot()).
void drawLegend(int16_t top) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.setTextColor(colour(Ink::TEXT));
  for (uint8_t entry = 0; entry < BoardMap::LEGEND_COUNT; entry++) {
    const Diagnosis::PartState state = BoardMap::legendState(entry);
    const BoardMap::LegendSpot spot = BoardMap::legendSpot((uint16_t)gfx.width(), entry);
    const int16_t y = (int16_t)(top + spot.line * LINE);
    gfx.fillRect(spot.x, y, BoardMap::SWATCH, BoardMap::SWATCH, colour(BoardMap::PCB));
    drawLook(gfx, spot.x, y, BoardMap::SWATCH, BoardMap::SWATCH, BoardMap::lookOf((uint8_t)state));
    printLine(gfx, (int16_t)(spot.x + BoardMap::SWATCH_ROOM), y, LedgerText::stateWord(state));
  }
}

}  // namespace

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
  const uint16_t width = (uint16_t)gfx.width();
  gfx.fillScreen(colour(BoardMap::BACKGROUND));
  gfx.setTextSize(1);
  gfx.setTextWrap(false);
  gfx.setTextColor(colour(Ink::TEXT));
  gfx.setCursor(TEXT_LEFT, 1);
  gfx.print(F("Reading the ledger..."));
  M1Shield.display();

  const int16_t bottom = BoardMap::legendTop(width, (uint16_t)gfx.height());
  const BoardMap::Area area = BoardMap::boardArea(width, (uint16_t)gfx.height());
  Drawing drawing;
  drawing.layout = BoardMap::layoutOf(BoardMap::boardOf(board));
  drawing.fit = BoardMap::fit(area.left, area.top, area.width, area.height, drawing.layout);
  drawing.suspects[0] = '\0';
  const uint8_t room = BoardMap::suspectsRoom(width);
  drawing.room = room < SUSPECTS_TEXT - 1 ? room : (uint8_t)(SUSPECTS_TEXT - 1);
  drawing.named = 0;
  drawing.more = 0;

  gfx.fillRect(0, 0, (int16_t)width, area.top, colour(BoardMap::BACKGROUND));
  gfx.setCursor(TEXT_LEFT, 1);
  gfx.setTextColor(colour(Ink::STEP));
  gfx.print((const __FlashStringHelper*)BoardMap::TITLE);
  gfx.print((const __FlashStringHelper*)BoardMap::boardName(BoardMap::boardOf(board), 255));
  gfx.setTextColor(colour(Ink::TEXT));
  printLine(gfx, TEXT_LEFT, (int16_t)(1 + LINE),
            boardCount() > 1 ? BoardMap::BUTTONS : BoardMap::BUTTONS_ONE_BOARD);
  gfx.fillRect(drawing.fit.left, drawing.fit.top, (int16_t)drawing.fit.width,
               (int16_t)drawing.fit.height, colour(BoardMap::PCB));
  Ledger::visitBoard(board, drawPart, &drawing);

  drawLegend(bottom);
  gfx.setCursor(TEXT_LEFT, (int16_t)(gfx.height() - LINE));
  gfx.setTextColor(colour(drawing.named != 0 ? Ink::FAIL : Ink::TEXT));
  if (drawing.named == 0) {
    gfx.print(F("No suspect"));
  } else {
    gfx.print((const __FlashStringHelper*)BoardMap::SUSPECTS);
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
  const QrPicture::LinkLayout layout =
      QrPicture::linkLayout((uint16_t)gfx.width(), (uint16_t)gfx.height(), matrix.size);
  QrDraw::code(matrix.bits, false, matrix.size, layout.codeX, layout.codeY, layout.module);
  // The board, the site and the way back where there is room
  // (QrPicture::linkLayout()).
  gfx.setTextSize(1);
  gfx.setTextWrap(false);
  uint8_t first = 0;
  const uint8_t lines = QrPicture::linkLines(layout.text, first);
  for (uint8_t i = 0; i < lines; i++) {
    const char* text = (const char*)pgm_read_ptr(&QrPicture::LINK_LINES[first + i]);
    gfx.setTextColor(colour(text == nullptr ? Ink::STEP : Ink::TEXT));
    printLine(
        gfx, layout.textX, (int16_t)(layout.textY + i * LINE),
        text != nullptr ? text : BoardMap::boardName(BoardMap::boardOf(board), layout.columns));
  }
  M1Shield.display();
  return true;
}

}  // namespace BoardMapView

#endif  // HARNESS_BOARD_MAP
