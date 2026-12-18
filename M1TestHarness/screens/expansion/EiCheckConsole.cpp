#include "./EiCheckConsole.h"

#include <Arduino.h>

#include "../../BusIo.h"
#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../EiAliases.h"
#include "../../EiChecks.h"
#include "../../EiWritePath.h"
#include "../../EiWrites.h"
#include "../../HeldLineGate.h"
#include "../../HeldLines.h"
#include "../../IntRise.h"
#include "../../ProbeEvidence.h"
#include "../../Rs232Check.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../common/RAMTestSuiteConsole.h"
#include "../diagnosis/DiagnosisConsole.h"
#include "./ExpansionMenu.h"

// EiChecks.h, a source of the fault tables, keeps the addresses of the
// interface's registers; they are in its I/O block (memory_map.h).
static_assert(EiChecks::STATUS == MemoryMap::EI_IO_FIRST &&
                  EiChecks::STATUS_MIRROR <= MemoryMap::EI_IO_LAST &&
                  EiChecks::NO_REGISTER <= MemoryMap::EI_IO_LAST &&
                  EiChecks::PRINTER <= MemoryMap::EI_IO_LAST &&
                  EiChecks::FLOPPY <= MemoryMap::EI_IO_LAST,
              "the interface's registers are in its I/O block");

// The texts below that name a duration or a rate, held to the constants of
// the checks (EiChecks.h and EiWrites.h, which are only read here).
static_assert(EiChecks::TICK_WAIT_MS == 30, "the clock's line says 'set within 30 ms'");
static_assert(EiChecks::RATE_WINDOW_MS == 1000 && EiChecks::RATE == 40,
              "the clock's line says 'times a second' and 'not 40'");
static_assert(EiWrites::MOTOR_HOLDS_MS == 1500, "the motor timer's line says 'holds 1.5 s'");
static_assert(EiWrites::MOTOR_RELEASES_MS == 5000,
              "the motor timer's line says 'lets go within 5 s'");
static_assert(EiWritePath::STATUS_READS == 100, "37E8's lines say '100 reads'");
static_assert(EiWritePath::MODEL_I_CELL == 0x4000 &&
                  Probes::DRAM + EiChecks::FIRST_BANK * Probes::DRAM_BANK_BYTES == 0x8000,
              "the overlap's lines say '4000' and '8000'");

