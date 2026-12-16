#include "./AutoForward.h"

#include <ConsoleScreen.h>
#include <M1Shield.h>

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

void autoForwardIfDue(OneShotTimer& timer, ConsoleScreen& screen, ActionTaken button) {
  if (!timer.isArmed()) {
    return;  // the bar is the screen's
  }
  // Drawn when it has moved 5% or gone back to empty: the countdown's first
  // pass empties the bar of the run before it.
  const uint8_t percent = timer.percent(millis());
  const uint8_t shown = screen.getProgressValue();
  if (percent < shown || percent >= shown + 5) {
    screen.setProgressValue(percent);
  }
  if (percent < 100) {
    return;
  }
  // Due: once. The four screens always lead on from where it is armed, and
  // the next one draws its own bar.
  timer.cancel();
  Screen* next = screen.actionTaken(button, 0, 0);
  if (next != nullptr) {
    M1Shield.setScreen(next);
  }
}
