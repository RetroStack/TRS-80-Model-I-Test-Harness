#include "./AutoForward.h"

#include <ConsoleScreen.h>

#include "./Texts.h"

namespace {

// A notification (Texts.h). The text names the duration, so the two are tied
// here.
const char AUTO_FORWARD_NOTICE[] PROGMEM = "Next screen in 5 s";
static_assert(fitsNotification(sizeof(AUTO_FORWARD_NOTICE)), "a notification fits");
static_assert(BOOT_AUTO_FORWARD_MS == 5000, "the auto-forward notice says 5 seconds");

}  // namespace

void announceAutoForward(ConsoleScreen& console) {
  const __FlashStringHelper* notice = (const __FlashStringHelper*)AUTO_FORWARD_NOTICE;
  if (console.isSmallDisplay()) {
    console.println(notice);
  } else {
    console.notifyF(notice, BOOT_AUTO_FORWARD_MS);
  }
}
