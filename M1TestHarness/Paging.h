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

namespace Paging {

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
