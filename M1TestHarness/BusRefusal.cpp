#include "./BusRefusal.h"

#include <ConsoleScreen.h>
#include <MenuScreen.h>

#include "./BusScope.h"
#include "./ConsoleStyle.h"
#include "./StatusLed.h"
#include "./Texts.h"
#include "./globals.h"

namespace {

// Each a notification (Texts.h).
const char BUS_REFUSED[] PROGMEM = "Bus not available";
const char BUS_REFUSED_OUTWARD[] PROGMEM = "No bus: EI outward";
const char BUS_REFUSED_WAIT[] PROGMEM = "No bus: WAIT* LOW";
static_assert(fitsNotification(sizeof(BUS_REFUSED)) &&
                  fitsNotification(sizeof(BUS_REFUSED_OUTWARD)) &&
                  fitsNotification(sizeof(BUS_REFUSED_WAIT)),
              "a refusal fits a notification");

}  // namespace

const __FlashStringHelper* busRefusedText() {
  return (const __FlashStringHelper*)(Globals.getTarget() == Target::Kind::PASS_THROUGH
                                          ? BUS_REFUSED_OUTWARD
                                      : busRefusedForWait() ? BUS_REFUSED_WAIT
                                                            : BUS_REFUSED);
}

const __FlashStringHelper* busRefusedRowValue() {
  return F("No bus");
}

void printBusRefused(ConsoleScreen& screen) {
  setInk(screen, Ink::FAIL);
  screen.println(busRefusedText());
  const bool outward = Globals.getTarget() == Target::Kind::PASS_THROUGH;
  if (screen.isSmallDisplay()) {
    // One line of 21 characters, so that a page of five holds the refusal,
    // the line above it and the way back (Paging::pageLines()).
    printLineIn(screen, Ink::TEXT, outward ? TX("Run Target again.") : TX("Bus Check says why."));
    return;
  }
  printWrappedIn(screen, Ink::TEXT,
                 outward ? TX("Target is EI outward: move the cable, then run Target.")
                 : busRefusedForWait() ? TX("WAIT* reads LOW and TESTMod is Yes: the Z80 cannot "
                                            "let go of the bus.")
                                       : TX("TEST* reads LOW, or does not go LOW: Bus Check says "
                                            "which."));
}

void logBusSkipped(const __FlashStringHelper* tag) {
  logErr(TX("%S: RESULT SKIPPED bus not available"), tag);
}

void showBusRefused(ConsoleScreen& screen, const __FlashStringHelper* tag) {
  printBusRefused(screen);
  logBusSkipped(tag);
  StatusLed::off();
  printPrompt(screen, Text::pressMenuForBack());
}

void showBusRefused(ConsoleScreen& screen, const __FlashStringHelper* tag, TestArea area) {
  Globals.setLastOutcome(area, NoVerdict::SKIPPED);  // no verdict: no mark
  showBusRefused(screen, tag);
}

void refuseRow(MenuScreen& menu, RefusedRow& refused, uint8_t row) {
  refused.mark(row);
  menu.refreshMenu();
  notifyOnEveryPanel(menu, busRefusedText());
}

// Out of line: the five rows that take the bus share one copy.
__attribute__((noinline)) bool acquireForRow(BusScope& bus, const __FlashStringHelper* who,
                                             MenuScreen& menu, RefusedRow& refused, uint8_t row) {
  if (bus.acquire(who)) {
    return true;
  }
  refuseRow(menu, refused, row);
  return false;
}

__attribute__((noinline)) void clearRefusedRow(MenuScreen& menu, RefusedRow& refused) {
  if (refused.any()) {
    refused.clear();
    menu.refreshMenu();
  }
}