namespace {

// What the bus, the canary and the ledger call this check.
const __FlashStringHelper* eiCheckWho() {
  return F("EI check");
}

// And EI Writes.
const __FlashStringHelper* eiWritesWho() {
  return F("EI Writes");
}

// A notification, which a longer text would not fit on a 240-pixel panel; the
// log line says it in full.
const char EI_WRITES_AGAIN[] PROGMEM = "RIGHT again: start";
static_assert(fitsNotification(sizeof(EI_WRITES_AGAIN)), "a notification (Texts.h)");

// The end of a check's line: PASS or FAIL, in its ink. Not a verdict
// (printVerdict(), Texts.h).
void eiPrintWord(ConsoleScreen& console, bool passed) {
  setInk(console, passed ? Ink::PASS : Ink::FAIL);
  console.println(passed ? Text::outcomeWord(TestOutcome::PASS)
                         : Text::outcomeWord(TestOutcome::FAIL));
}

// One check's line: what it is, a label padded to 28 columns, and its word.
// Below ConsoleFit::EI_ROW columns the label goes alone, wrapped, and the
// word under it.
void eiPrintCheck(ConsoleScreen& console, PackedText what, bool passed) {
  setTextInk(console);
  if (ConsoleFit::eiRowOnOneLine(consoleColumns())) {
    printText(console, what);
  } else {
    printWrapped(console, what);  // the label alone, the word under it
    console.print(F("  "));
  }
  eiPrintWord(console, passed);
}

// The same for a label in RAM: a drive's row, "Drive 0 selected: READY".
void eiPrintCheckRam(ConsoleScreen& console, const char* what, bool passed) {
  setTextInk(console);
  if (ConsoleFit::eiRowOnOneLine(consoleColumns())) {
    console.print(what);
  } else {
    printWrappedRam(console, what);
    console.print(F("  "));
  }
  eiPrintWord(console, passed);
}

// "Requests 37E0: 00 driven 40", the value under its label where the two do
// not fit (printLabelled(), Texts.h).
void eiPrintStatus(ConsoleScreen& console, PackedText what, const EiChecks::Status& status) {
  const PackedText driven = TX(" driven ");
  printLabelFor(console, what, Ink::DATA, (uint8_t)(2 + textLength(driven) + 2));
  printHex(console, status.value, 2);
  setTextInk(console);
  printText(console, driven);
  printHex(console, status.driven, 2);
  console.println();
}

// The chips of the bits of a bank that are wrong, for the log and the screen
// alike: " Z1 Z2", each name after a space.
const uint8_t EI_CHIPS_SIZE = 8 * sizeof(RamIcNames::RamBankInfo::ics[0]) + 1;
void eiWrongChips(RamIcNames::RamBanks names, uint8_t bank, uint8_t wrong, char* ics) {
  uint8_t used = 0;
  for (uint8_t bit = 0; bit < 8; bit++) {
    if ((wrong & (1 << bit)) != 0) {
      char ic[sizeof(RamIcNames::RamBankInfo::ics[0])];
      memcpy_P(ic, RamIcNames::bankAt(names, bank)->ics[bit], sizeof(ic));
      ics[used++] = ' ';
      for (uint8_t c = 0; c < sizeof(ic) - 1 && ic[c] != '\0'; c++) {
        ics[used++] = ic[c];
      }
    }
  }
  ics[used] = '\0';
}

// A bank of the interface's RAM in the log, with the chips of the bits that
// are wrong, and its write path (EiWritePath.h): a warning where an order
// is lost, or where the reads answer and no write was kept. Out of line, as
// eiPrintBank() below and eiLogWrites(): the run logs all before it prints,
// and in its frame, past the reach of the AVR's short loads, each value
// read twice cost a few hundred bytes of flash.
__attribute__((noinline)) void eiLogBank(RamIcNames::RamBanks names, uint8_t bank,
                                         const EiChecks::Bank& found,
                                         const EiWritePath::Bank& path) {
  const uint16_t start = EiChecks::bankStart(bank);
  if (found.wrong == 0) {
    logInfo(TX("EI: RAM %04X answers=%u wrongBits=%02X"), start, found.answers, found.wrong);
  } else {
    char ics[EI_CHIPS_SIZE];
    eiWrongChips(names, bank, found.wrong, ics);
    logErr(TX("EI: RAM %04X answers=%u wrongBits=%02X%s"), start, found.answers, found.wrong, ics);
  }
  logByOutcome(EiWritePath::notable(EiWritePath::keptOf(path)) ? TestOutcome::INCONCLUSIVE
                                                               : TestOutcome::PASS,
               TX("EI: write path %04X RAS-first=%u WR-first=%u readsAnswer=%u"), start,
               path.rasFirst, path.wrFirst, EiWritePath::readsAnswer(path));
}

// And on the screen, the write path under the bank's line: on the small
// panels only where it says more than that line (EiWritePath::notable()),
// and nowhere for a bank with no memory, where "nothing answers" says it.
__attribute__((noinline)) void eiPrintBank(ConsoleScreen& console, RamIcNames::RamBanks names,
                                           uint8_t bank, const EiChecks::Bank& found,
                                           const EiWritePath::Bank& path) {
  setTextInk(console);
  const PackedText ram = TX("RAM ");
  printText(console, ram);
  printHex(console, EiChecks::bankStart(bank), 4);
  console.print(F(": "));
  const uint8_t used = (uint8_t)(textLength(ram) + 4 + 2);
  if (!found.answers) {
    const PackedText none = TX("nothing answers");
    breakForValue(console, used, textLength(none));
    printLine(console, none);
  } else if (found.wrong == 0) {
    setInk(console, Ink::PASS);
    console.println(Text::outcomeWord(TestOutcome::PASS));
  } else {
    setInk(console, Ink::FAIL);
    const __FlashStringHelper* fail = Text::outcomeWord(TestOutcome::FAIL);
    console.print(fail);
    char ics[EI_CHIPS_SIZE];
    eiWrongChips(names, bank, found.wrong, ics);
    // The chips after the word where they fit; else under it, wrapped
    // between their names.
    if (ConsoleFit::fitsOnLine(consoleColumns(),
                               (uint16_t)(used + strlen_P((PGM_P)fail) + strlen(ics)))) {
      console.println(ics);
    } else {
      console.println();
      printWrappedRam(console, ics + 1, 2);
    }
  }
  const EiWritePath::Kept kept = EiWritePath::keptOf(path);
  const bool notable = EiWritePath::notable(kept);
  if (kept == EiWritePath::Kept::READS_ONLY) {
    printWrappedIn(console, Ink::WARN, TX("Reads answer, writes do not."), 2);
  } else if (notable || (kept == EiWritePath::Kept::BOTH && !console.isSmallDisplay())) {
    printLabelled(console, TX("Writes kept: "),
                  kept == EiWritePath::Kept::BOTH        ? TX("both orders")
                  : kept == EiWritePath::Kept::RAS_FIRST ? TX("RAS* first only")
                                                         : TX("WR* first only"),
                  notable ? Ink::WARN : Ink::VALUE);
  }
}

// EI Writes' lines in the log, its RESULT and its evidence last, before the
// run prints them (out of line: eiLogBank() says why).
__attribute__((noinline)) void eiLogWrites(const EiWrites::Result& result, TestOutcome outcome,
                                           bool registersFailed, bool drivesFailed,
                                           bool printerFailed, bool motorFailed) {
  logInfo(TX("EI Writes: controller statusDriven=%u refused=%u"), result.statusDriven ? 1u : 0u,
          result.refused ? 1u : 0u);
  if (!result.refused) {
    logInfo(TX("EI Writes: registers badBits=%02X apart=%u idle=%u writesApart=%u"), result.badBits,
            result.apart ? 1u : 0u, result.busyClears ? 1u : 0u, result.writesApart ? 1u : 0u);
  }
  logInfo(TX("EI Writes: drives=%X cassetteApart=%u"), result.drives,
          result.cassetteApart ? 1u : 0u);
  logInfo(TX("EI Writes: printer asked=%u seen=%u bits=%X"), result.printerAsked ? 1u : 0u,
          result.printerSeen ? 1u : 0u, result.printerBits);
  logInfo(TX("EI Writes: motor holds=%u releases=%u ms=%u"), result.motorHolds ? 1u : 0u,
          result.motorReleases ? 1u : 0u, result.motorMs);
  if (outcome == TestOutcome::PASS) {
    logInfo(TX("EI Writes: RESULT PASS motor=%ums"), result.motorMs);
  } else {
    // A check that did not run says "none", the report's word for no
    // result: the registers a controller refused, a port with no plug seen.
    const __FlashStringHelper* none = F("none");
    logErr(TX("EI Writes: RESULT FAIL controller=%S registers=%S drives=%S "
              "printer=%S motor=%S"),
           Text::outcomeWord(outcomeOf(!result.statusDriven)),
           result.walked ? Text::outcomeWord(outcomeOf(registersFailed)) : none,
           Text::outcomeWord(outcomeOf(drivesFailed)),
           result.printerSeen ? Text::outcomeWord(outcomeOf(printerFailed)) : none,
           Text::outcomeWord(outcomeOf(motorFailed)));
  }
  // For the ledger: the run went ahead only where the takeover holds.
  Probes::Findings findings;
  findings.clear();
  EiWrites::note(result, findings);
  Globals.recordEvidence(findings, eiWritesWho(), TestArea::EI_WRITES);
}

// EI Writes' bus: Model1Io, whose pauses move the progress bar on by the time
// the run has taken (EiWrites.h, a source of the fault tables, knows no
// screen): a percent for every 64 ms, the clock's count and the motor
// timer's longest wait together some 6 s, drawn in steps of 5% - in the
// pauses between two polls of the motor timer, which are most of the run.
// A pause lasts what it is asked for, counted from its start, whether a
// step was drawn in it or not. A step that takes longer - the ST7796's bar
// some 50 ms on the bench, a 128x64 panel's whole frame some 25 ms - makes
// one poll late, and the pauses after it are short until the time is made
// up: within two polls they are back on the 20 ms grid they had, and the
// timer is read at the poll it was read at. Only pauses of a poll's length
// draw: a step in the short pauses before the timer starts would be made up
// from its first polls, and move them all. The clock's check, whose count a
// frame would cut into, gets the plain pauses of Model1Io.
static_assert(EiChecks::RATE_WINDOW_MS + EiWrites::MOTOR_RELEASES_MS <= 99 * 64,
              "the bar is not full before the longest run ends");
struct EiWritesIo : Model1Io {
  EiWritesIo(ConsoleScreen& console, uint32_t start)
      : _console(console), _start(start), _overUs(0) {}

