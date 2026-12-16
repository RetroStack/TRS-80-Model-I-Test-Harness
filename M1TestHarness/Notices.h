#ifndef NOTICES_H
#define NOTICES_H

// A screen's short notices - "Rev A: press again", "Keys read closed" - and
// where they reach the operator: in a notification, which the library draws
// for a few seconds in the footer's place, or on a panel without a footer
// (128 pixels high or lower) in a band over the content's last line; or in a
// line the screen prints itself. Texts.h sends them (notifyOnEveryPanel(),
// notifyIfShown()).
//
// No Arduino dependency: test/test_notices holds it to every panel the
// firmware is built for (test/support/Panels.h).

#include <stddef.h>
#include <stdint.h>

namespace Notices {

// What a screen shows where a notification's band lies on a panel without a
// footer.
enum class Under : uint8_t {
  // A menu's last row, the keyboard tester's keys, the oscilloscope's bar or
  // plot: drawn again when the band goes, and nothing is lost under it.
  REDRAWN,
  // A console's last line, the Screen Mirror's picture: the band would hide
  // text. There the screen says the notice in a line of its own: EI Writes'
  // "RIGHT again: start", the boot screens' "Next screen in 5 s", About's
  // "Report sent.".
  TEXT,
};

// Whether a notice goes out as a notification: over what is drawn again on
// every panel, over text only where the panel has a footer to draw it in.
constexpr bool notifies(Under under, bool smallPanel) {
  return under == Under::REDRAWN || !smallPanel;
}

}  // namespace Notices

// What a notification shows whole: 19 characters on a 240-pixel panel, the
// narrowest with a footer (text size 2, 12 pixels to the character), and 20
// on a 128-pixel one (size 1). The library cuts a longer text to its room
// and "...".
const uint8_t NOTIFICATION_CHARS = 19;
// Whether a text fits one, by its sizeof - its end included:
// static_assert(fitsNotification(sizeof(NOTICE)), "...").
constexpr bool fitsNotification(size_t sizeWithEnd) {
  return sizeWithEnd <= NOTIFICATION_CHARS + 1u;
}

#endif  // NOTICES_H
