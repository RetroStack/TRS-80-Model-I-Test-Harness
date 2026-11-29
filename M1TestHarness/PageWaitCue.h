#ifndef PAGE_WAIT_CUE_H
#define PAGE_WAIT_CUE_H

// A full page that waits for a button, shown on a panel 128 pixels high or
// lower. There the library draws its "press a button" prompt in a footer of
// no height, so a page of Help, of the ledger or of a summary stopped after
// six lines on a 128x64 panel and looked finished, or hung (TODO.md, "For
// the library").

#include <ConsoleScreen.h>
#include <M1Shield.h>

#include "./ConsoleStyle.h"
#include "./Paging.h"

// Three dots at the right of the rows a full page leaves under its last
// line (Paging::spareRows), while the console waits; the next page clears
// them. For text size 1, the size every console of the harness pages in.
inline void showPageWait(ConsoleScreen& console, uint16_t contentTop, uint16_t contentHeight) {
  uint16_t top;
  uint16_t count;
  if (!console.isWaitingForPaging() || !console.isSmallDisplay() ||
      !Paging::spareRows(contentHeight, 8, top, count)) {
    return;
  }
  const uint8_t size = count >= 2 ? 2 : 1;
  const int16_t y = (int16_t)(contentTop + top + (count - size) / 2);
  const int16_t right = (int16_t)(M1Shield.getScreenWidth() - 2 - size);
  Adafruit_GFX& gfx = M1Shield.getGFX();
  for (uint8_t dot = 0; dot < 3; dot++) {
    gfx.fillRect((int16_t)(right - dot * 2 * size), y, size, size, Ink::device(Ink::PROMPT));
  }
  M1Shield.display();
}

// In the public part of each console that can fill a page: its writes, in
// which the library's paging wait runs, draw the dots first. Written into
// each class, and not as a base class between ConsoleScreen and them: that
// class's table of virtual functions would take 54 bytes of static RAM,
// which the OLED images do not have (scripts/size_check.sh).
#define PAGE_WAIT_CUE                                           \
  using ConsoleScreen::write;                                   \
  size_t write(uint8_t c) override {                            \
    showPageWait(*this, _getContentTop(), _getContentHeight()); \
    return ConsoleScreen::write(c);                             \
  }                                                             \
  size_t write(const uint8_t* buffer, size_t size) override {   \
    showPageWait(*this, _getContentTop(), _getContentHeight()); \
    return ConsoleScreen::write(buffer, size);                  \
  }

#endif  // PAGE_WAIT_CUE_H