  void pause(uint32_t ms) {
    const uint32_t begun = ::micros();
    uint32_t us = ms * 1000UL;
    const uint32_t paid = us < _overUs ? us : _overUs;
    us -= paid;
    _overUs -= paid;
    const uint16_t taken = (uint16_t)(::millis() - _start) >> 6;  // a run is seconds long
    const uint8_t percent = taken < 99 ? (uint8_t)taken : (uint8_t)99;
    if (ms >= EiWrites::MOTOR_POLL_MS && percent >= _console.getProgressValue() + 5) {
      _console.setProgressValue(percent);
      const uint32_t drawn = ::micros() - begun;
      if (drawn > us) {
        _overUs += drawn - us;
        return;
      }
    }
    while ((uint32_t)(::micros() - begun) < us) {}
  }

 private:
  ConsoleScreen& _console;
  uint32_t _start;
  uint32_t _overUs;  // what steps drawn ran over their pauses, not made up yet
};

// Takes the bus for EI Check or EI Writes, unless WR* is held LOW: as the
// last Bus Check found it, or as it reads back once the bus is held and the
// library drives it HIGH. Every read at 37E0-37FF is then a write there
// (docs/constraints.md, section 14), so the run stops before its first one,
// and no second press overrides that. Then the ROM canary, before anything
// is read at 37E0-37FF: where it does not agree the bus is taken again, up
// to twice (acquireTrusted()), and `trusted` says how that ended. False when
// the bus is not taken: the screen and the log say why, the LED is off and
// `area` is kept as skipped, as for a bus that is not available.
// `who` names the run to the bus, `tag` in its RESULT line.
bool eiTakeBus(ConsoleScreen& console, BusScope& bus, const __FlashStringHelper* who,
               const __FlashStringHelper* tag, TestArea area, bool& trusted) {
  bool wrHeldLow = HeldLines::writeStrobeHeldLow(Globals.getHeldLines());
  if (!wrHeldLow) {
    bool taken = bus.acquire(who);
    if (taken) {
      Model1Io io;
      wrHeldLow = io.wrLow();
      if (!wrHeldLow) {
        // WR* is not read again at a retake: a line held LOW stays so.
        taken = acquireTrusted(bus, who, trusted);
        if (taken) {
          return true;
        }
      }
    }
    if (!taken) {
      showBusRefused(console, tag, area);
      return false;
    }
    bus.release();
  }
  // No result, before the text: a full page waits for a button.
  logErr(TX("%S: RESULT SKIPPED WR* held LOW, a read at 37E0-37FF would be a write"), tag);
  keepNoOutcome(area, NoVerdict::SKIPPED);
  printLineIn(console, Ink::FAIL, TX("WR* is held LOW"));
  printWrappedIn(console, Ink::TEXT,
                 TX("Not run: each read at 37E0-37FF would be a write to the interface. Find "
                    "what holds WR*, then run Bus Check again."));
  printPrompt(console, Text::pressMenuForBack());
  return false;
}

}  // namespace

// What one run of EI Check read while it held the bus, in the order it read
// it. The rest of the run judges, logs, records and prints it once the bus
// is back: the helpers below take it whole.
struct EiCheckConsole::CheckResults {
  EiChecks::Clock clock;
  EiChecks::Bank banks[EiChecks::BANKS];
  // Shown, not judged: the printer's status, the requests at 37E0 and the
  // floppy controller's status.
  EiChecks::Status printer;
  EiChecks::Status requests;
  EiChecks::Status floppy;
  Rs232Check::Result rs232;  // shown, not judged (Rs232Check.h)
  uint8_t aliases;           // 37E1-37E3 that answer as 37E0 (EiAliases.h)
  // Shown, not judged (EiWritePath.h): each bank's write path in both
  // orders, of 100 more reads of 37E8 those that differ, and with a Model I
  // the overlap marker, where it was asked.
  EiWritePath::Bank paths[EiChecks::BANKS];
  uint8_t printerDiffers;
  bool overlapAsked;
  EiWritePath::Overlap overlap;
  bool trusted;               // the ROM canary agrees: the takeover holds
  Probes::Findings findings;  // for the ledger
};

