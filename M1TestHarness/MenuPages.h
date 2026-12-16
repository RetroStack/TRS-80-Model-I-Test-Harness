#ifndef MENU_PAGES_H
#define MENU_PAGES_H

// A menu's pages on the panels 128 pixels high or lower, as the library's
// MenuScreen lays them out: rows of 10 pixels in its content area (its
// ROW_SMALL_HEIGHT). A menu longer than a page says in its title which page
// is shown, as the oscilloscope does: "Main Menu 2/3" (showMenuPage(),
// Texts.h). The library's own count, the row "7/15" at the right of the
// header, is not shown there (pagedListPosition(), Texts.h): one counter,
// never two.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): test/test_menu_pages runs it.

#include <stdint.h>
#include <string.h>

#include "./FlashData.h"

namespace MenuPages {

const uint8_t SMALL_ROW_HEIGHT = 10;
// 20 characters: the header line of a 128-pixel panel, the narrowest small
// one, at text size 1 without the library's count beside the title.
const uint8_t TITLE_SIZE = 21;

// The counter a menu's header shows where the menu runs over a page: on a
// small panel the page, in the title; on the others the library's row.
inline bool titleSaysPage(bool smallPanel) {
  return smallPanel;
}
inline bool showsRowPosition(bool smallPanel) {
  return !smallPanel;
}

inline uint8_t rowsPerPage(uint16_t contentHeight) {
  const uint16_t rows = contentHeight / SMALL_ROW_HEIGHT;
  return rows == 0 ? 1 : (rows > 255 ? 255 : (uint8_t)rows);
}

inline uint8_t pageCount(uint8_t rows, uint8_t perPage) {
  return (uint8_t)((rows + perPage - 1) / perPage);
}

// `name` (in flash), and the page of the pages after it - "Main Menu 2/3" -
// when there is more than one. A name too long for the title is cut, never
// the page. One digit each: with five rows a page the longest menu, fifteen
// rows, has three.
inline void titleOf(char* out, const char* name, uint8_t page, uint8_t pages) {
  // A byte at a time and not strncpy_P: GCC takes a cut made on purpose for
  // a mistake (-Wstringop-truncation). Room is left for " 9/9".
  uint8_t used = 0;
  while (used < TITLE_SIZE - 5) {
    const char c = (char)pgm_read_byte(name + used);
    if (c == '\0') {
      break;
    }
    out[used++] = c;
  }
  out[used] = '\0';
  if (pages < 2) {
    return;
  }
  char* at = out + strlen(out);
  at[0] = ' ';
  at[1] = (char)('0' + (page + 1) % 10);
  at[2] = '/';
  at[3] = (char)('0' + pages % 10);
  at[4] = '\0';
}

}  // namespace MenuPages

#endif  // MENU_PAGES_H
