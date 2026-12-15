#include "./BusScope.h"

#include <ConsoleScreen.h>
#include <M1Shield.h>

#include "./BusCanary.h"
#include "./BusIo.h"
#include "./ConsoleStyle.h"
#include "./HeldLineGate.h"
#include "./SeenWorking.h"
#include "./StatusLed.h"
#include "./Texts.h"
#include "./globals.h"

void reportBusRefused(const __FlashStringHelper* who) {
  logErr(TX("Bus: not taken (%S), TEST* is already LOW"), who);
}
void reportTestStaysHigh(const __FlashStringHelper* who) {
  logErr(TX("Bus: not taken (%S), TEST* does not go LOW when driven"), who);
}

namespace {

// How long WAIT* is read before a takeover, at most: a line that reads HIGH
// once is not held.
const unsigned long WAIT_SAMPLE_US = 50;

// The caller WAIT* was last found LOW for, nullptr once it has read HIGH:
// the warning is given once a caller while the line stays LOW - Screen
// Mirror takes the bus twice a second.
const __FlashStringHelper* waitLowSaidFor = nullptr;

// WAIT* with the Mega's pull-up on, so that a line nothing drives reads
// HIGH (an Expansion Interface alone has no pull-up on it), and let go
// again as the harness keeps it (docs/constraints.md, section 22). True
// when it read LOW throughout.
bool waitReadsLow() {
  ControlLines::pullUp(ControlLine::WAIT);
  bool low = true;
  const unsigned long start = micros();
  do {
    if (ControlLines::read(ControlLine::WAIT) != LOW) {
      low = false;
      break;
    }
  } while (micros() - start < WAIT_SAMPLE_US);
  ControlLines::release(ControlLine::WAIT);
  return low;
}

}  // namespace

void checkWaitBeforeTakeover(const __FlashStringHelper* who) {
  if (!waitReadsLow()) {
    waitLowSaidFor = nullptr;
    return;
  }
  if (who == waitLowSaidFor) {
    return;
  }
  waitLowSaidFor = who;
  logWarn(TX("Bus: WAIT* is LOW (%S): taken anyway, harmless on a stock board"), who);
  // Every screen of the harness is a ContentScreen. Before the bus is taken,
  // as the line above: neither adds to a hold.
  Screen* screen = M1Shield.getScreen();
  if (screen != nullptr) {
    notifyIfShown(*static_cast<ContentScreen*>(screen), F("Caution: WAIT* LOW"));
  }
}

void sayHeldLineDriven(const __FlashStringHelper* who) {
  // Asked with the bus held, at every takeover: what is nearly always the
  // answer - said already, or no address line or strobe held - in a few
  // cycles. The scan of the lines took 0.8 ms of the hold, with the refresh
  // interrupt running, and as long against a held line (ei-wr-held-low).
  const HeldLines::Record& held = Globals.getHeldLines();
  if (HeldLines::drivenSaid(held) ||
      (held.address == 0 && (held.control & HeldLines::DRIVEN_CONTROL) == 0)) {
    return;
  }
  char line[LineList::MAX_NAME_LENGTH + 1];
  if (!HeldLineGate::heldLine(false, line)) {
    return;
  }
  Globals.setHeldLineDrivenSaid();
  logWarn(TX("Bus: %s found held, driven by %S"), line, who);
}

bool busMustNotBeTaken(const __FlashStringHelper* who, bool quiet) {
  if (Globals.getTarget() != Target::Kind::PASS_THROUGH) {
    return false;
  }
  if (!quiet) {
    logErr(TX("Bus: not taken (%S), the target is an interface's outward connector"), who);
  }
  return true;
}

namespace {

// What the canary read at earlier takeovers. One for the session: it is the
// machine that is compared with itself.
BusCanary::Known busCanaryKnown = {false, 0};

}  // namespace

void forgetBusCanary() {
  busCanaryKnown.valid = false;
}

// BusCanary::check(), with its two readings kept for the log: both sides of
// what was compared. `again`: the same test asks a second time, and what
// cannot be judged has been said once already.
bool busCanaryAgrees(const __FlashStringHelper* who, bool again) {
  Model1Io io;
  const BusCanary::Known before = busCanaryKnown;
  BusCanary::Reading first;
  BusCanary::Reading second;
  const BusCanary::Verdict verdict = BusCanary::check(io, busCanaryKnown, first, second);
  switch (verdict) {
    case BusCanary::Verdict::UNSTABLE:
      logWarn(TX("Bus: ROM canary unstable (%S), read %04X then %04X"), who, first.signature,
              second.signature);
      break;
    case BusCanary::Verdict::CHANGED:
      // A ROM that reads otherwise, or one that no longer answers: the
      // machine switched off, the cable come loose.
      if (first.oneValue) {
        logWarn(TX("Bus: ROM canary changed (%S), was %04X now silent"), who, before.signature);
      } else {
        logWarn(TX("Bus: ROM canary changed (%S), was %04X now %04X"), who, before.signature,
                first.signature);
      }
      break;
    case BusCanary::Verdict::NO_ROM:
      if (!again) {
        logInfo(TX("Bus: ROM canary cannot judge (%S), no ROM answers"), who);
      }
      break;
    default:  // SAME
      if (!before.valid) {
        logInfo(TX("Bus: ROM canary learnt (%S), %04X"), who, first.signature);
      }
      break;
  }
  return BusCanary::trustworthy(verdict);
}

namespace {

// The listening on its own, not inlined into heardKeyboardScan(): its loop
// stays the one Bus Check and Target ran each, to the cycle. A sample has to
// be shorter than the ROM's read of a row (SeenWorking.h).
__attribute__((noinline)) SeenWorking::Scan listenForScan(BusListener& listener) {
  return SeenWorking::listenForKeyboardScan(listener, SeenWorking::SCAN_SAMPLES);
}

}  // namespace

bool heardKeyboardScan(BusListener& listener, const __FlashStringHelper* tag) {
  const SeenWorking::Scan scan = listenForScan(listener);
  const bool heard = SeenWorking::romScansKeyboard(scan);
  logInfo(TX("%S: keyboard scan %S (reads=%u elsewhere=%u in %u samples)"), tag,
          heard ? F("heard") : F("not heard"), scan.reads, scan.strays, SeenWorking::SCAN_SAMPLES);
  return heard;
}

PackedText busUnreliableText() {
  return TX(
      "The ROM read differently than before: the bus is not reliable right now. Run this "
      "again; if it repeats, run Bus Check.");
}

namespace {

// Each a notification (Texts.h).
const char BUS_REFUSED[] PROGMEM = "Bus not available";
const char BUS_REFUSED_OUTWARD[] PROGMEM = "No bus: EI outward";
static_assert(fitsNotification(sizeof(BUS_REFUSED)) &&
                  fitsNotification(sizeof(BUS_REFUSED_OUTWARD)),
              "a refusal fits a notification");

}  // namespace

const __FlashStringHelper* busRefusedText() {
  return (const __FlashStringHelper*)(Globals.getTarget() == Target::Kind::PASS_THROUGH
                                          ? BUS_REFUSED_OUTWARD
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
                         : TX("TEST* reads LOW, or does not go LOW: Bus Check says which."));
}

void logBusSkipped(const __FlashStringHelper* tag) {
  logErr(TX("%S: RESULT SKIPPED bus not available"), tag);
}

void showBusRefused(ConsoleScreen& screen, const __FlashStringHelper* tag) {
  printBusRefused(screen);
  logBusSkipped(tag);
  StatusLed::off();
  printWrappedIn(screen, Ink::TEXT, Text::pressMenuForBack());
}