EiCheckConsole::EiCheckConsole(Mode mode, bool plug)
    : ConsoleScreen(), _mode(mode), _plug(plug), _plugToShow(false) {
  if (mode == Mode::ASK) {
    setTitleF(ScreenName::eiWrites());
    const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Start"), F("SEL:Plug")};
    setButtonItemsF(buttons, countOf(buttons));
    return;
  }
  setTitleF(mode == Mode::WRITES ? ScreenName::eiWrites()
            : mode == Mode::SCAN ? ScreenName::portScan()
                                 : ScreenName::eiCheck());
  const __FlashStringHelper* buttons[] = {Hint::back()};
  setButtonItemsF(buttons, countOf(buttons));
}

// The two runs are out of line, each in a frame of its own: inlined here, the
// locals of both shared one frame, which every call under either sat on.
void EiCheckConsole::_executeOnce() {
  if (_mode == Mode::ASK) {
    _showAsk();
  } else if (_mode == Mode::WRITES) {
    _runWrites();
  } else if (_mode == Mode::SCAN) {
    _runScan();
  } else {
    _runCheck();
  }
}

// EI Writes, before anything is written: what will be, what to do first.
void EiCheckConsole::_showAsk() {
  setPagingMode(PAGING_WAIT_BUTTON);
  Paging::newPage(*this);
  printWrappedIn(*this, Ink::STEP, TX("EI Writes: writes to the interface"));
  printWrappedIn(*this, Ink::TEXT,
                 TX("Writes the floppy controller's registers and selects each drive in turn: "
                    "a drive's motor runs about 3 s. With the loopback plug, the printer "
                    "port too."));
  printWrappedIn(*this, Ink::WARN, TX("Take any disks out of the drives. Unplug a printer."));
  printWrappedIn(*this, Ink::TEXT, TX("Plug on J4: pins 3-21, 5-23, 7-25, 9-28."));
  _printPlug();
  // The writes drive the bus for seconds, the data lines too: a line the last
  // Bus Check found held is named, and RIGHT twice is its second press
  // (HeldLineGate.h).
  char held[LineList::MAX_NAME_LENGTH + 1];
  if (HeldLineGate::heldLine(true, held)) {
    setInk(*this, Ink::WARN);
    print(held);
    printLine(*this, TX(" was found held."));  // 20 characters at most
    printWrapped(*this, TX("The writes drive it too."));
  }
  printWrappedIn(*this, Ink::PROMPT, TX("SELECT: plug Yes/No. RIGHT twice: start. MENU: back."));
  // Read: what follows - SELECT's answer, RIGHT's "RIGHT again: start" on a
  // small panel - clears a full page where it would wait for a button, so
  // that a press answers and never only turns a page: on a 128x64 panel the
  // text above fills four pages of five lines.
  _plugToShow = false;
  setAutoClearPaging(*this);
}

// "Plug fitted: Yes": on the page, and again where SELECT changes it.
void EiCheckConsole::_printPlug() {
  printLabel(*this, TX("Plug fitted: "), Ink::VALUE);
  println(Text::yesNo(_plug));
}

// The answer SELECT has given, under the page: the page stays as it is.
void EiCheckConsole::loop() {
  ConsoleScreen::loop();
  if (_plugToShow) {
    _plugToShow = false;
    _printPlug();
  }
}

