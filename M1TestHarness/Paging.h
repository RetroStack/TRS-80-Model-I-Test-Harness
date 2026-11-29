#ifndef PAGING_H
#define PAGING_H

// Changing pages on the library's console without its paging wait getting
// in the way.
//
// The console (ConsoleScreen of the TRS-80 Model I library) notes, on the
// newline that fills a page, that it waits; the wait itself runs at the
// next character written. Two things there do not hold up:
//
// - In PAGING_AUTO_CLEAR that wait has no way out: a screen that fills a
//   page exactly and then switches to auto-clear never returns from its
//   next print. Bus Check's intro on a 128x64 panel is such a page.
// - cls() leaves the note as it is: a new page after a page filled exactly
//   waits for a button before its first character.
//
// continuePaging() clears the page and the note together; both helpers go
// through it where the console waits. The library is not changed (TODO.md,
// "For the library").
//
// No Arduino dependency: test/test_paging. ConsoleStyle.h hands the
// library's console and its PAGING_AUTO_CLEAR in.

namespace Paging {

// Switches to auto-clear: a page waiting to be continued is cleared first.
// Console needs isWaitingForPaging(), continuePaging() and
// setPagingMode(Mode).
template <typename Console, typename Mode>
inline void autoClear(Console& console, Mode autoClearMode) {
  if (console.isWaitingForPaging()) {
    console.continuePaging();
  }
  console.setPagingMode(autoClearMode);
}

// The rows a full page leaves free under its last line: `top` from the top
// of the console's area, and `count` of them. The console's page is full
// once the next line would reach its height (ConsoleScreen.cpp), so it
// holds ceil(height / lineHeight) - 1 lines. False for an area of no height.
// On a panel 128 pixels high or lower the library draws its "press a
// button" prompt in a footer of no height: the harness puts three dots in
// these rows instead (PageWaitCue.h).
inline bool spareRows(uint16_t contentHeight, uint8_t lineHeight, uint16_t& top, uint16_t& count) {
  if (contentHeight == 0 || lineHeight == 0) {
    return false;
  }
  const uint16_t lines = (uint16_t)((contentHeight + lineHeight - 1) / lineHeight - 1);
  top = (uint16_t)(lines * lineHeight);
  count = (uint16_t)(contentHeight - top);
  return true;
}

// Starts a new page: cleared, and nothing left waiting from the page
// before. Console needs isWaitingForPaging(), continuePaging() and cls().
template <typename Console>
inline void newPage(Console& console) {
  if (console.isWaitingForPaging()) {
    console.continuePaging();
  } else {
    console.cls();
  }
}

}  // namespace Paging

#endif  // PAGING_H
