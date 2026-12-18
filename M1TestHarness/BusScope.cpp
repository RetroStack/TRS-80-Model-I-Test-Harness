#include "./BusScope.h"

#include <ContentScreen.h>
#include <M1Shield.h>

#include "./BusCanary.h"
#include "./BusIo.h"
#include "./HeldLineGate.h"
#include "./SeenWorking.h"
#include "./Texts.h"
#include "./globals.h"

// The lines of the takeover go to logPacked() itself, not through
// logWords() (Log.h): the code that takes the bus stays as it is, cycle for
// cycle.
void reportBusRefused(const __FlashStringHelper* who) {
  logPacked(ILogger::LOGGER_LEVEL_ERROR, TX("Bus: not taken (%S), TEST* is already LOW"), who);
}
void reportTestStaysHigh(const __FlashStringHelper* who) {
  logPacked(ILogger::LOGGER_LEVEL_ERROR,
            TX("Bus: not taken (%S), TEST* does not go LOW when driven"), who);
}
void reportWaitHeld(const __FlashStringHelper* who) {
  logPacked(ILogger::LOGGER_LEVEL_ERROR,
            TX("Bus: not taken (%S), WAIT* is LOW: the Z80 cannot let go"), who);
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

namespace {

// With TESTMod Yes, WAIT* LOW refuses the takeover. Out of line: the
// takeover's own code stays as it was, register for register.
__attribute__((noinline)) bool refusedForWait(const __FlashStringHelper* who, bool quiet) {
  if (Globals.getTestMod() != TestMod::YES) {
    return false;
  }
  waitLowSaidFor = who;  // what busRefusedForWait() asks
  countTakeover(false);
  if (!quiet) {
    reportWaitHeld(who);
  }
  return true;
}

}  // namespace

bool checkWaitBeforeTakeover(const __FlashStringHelper* who, bool quiet) {
  if (!waitReadsLow()) {
    waitLowSaidFor = nullptr;
    return true;
  }
  if (refusedForWait(who, quiet)) {
    return false;
  }
  if (who == waitLowSaidFor) {
    return true;
  }
  waitLowSaidFor = who;
  logPacked(ILogger::LOGGER_LEVEL_WARN,
            TX("Bus: WAIT* is LOW (%S): taken anyway, harmless on a stock board"), who);
  // Every screen of the harness is a ContentScreen. Before the bus is taken,
  // as the line above: neither adds to a hold. In a console's way: the
  // screen may be one, and on a small panel the band would hide its last
  // line.
  Screen* screen = M1Shield.getScreen();
  if (screen != nullptr) {
    notifyIfShown(*static_cast<ContentScreen*>(screen), F("Caution: WAIT* LOW"));
  }
  return true;
}

bool busRefusedForWait() {
  return waitLowSaidFor != nullptr && Globals.getTestMod() == TestMod::YES &&
         !Model1.hasActiveTestSignal();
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
  logPacked(ILogger::LOGGER_LEVEL_WARN, TX("Bus: %s found held, driven by %S"), line, who);
}

bool busMustNotBeTaken(const __FlashStringHelper* who, bool quiet) {
  if (Globals.getTarget() != Target::Kind::PASS_THROUGH) {
    return false;
  }
  if (!quiet) {
    logPacked(ILogger::LOGGER_LEVEL_ERROR,
              TX("Bus: not taken (%S), the target is an interface's outward connector"), who);
  }
  return true;
}

namespace {

// What the canary read at earlier takeovers: the machine is compared with
// itself. Kept until the machine may have changed - forgotten with the
// evidence (clearEvidence(): another target, the ledger cleared) and on a
// swap (beginSwap()), through forgetBusCanary().
BusCanary::Known busCanaryKnown = {false, 0};

// What the session's takeovers came to (BusCanary::Tally), since start-up.
BusCanary::Tally busTallied = {0, 0, 0, 0, 0, 0};

}  // namespace

void countTakeover(bool taken) {
  busTallied.takeover(taken);
}

void countRawTakeover() {
  busTallied.rawTakeover();
}

const BusCanary::Tally& busTally() {
  return busTallied;
}

void forgetBusCanary() {
  busCanaryKnown.valid = false;
}

namespace {

// How long the Model I has its bus back before a takeover the canary did not
// agree with is tried again (acquireTrusted()).
const unsigned long CANARY_RETRY_MS = 100;

// BusCanary::check(), with its two readings kept for the log: both sides of
// what was compared. `again`: the same test asks a second time, and what
// cannot be judged has been said once already.
BusCanary::Verdict canaryVerdict(const __FlashStringHelper* who, bool again) {
  Model1Io io;
  const BusCanary::Known before = busCanaryKnown;
  BusCanary::Reading first;
  BusCanary::Reading second;
  const BusCanary::Verdict verdict = BusCanary::check(io, busCanaryKnown, first, second);
  busTallied.judged(verdict);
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
  return verdict;
}

// The takeover BusCanary::acquireTrusted() asks, and takes again: given
// back through the BusScope - the library lets TEST* go and stops the
// refresh, the Model I refreshes its own memory meanwhile - and taken again
// through it, with every question a takeover asks (docs/constraints.md,
// sections 2 and 5). The line is written with the bus given back.
struct CanaryTakeover {
  BusScope& bus;
  const __FlashStringHelper* who;

  BusCanary::Verdict check() {
    return canaryVerdict(who, false);
  }
  bool retake(uint8_t retry) {
    bus.release();
    busTallied.retry();
    logInfo(TX("Bus: canary retry %u (%S)"), retry, who);
    delay(CANARY_RETRY_MS);
    return bus.acquire(who);
  }
};

}  // namespace

bool busCanaryAgrees(const __FlashStringHelper* who, bool again) {
  return BusCanary::trustworthy(canaryVerdict(who, again));
}

bool acquireTrusted(BusScope& bus, const __FlashStringHelper* who, bool& trusted) {
  trusted = false;
  if (!bus.acquire(who)) {
    return false;
  }
  CanaryTakeover takeover = {bus, who};
  const BusCanary::Taken taken = BusCanary::acquireTrusted(takeover, BusCanary::RETRIES);
  trusted = taken == BusCanary::Taken::TRUSTED;
  return taken != BusCanary::Taken::REFUSED;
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