// EI Writes, agreed to: the read checks as the gate, then the writes
// (EiWrites.h), with the bus held about four seconds: about one for the
// clock check, then the motor timer's 2.97 s, 5 s at most.
__attribute__((noinline)) void EiCheckConsole::_runWrites() {
  Paging::newPage(*this);
  printLineIn(*this, Ink::STEP, TX("Expansion Interface: writes"));
  StatusLed::working();
  logInfo(TX("EI Writes: START plug=%u target=%S"), _plug ? 1u : 0u, Globals.getTargetString());

  BusScope bus;
  bool trusted = false;
  if (!eiTakeBus(*this, bus, eiWritesWho(), eiWritesWho(), TestArea::EI_WRITES, trusted)) {
    return;
  }
  ControlLines::releaseWithPullUp(ControlLine::INT, true);
  EiWritesIo io(*this, millis());
  EiChecks::Clock clock;
  IntRise::Settled<Model1Io> settled = {io};  // the plain pauses of Model1Io
  EiChecks::checkClock(settled, clock);
  const bool answers = EiChecks::passed(clock);
  EiWrites::Result result;
  const bool ran = trusted && answers;
  if (ran) {
    EiWrites::run(io, _plug, result);
    // The run ends with drive 0 selected and leaves it to the motor timer to
    // clear the latch. Where the timer did not, no drive stays selected
    // after the bus goes back: 00 to 37E0, on the list as every write is.
    if (!result.motorReleases) {
      EiWrites::put(io, result, EiWrites::DRIVE_SELECT, 0x00);
    }
  }
  ControlLines::release(ControlLine::INT);
  bus.release();
  setProgressValue(100);
  setPagingMode(PAGING_WAIT_BUTTON);

  // The verdict before the text, in every case - the menu's mark, the LED
  // and the log: a full page waits for a button, and they would wait with
  // it.
  //
  // A write EiWrites.h asked for that its own list does not have was not
  // made (EiWrites::put(), docs/constraints.md section 14): what the run
  // read after it would blame parts for a register nobody wrote. Nothing is
  // judged, and nothing goes to the ledger. No run asks for one today.
  const bool unlisted = ran && result.unlisted;
  if (!ran || unlisted) {
    keepOutcome(TestArea::EI_WRITES, TestOutcome::INCONCLUSIVE);
    PackedText why;
    if (unlisted) {
      logWarn(TX("EI Writes: RESULT INCONCLUSIVE, a write not on the list was not made"));
      why = TX("A write that is not on the list was asked for, and not made: nothing is judged.");
    } else if (!trusted) {
      logWarn(TX("EI Writes: RESULT INCONCLUSIVE, ROM canary: nothing written"));
      why = busUnreliableText();
    } else {
      logWarn(
          TX("EI Writes: RESULT INCONCLUSIVE, the read checks fail: nothing "
             "written"));
      why =
          TX("The interface's clock does not answer as EI Check wants it: run EI Check. "
             "Nothing was written.");
    }
    printVerdict(*this, TestOutcome::INCONCLUSIVE);
    printWrapped(*this, why);
    printPrompt(*this, Text::pressMenuForBack());
    return;
  }

  const bool registersFailed = result.walked && (result.badBits != 0 || !result.apart ||
                                                 !result.busyClears || !result.writesApart);
  const bool drivesFailed = result.drives != 0x0F || !result.cassetteApart;
  const bool printerFailed = result.printerSeen && result.printerBits != 0x0F;
  const bool motorFailed = !result.motorHolds || !result.motorReleases;
  const bool failed =
      !result.statusDriven || registersFailed || drivesFailed || printerFailed || motorFailed;
  const TestOutcome outcome = outcomeOf(failed);
  keepOutcome(TestArea::EI_WRITES, outcome);

  eiLogWrites(result, outcome, registersFailed, drivesFailed, printerFailed, motorFailed);

  // Then what was logged, on the screen: the verdict first (conventions
  // 2.1), each check under it.
  printVerdict(*this, outcome);
  eiPrintCheck(*this, TX("Controller idle, not ready  "), result.statusDriven);
  if (result.refused) {
    printWrappedIn(*this, Ink::WARN,
                   TX("Its registers were not written: it says READY with no drive "
                      "selected, or it does not answer."));
  } else {
    eiPrintCheck(*this, TX("Registers, bits 0-3 (Z50)   "), (result.badBits & 0x0F) == 0);
    eiPrintCheck(*this, TX("Registers, bits 4-7 (Z51)   "), (result.badBits & 0xF0) == 0);
    eiPrintCheck(*this, TX("Three registers apart       "), result.apart);
    eiPrintCheck(*this, TX("Idle after Force Interrupt  "), result.busyClears);
    eiPrintCheck(*this, TX("Writes there select no drive"), result.writesApart);
  }
  for (uint8_t drive = 0; drive < EiWrites::DRIVES; drive++) {
    char label[29];
    strcpy_P(label, PSTR("Drive 0 selected: READY     "));
    label[6] = (char)('0' + drive);
    eiPrintCheckRam(*this, label, (result.drives & (1 << drive)) != 0);
  }
  eiPrintCheck(*this, TX("37E4 leaves the drive       "), result.cassetteApart);
  if (result.printerAsked && result.printerSeen) {
    eiPrintCheck(*this, TX("Printer port, through plug  "), result.printerBits == 0x0F);
  } else if (result.printerAsked) {
    printWrappedIn(*this, Ink::WARN, TX("Printer port: no loopback plug seen."));
  }
  eiPrintCheck(*this, TX("Motor timer holds 1.5 s     "), result.motorHolds);
  eiPrintCheck(*this, TX("and lets go within 5 s      "), result.motorReleases);
  printLabel(*this, TX("Motor timer: "), Ink::VALUE);
  print(result.motorMs);
  printLineIn(*this, Ink::TEXT, F(" ms"));

  println();
  printPrompt(*this, Text::pressMenuForBack());
}

