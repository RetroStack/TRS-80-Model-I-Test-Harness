#ifndef PAGING_H
#define PAGING_H

// Changing pages on the library's console: the one spelling the screens use
// (check.sh rule 18).
//
// The console (ConsoleScreen of the TRS-80 Model I library, 2.2.1) keeps a
// full page on the screen until a character needs room; then, in a mode
// that waits, it shows its prompt and write() holds its caller until the
// page is turned - by a button or the timeout - so no page is left waiting
// once a print has returned. cls() turns a waiting page, and switching to
// PAGING_AUTO_CLEAR turns it as well. Up to library 1.4.0 neither did: a
// page filled exactly then hung in auto-clear, or waited again after cls(),
// and these helpers went through continuePaging() for it (TODO.md, "For the
// library").
//
// No Arduino dependency: test/test_paging. ConsoleStyle.h hands the
// library's console and its PAGING_AUTO_CLEAR in.

#include <stdint.h>

#include "./DisplayBasics.h"

namespace Paging {

// The rows of a line of text size 1, the size every console pages in on the
// panels 128 pixels high or lower, and the band the library's prompt takes
// from the bottom of the content area where there is no footer
// (TEXT_SIZE_1_HALF_HEIGHT * 2 + 4, ContentScreen::_getOverlayHeight()).
const uint8_t LINE_HEIGHT = DisplayBasics::FONT_HEIGHT;
const uint16_t PROMPT_BAND = 10;

// The lines a page of the console holds, as ConsoleScreen::_updateLayout()
// and _getPageLines() count them: without a footer a page that can wait
// ends above the prompt's band, and one in auto-clear has the whole area. A
// 128x64 panel's 52 rows hold five lines, six in auto-clear; a fresh page
// takes its first line whatever its height. A layout that is one page on
// the small panels fits these.
constexpr uint16_t pageLines(uint16_t contentHeight, uint16_t footerHeight, bool autoClear) {
  return (!autoClear && footerHeight == 0)
             ? (contentHeight > PROMPT_BAND + LINE_HEIGHT - 1
                    ? (uint16_t)((contentHeight - PROMPT_BAND) / LINE_HEIGHT)
                    : (uint16_t)1)
             : (contentHeight >= LINE_HEIGHT ? (uint16_t)(contentHeight / LINE_HEIGHT)
                                             : (uint16_t)1);
}

// Switches to auto-clear. Console needs setPagingMode(Mode).
template <typename Console, typename Mode>
inline void autoClear(Console& console, Mode autoClearMode) {
  console.setPagingMode(autoClearMode);
}

// Starts a new page: cleared, and nothing left waiting from the page
// before. Console needs cls().
template <typename Console>
inline void newPage(Console& console) {
  console.cls();
}

}  // namespace Paging

#endif  // PAGING_H
