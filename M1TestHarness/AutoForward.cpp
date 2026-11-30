#include "./AutoForward.h"

#include <ConsoleScreen.h>

// The text names the duration, so the two are tied here.
static_assert(BOOT_AUTO_FORWARD_MS == 5000, "the auto-forward notice says 5 seconds");
void announceAutoForward(ConsoleScreen& console) {
  // 18 characters: a notification is 12 pixels to the character, and a
  // 240-pixel panel shows 19 of them.
  const __FlashStringHelper* notice = F("Next screen in 5 s");
  if (console.isSmallDisplay()) {
    console.println(notice);
  } else {
    console.notifyF(notice, BOOT_AUTO_FORWARD_MS);
  }
}