__attribute__((noinline)) void EiCheckConsole::_runCheck() {
  Paging::newPage(*this);
  printLineIn(*this, Ink::STEP, TX("Expansion Interface: clock, INT*, RAM"));
  StatusLed::working();
  logInfo(TX("EI: START target=%S"), Globals.getTargetString());

  BusScope bus;
  CheckResults results;
  if (!eiTakeBus(*this, bus, eiCheckWho(), F("EI"), TestArea::EI_CHECK, results.trusted)) {
    return;
  }

  // INT* is read with the Mega's own pull-up on: with no Model I nothing
  // else pulls the line up, and next to the Model I's resistor it does no
  // harm.
  ControlLines::releaseWithPullUp(ControlLine::INT, true);

  Model1Io io;
  results.findings.clear();
  // INT* read once it has had time to rise (IntRise.h).
  IntRise::Settled<Model1Io> settled = {io};
  EiChecks::checkClock(settled, results.clock);
  EiChecks::note(results.clock, results.findings);
  // The progress bar at the ends of the phases (EiChecks.h, a source of the
  // fault tables, knows no screen): the clock's count is most of the run.
  // Between the checks, never inside one - a 128x64 panel's frame takes as
  // long as a tick of the clock.
  setProgressValue(60);
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    EiChecks::checkBank(io, bank, results.banks[bank], results.findings);
  }
  results.printer = EiChecks::statusAt(io, EiChecks::PRINTER);
  // 37E0 before 37EC: reading the floppy controller's status answers its
  // request, bit 6 here. Read after the count, the clearing of the clock's
  // bit that comes with it does not matter.
  results.requests = EiChecks::statusAt(io, EiChecks::STATUS);
  results.floppy = EiChecks::statusAt(io, EiChecks::FLOPPY);
  setProgressValue(80);
  // The RS-232 card, in IN cycles only: shown, not judged (Rs232Check.h).
  Rs232Check::read(io, results.rs232);
  // 37E1-37E3 answer as 37E0: shown, not judged (EiAliases.h).
  results.aliases = EiAliases::check(io);
  // Shown, not judged (EiWritePath.h), and last: a millisecond or two that
  // move no read above in time. One cell of each bank written in both
  // orders of WR* and RAS*; 37E8 a hundred times more; and with a Model I,
  // where the interface's memory answers at 8000 and the Model I's at 4000,
  // a marker in each. Every cell is put back.
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    EiWritePath::check(io, bank, results.paths[bank]);
  }
  results.printerDiffers = EiWritePath::statusDiffers(io, EiChecks::PRINTER, results.printer);
  const Target::Kind target = Globals.getTarget();
  results.overlapAsked =
      (target == Target::Kind::MODEL_I || target == Target::Kind::MODEL_I_WITH_EI) &&
      results.banks[0].answers && EiWritePath::overlap(io, results.overlap);

  ControlLines::release(ControlLine::INT);
  bus.release();
  setProgressValue(100);
  // The checks are read, not watched: a full page waits for a button (in a
  // run of all tests, or its time).
  setPagingMode(resultsPaging());

  // The verdict first, on the LED and in the menu's mark: a full page of
  // results waits for a button, and they would wait with it.
  const bool clockPassed = EiChecks::passed(results.clock);
  bool ramFailed = false;
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    ramFailed = ramFailed || results.banks[bank].wrong != 0;
  }
  const bool failed = !clockPassed || ramFailed;
  const TestOutcome outcome = !results.trusted ? TestOutcome::INCONCLUSIVE : outcomeOf(failed);
  keepOutcome(TestArea::EI_CHECK, outcome);

  // Then the log, line by line, before the screen: its pages wait for a
  // button too. The ledger, and the RESULT last. The names of the chips and
  // what the RS-232 ports say serve the log and the screen alike.
  const RamIcNames::RamBanks names = RAMTestSuiteConsole::dramBanks() + EiChecks::FIRST_BANK;
  const Rs232Check::Verdict card = Rs232Check::verdictOf(results.rs232);
  // What a card's E8 and EA say, where one answers.
  char cardBits[Rs232Check::DECODE_SIZE];
  Rs232Check::decode(results.rs232, cardBits);
  _logCheck(results, names, card, cardBits);
  const bool kept = _recordCheck(results);
  const bool silent = _nothingAnswers(results);
  if (outcome == TestOutcome::PASS) {
    logInfo(TX("EI: RESULT PASS ticks=%u"), results.clock.ticks);
  } else if (outcome == TestOutcome::INCONCLUSIVE) {
    logWarn(TX("EI: RESULT INCONCLUSIVE, ROM canary"));
  } else {
    logErr(TX("EI: RESULT FAIL clock=%S ram=%S%S"), Text::outcomeWord(outcomeOf(!clockPassed)),
           Text::outcomeWord(outcomeOf(ramFailed)), silent ? F(" nothing answers") : F(""));
  }

  // Then the screen: the verdict and what it means first (conventions 2.1),
  // then each check in the log's order.
  printVerdict(*this, outcome);
  if (silent) {
    printWrapped(*this, TX("Nothing answers."));
    printWrapped(*this, Text::isInterfaceOn());
  } else if (!results.trusted) {
    printWrapped(*this, busUnreliableText());
  } else if (failed && kept) {
    printWrapped(*this, Text::diagnosisNamesParts());
  }
  if (!kept && results.trusted) {
    printWrappedIn(*this, Ink::WARN, Text::notKeptForDiagnosis());
  }
  _printClock(results);
  _printRam(results, names);
  _printShown(results, card, cardBits);

  // The smallest panels have no footer to say so.
  println();
  printPrompt(*this, Text::pressMenuForBack());
}

// The port scan (Mode::SCAN): every port read in one takeover, with the
// refresh running, and what drives a line logged and shown, not judged
// (Rs232Check::scan()). No verdict: its RESULT is INCONCLUSIVE, and no menu
// mark or report line keeps it.
__attribute__((noinline)) void EiCheckConsole::_runScan() {
  Paging::newPage(*this);
  printLineIn(*this, Ink::STEP, TX("Port scan: 00-FF"));
  StatusLed::working();
  logInfo(TX("EI: START ports=00-FF target=%S"), Globals.getTargetString());

  BusScope bus;
  bool trusted = false;
  if (!acquireTrusted(bus, F("port scan"), trusted)) {
    showBusRefused(*this, F("EI"));
    return;
  }
  Model1Io io;
  Rs232Check::Scan scan;
  Rs232Check::scan(io, scan);
  bus.release();
  StatusLed::off();
  setPagingMode(PAGING_WAIT_BUTTON);

  // The log first: a full page waits for a button.
  char text[Rs232Check::SCAN_TEXT_SIZE];
  const uint8_t lines = Rs232Check::scanLines(scan);
  for (uint8_t line = 0; line < lines; line++) {
    Rs232Check::formatScan(scan, line, text);
    logInfo(TX("EI: port scan driven=%u: %s"), scan.driven, text);
  }
  logWarn(TX("EI: RESULT INCONCLUSIVE port scan, not judged%S"),
          trusted ? F("") : F(", ROM canary"));

  printLabel(*this, TX("Ports driven: "), Ink::VALUE);
  println(scan.driven);
  setInk(*this, Ink::DATA);
  for (uint8_t line = 0; line < lines; line++) {
    Rs232Check::formatScan(scan, line, text);
    printWrappedRam(*this, text, 2);
  }
  if (!trusted) {
    printWrappedIn(*this, Ink::WARN, busUnreliableText());
  }
  printWrappedIn(*this, Ink::TEXT, TX("Not judged. Read only: reading EB takes a received byte."));
  println();
  printPrompt(*this, Text::pressMenuForBack());
}

// The steps of _runCheck() once the bus is back, in its frame.

// What the run read, in the log: the clock, at the level of what the screen
// shows - a clock that fails is an error; the RAM, bank by bank, with the
// chips of the bits that are wrong; then what is shown, not judged.
void EiCheckConsole::_logCheck(const CheckResults& results, RamIcNames::RamBanks names,
                               Rs232Check::Verdict card, const char* cardBits) {
  const EiChecks::Clock& clock = results.clock;
  logByOutcome(outcomeOf(!EiChecks::passed(clock)),
               TX("EI: clock clears=%u sets=%u mirror=%u kept=%u/%u decoded=%u intFollows=%u "
                  "intReleased=%u ticks=%u high=%u"),
               clock.clears, clock.sets, clock.mirror, clock.kept, clock.keptAsked, clock.decoded,
               clock.intFollows, clock.intReleased, clock.ticks, clock.highLines);
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    eiLogBank(names, bank, results.banks[bank], results.paths[bank]);
  }
  const EiChecks::Status& printer = results.printer;
  const EiChecks::Status& floppy = results.floppy;
  const EiChecks::Status& requests = results.requests;
  logInfo(TX("EI: printer 37E8=%02X driven=%02X, floppy 37EC=%02X driven=%02X, "
             "requests 37E0=%02X driven=%02X, not judged"),
          printer.value, printer.driven, floppy.value, floppy.driven, requests.value,
          requests.driven);
  logByOutcome(results.printerDiffers != 0 ? TestOutcome::INCONCLUSIVE : TestOutcome::PASS,
               TX("EI: printer 37E8 read 100 times more, differ=%u"), results.printerDiffers);
  logInfo(TX("EI: aliases 37E1-37E3 answered=%X of 7"), results.aliases);
  const Rs232Check::Port* ports = results.rs232.ports;
  logInfo(TX("EI: RS-232 %S E8=%02X/%02X E9=%02X/%02X EA=%02X/%02X EB=%02X/%02X "
             "EC-EF driven=%02X"),
          card == Rs232Check::Verdict::NO_CARD   ? F("none")
          : card == Rs232Check::Verdict::ANSWERS ? F("card")
                                                 : F("odd"),
          ports[0].value, ports[0].driven, ports[1].value, ports[1].driven, ports[2].value,
          ports[2].driven, ports[3].value, ports[3].driven,
          (uint8_t)(ports[4].driven | ports[5].driven | ports[6].driven | ports[7].driven));
  if (card == Rs232Check::Verdict::ANSWERS) {
    logInfo(TX("EI: RS-232 %s (programming model)"), cardBits);
  }
  if (results.overlapAsked) {
    const bool apart = EiWritePath::independent(results.overlap);
    logByOutcome(apart ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE,
                 TX("EI: overlap 4000/8000 independent=%u read=%02X/%02X"), apart,
                 results.overlap.modelI, results.overlap.ei);
  }
}

// For the ledger - where the takeover holds, and where there is an interface
// to speak of: on a target without one this is no finding about a part
// (GlobalsClass::keepsEvidenceOf). Whether it was kept.
bool EiCheckConsole::_recordCheck(const CheckResults& results) {
  if (results.trusted) {
    return Globals.recordEvidence(results.findings, eiCheckWho(), TestArea::EI_CHECK);
  }
  logWarn(TX("EI: not kept for the ledger (ROM canary)"));
  return false;
}

// Whether nothing of the interface answered (ProbeEvidence::interfaceSilent()).
// Out of line: the set of the probes that passed stays off the run's frame.
__attribute__((noinline)) bool EiCheckConsole::_nothingAnswers(const CheckResults& results) {
  Probes::Set passed = results.findings.ran;
  passed.remove(results.findings.failed);
  return ProbeEvidence::interfaceSilent(passed, results.findings.failed);
}

// The clock on the screen, a line for each of its checks, and how often it
// asks.
void EiCheckConsole::_printClock(const CheckResults& results) {
  const EiChecks::Clock& clock = results.clock;
  const EiChecks::Rate rate = EiChecks::rateOf(clock.ticks);
  eiPrintCheck(*this, TX("Clock bit clears on a read  "), clock.clears);
  eiPrintCheck(*this, TX("and is set within 30 ms     "), clock.sets);
  eiPrintCheck(*this, TX("The same at 37F0            "), clock.mirror);
  if (clock.keptAsked) {
    eiPrintCheck(*this, TX("Kept by 37E4, 37E8, 37EC    "), clock.kept);
    eiPrintCheck(*this, TX("Kept by 37C0 to 17E0        "), clock.decoded);
    eiPrintCheck(*this, TX("Kept by 3FE0, 77E0, B7E0    "), clock.highLines);
  }
  eiPrintCheck(*this, TX("INT* low when it asks       "), clock.intFollows);
  eiPrintCheck(*this, TX("INT* let go by the read     "), clock.intReleased);
  // As a check's row: below ConsoleFit::EI_ROW columns the label wrapped,
  // in one ink, and the word under it.
  const PackedText asks = TX("Asks ");
  const PackedText perSecond = TX(" times a second: ");
  const uint16_t rateInk = rate == EiChecks::Rate::RIGHT ? Ink::PASS : Ink::FAIL;
  if (ConsoleFit::eiRowOnOneLine(consoleColumns())) {
    printLabel(*this, asks, Ink::VALUE);
    print(clock.ticks);
    printLabel(*this, perSecond, rateInk);
  } else {
    setTextInk(*this);
    printWrapped(*this, Sentence().add(asks).add(clock.ticks).add(perSecond));
    print(F("  "));
    setInk(*this, rateInk);
  }
  println(rate == EiChecks::Rate::RIGHT    ? Text::outcomeWord(TestOutcome::PASS)
          : rate == EiChecks::Rate::NONE   ? F("never")
          : rate == EiChecks::Rate::ALWAYS ? F("INT* is held")
                                           : F("not 40"));
  // A line that is held, and the floppy controller asking on it.
  const uint8_t FLOPPY_ASKS = 0x40;
  const EiChecks::Status& requests = results.requests;
  if (rate == EiChecks::Rate::ALWAYS && (requests.driven & requests.value & FLOPPY_ASKS) != 0) {
    printWrappedIn(*this, Ink::TEXT, TX("The floppy controller asks (bit 6 of 37E0)."), 2);
  }
}

// The RAM, with the chips the log names, and each bank's write path.
void EiCheckConsole::_printRam(const CheckResults& results, RamIcNames::RamBanks names) {
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    eiPrintBank(*this, names, bank, results.banks[bank], results.paths[bank]);
  }
}

// What is shown, not judged: the status registers, the aliases of 37E0 and
// the RS-232 card, and where one answers what its E8 and EA say. 37E8's
// hundred reads and the overlap marker on the small panels only where they
// say more than that all is well.
void EiCheckConsole::_printShown(const CheckResults& results, Rs232Check::Verdict card,
                                 const char* cardBits) {
  const bool small = isSmallDisplay();
  eiPrintStatus(*this, TX("Printer 37E8: "), results.printer);
  const uint8_t differ = results.printerDiffers;
  if (differ != 0 || !small) {
    printLabelFor(*this, TX("100 reads, differ: "), differ != 0 ? Ink::WARN : Ink::VALUE,
                  ConsoleFit::digits(differ));
    println(differ);
  }
  eiPrintStatus(*this, TX("Floppy 37EC: "), results.floppy);
  eiPrintStatus(*this, TX("Requests 37E0: "), results.requests);
  const bool allAliases = results.aliases == EiAliases::ALL;
  printLabelled(*this, TX("37E1-37E3 as 37E0: "), Text::yesNo(allAliases),
                allAliases ? Ink::VALUE : Ink::WARN);
  printLabelled(*this, TX("RS-232 E8-EB: "),
                card == Rs232Check::Verdict::NO_CARD   ? TX("no card")
                : card == Rs232Check::Verdict::ANSWERS ? TX("a card answers")
                                                       : TX("answers oddly"),
                card == Rs232Check::Verdict::ODDLY ? Ink::WARN : Ink::VALUE);
  if (card == Rs232Check::Verdict::ANSWERS) {
    setTextInk(*this);
    printWrappedRam(*this, cardBits, 2);
  }
  if (results.overlapAsked) {
    const bool apart = EiWritePath::independent(results.overlap);
    if (!apart || !small) {
      printLabelled(*this, TX("4000, 8000 apart: "), Text::yesNo(apart),
                    apart ? Ink::VALUE : Ink::WARN);
    }
  }
}

Screen* EiCheckConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<ExpansionMenu>();
  }
  if (_mode == Mode::ASK) {
    if (action & BUTTON_SELECT) {
      // In place, shown by loop(). A RIGHT that has asked was asked about
      // the other answer: the next one asks again.
      _plug = !_plug;
      _start.close();
      _plugToShow = true;
      logInfo(TX("EI Writes: plug fitted=%u"), _plug ? 1u : 0u);
      return nullptr;
    }
    if (action & RIGHT_ANY) {
      const Confirm press = _start.press(millis(), pressIsDeliberate);
      if (press == Confirm::IGNORED) {
        return nullptr;  // the stick that asked, still held: it does not answer
      }
      if (press == Confirm::ASKED) {
        oneActionPerPress();  // the press that asked does not also answer
        logInfo(TX("EI Writes: asked, press RIGHT again to start"));
        char held[LineList::MAX_NAME_LENGTH + 1];
        if (HeldLineGate::heldLine(true, held)) {
          logWarn(TX("Bus: %s was found held, press again to drive it"), held);
        }
        notifyIfShown(*this, (const __FlashStringHelper*)EI_WRITES_AGAIN, ConfirmWindow::WINDOW_MS);
        if (isSmallDisplay()) {  // a console sends no notification there
          setInk(*this, Ink::PROMPT);
          println((const __FlashStringHelper*)EI_WRITES_AGAIN);
        }
        return nullptr;
      }
      return makeScreen<EiCheckConsole>(Mode::WRITES, _plug);
    }
    return nullptr;
  }
  return nullptr;
}

void EiCheckConsole::close() {
  closeLedOff(*this);
}
