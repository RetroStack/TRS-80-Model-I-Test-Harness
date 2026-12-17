#include "./HardwareDetectionConsole.h"

#include <Arduino.h>

#include "../AutoForward.h"
#include "../BusIo.h"
#include "../BusScope.h"
#include "../Buttons.h"
#include "../ConsoleAccess.h"
#include "../ConsoleFit.h"
#include "../ConsoleStyle.h"
#include "../CountOf.h"
#include "../Detection.h"
#include "../EdgePin39.h"
#include "../LedgerText.h"
#include "../Paging.h"
#include "../ProbeEvidence.h"
#include "../ProbeSoak.h"
#include "../Probes.h"
#include "../ScreenFactory.h"
#include "../SeenWorking.h"
#include "../Soak.h"
#include "../StatusLed.h"
#include "../TargetMemory.h"
#include "../Texts.h"
#include "../globals.h"
#include "./MainMenu.h"
#include "./common/RAMTestSuiteConsole.h"
#include "./diagnosis/DiagnosisConsole.h"

namespace {

// What the bus, the canary and the ledger call this test.
const __FlashStringHelper* detectionWho() {
  return F("hardware detection");
}

// A ROM whose sums are in no table, on the screen and in the log.
const __FlashStringHelper* detectionRomNotRecognised() {
  return F("not recognised");
}

// One part of detection in the log: PASS, or INCONCLUSIVE where it gave no
// answer.
const __FlashStringHelper* detectionAnswerWord(bool answered) {
  return Text::outcomeWord(answered ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);
}

}  // namespace

HardwareDetectionConsole::HardwareDetectionConsole(bool onRequest) : ConsoleScreen() {
  _probed = false;
  _busTrusted = true;
  _dramAssumed = false;
  _dram = Detection::DramSize();
  _lowerCase = Detection::LowerCaseProbe();
  _lowerCase.verdict = Detection::LowerCase::INCONCLUSIVE;
  _romType = nullptr;
  _is64Characters = true;
  _romDrives = false;
  _fittingBoards = RevisionHints::ALL;
  _quickProbes = 0;
  _quickProbesFailed = 0;
  _kept = true;
  _onRequest = onRequest;
  _ready = false;
  _soakRequested = false;

  setTitleF(ScreenName::hwDetection());

  if (_onRequest) {
    const __FlashStringHelper* buttons[] = {Hint::anyBack()};
    setButtonItemsF(buttons, countOf(buttons));
  } else {
    clearButtonItems();
  }
}

// The soak runs here and not in the button handler: it holds the bus until
// MENU is held.
void HardwareDetectionConsole::loop() {
  ConsoleScreen::loop();
  if (_soakRequested) {
    _soakRequested = false;
    _soak();
  }
  autoForwardIfDue(_autoForward, *this);  // last: the screen it asks for follows loop()
}

void HardwareDetectionConsole::_executeOnce() {
  StatusLed::working();
  // What it records depends on the target and the board, as the other tests'
  // START lines say.
  logInfo(TX("Detect: START from=%S target=%S board=%S"), _onRequest ? F("menu") : F("boot"),
          Globals.getTargetString(), Globals.getBoardRevisionString());

  // One bus takeover for both probes - taken again before anything is
  // written where the ROM canary does not agree (acquireTrusted()). Without
  // the bus nothing is probed and nothing that is stored changes.
  BusScope bus;
  _probed = acquireTrusted(bus, detectionWho(), _busTrusted);
  if (_probed) {
    // While the bus is held, one line of progress, completed once the probes
    // are done (conventions 2.5). Without the bus the refusal stands for it.
    setInk(*this, Ink::STEP);
    const PackedText done = TX(" done");
    const uint8_t used =
        printStep(*this, TX("Detecting hardware configuration..."), TX("Detecting..."), done);
    _lookForPrompt();  // before anything is written to video RAM
    _detectLowerCaseMod();
    _detectDRAMSize();
    if (!_busTrusted) {
      logWarn(TX("Detect: settings kept, ROM canary"));
    }
    _runQuickProbes();
    _readRegion();
    _hintAtRevision();
    // While the bus is held anyway: which ROMs these are, and the video mode.
    // Both are only reported - the set's name in the report too - and
    // neither decides whether detection was complete.
    _romType = Globals.rom.identifyROM();
    Globals.setRomSet(_romType);
    _is64Characters = Globals.cassette.is64CharacterMode();
    printStepResult(*this, used, done);
    bus.release();
    if (_onRequest) {
      // The results are read, not watched: a full page waits for a button
      // (in a run of all tests, or its time).
      setPagingMode(resultsPaging());
    }
    // A set that is not recognised is shown as a warning, and logged as one.
    const bool recognised = _romType != nullptr;
    logByOutcome(recognised ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE,
                 TX("Detect: ROM %S, character mode %u"),
                 recognised ? _romType : detectionRomNotRecognised(),
                 (unsigned int)(_is64Characters ? 64 : 32));
  }

  // Green only when every probe gave an answer; yellow when something could
  // not be determined and the screen says so. Without the bus there is no
  // verdict: nothing to report, and no result kept. Before the results, the
  // RESULT line too: a full page of them waits for a button, and the LED
  // and the log would wait with it.
  const bool complete = _probed && _busTrusted &&
                        _lowerCase.verdict != Detection::LowerCase::INCONCLUSIVE &&
                        _dram.sizeKB != 0;
  if (_probed) {
    keepOutcome(TestArea::DETECTION, complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);
  } else {
    keepNoOutcome(TestArea::DETECTION, NoVerdict::SKIPPED);
  }

  // What is set after this run, whether detection set it or left it. The
  // lines above this one in the log say what each probe read.
  if (!_probed) {
    logBusSkipped(F("Detect"));
  } else {
    if (!complete) {
      _logWhyInconclusive();
    }
    // One key a value: what answered, and what is set - "assumed" where it
    // is not a measurement: the fallback where nothing answered, or the bank
    // a fault ended the scan in.
    const __FlashStringHelper* lowerCase = Text::yesNo(Globals.getHasLowerCaseMod());
    const TestOutcome logged = complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE;
    logByOutcome(logged,
                 TX("Detect: RESULT %S board=%S lowerCase=%S dramDetected=%uKB dramSize=%uKB%S"),
                 Text::outcomeWord(logged), Globals.getBoardRevisionString(), lowerCase,
                 Globals.getDetectedDRAMSizeKB(), Globals.getDRAMSizeKB(), dramSizeAssumedText());
  }

  _displayResults(complete);

  println();
  _printPrompt();
  println();

  if (!_onRequest) {
    announceAutoForward(*this);
    _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
  }
  _ready = true;
}

Screen* HardwareDetectionConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (!_ready) {
    return nullptr;  // the run has not said what it found yet
  }
  // SELECT soaks where the prompt offers it, at the second press while a
  // line found held would be driven; any other button leads back.
  if ((action & BUTTON_SELECT) && _soaks()) {
    if (pressIsDeliberate() && _heldLineGate.ask(*this, 0, true) == HeldLineGate::Press::GO) {
      _soakRequested = true;  // loop() runs it
    }
    return nullptr;
  }
  if (action & BUTTON_ANY) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<MainMenu>();
  }

  return nullptr;
}

void HardwareDetectionConsole::close() {
  closeLedOff(*this);
}

// The probes themselves are in Detection.h, where the host tests run them
// against a model of the Model I's memory. Here they run on the machine,
// through Model1Io (BusIo.h).

// The ROM's prompt in video RAM, as the machine left it: for the diagnosis,
// the sign that the Z80 ran the ROM. Only read.
void HardwareDetectionConsole::_lookForPrompt() {
  Model1Io io;
  if (_busTrusted && SeenWorking::promptOnScreen(io)) {
    Globals.noteMachineRan(F("prompt on the screen"));
  }
}

// Which boards fit what has been seen of this one: pin 39, what the bus check
// found of RAS* and CAS*, and whether video RAM keeps bit 6. A hint, and a
// warning when the revision that is set is not among them. Nothing is set.
void HardwareDetectionConsole::_hintAtRevision() {
  const Diagnosis::Evidence& evidence = Globals.getEvidence();
  const uint8_t ras = Probes::id(Probes::CONTROL_NOT_HIGH, 0);
  const uint8_t cas = Probes::id(Probes::CONTROL_NOT_HIGH, 2);
  const RevisionHints::Signs signs = {
      _busTrusted && _romDrives,
      edgePin39IsLow(),
      evidence.ran(ras) && evidence.ran(cas),
      evidence.failed.has(ras) && evidence.failed.has(cas),
      _lowerCase.verdict != Detection::LowerCase::INCONCLUSIVE,
      _lowerCase.verdict == Detection::LowerCase::FITTED,
  };
  _fittingBoards = RevisionHints::fitting(signs);
  Globals.setFittingBoards(_fittingBoards);  // for Diagnosis on a board it has no table of
  char boards[RevisionHints::TEXT_SIZE];
  RevisionHints::describe(_fittingBoards, boards, sizeof(boards));
  if (_fittingBoards == 0) {
    strcpy_P(boards, PSTR("no board fits"));
  }
  logInfo(TX("Detect: revision hint: %s (answers=%u pin39low=%u rasCasHeld=%u/%u bit6=%u/%u)"),
          boards, signs.modelIAnswers, signs.pin39Low, signs.rasCasHeldHigh, signs.busChecked,
          signs.storesBit6, signs.videoKnown);
  if (RevisionHints::contradicts(Globals.getBoardRevision(), _fittingBoards)) {
    logWarn(TX("Detect: board revision is set to %S, which does not fit"),
            Globals.getBoardRevisionString());
  }
}

// Whether SELECT soaks: opened on request, after a run whose quick probes the
// ledger kept - the takeover trusted, and a target whose evidence counts.
bool HardwareDetectionConsole::_soaks() const {
  return _onRequest && _probed && _busTrusted && _kept;
}

// The quick probes, for the diagnosis. They run on what detection has just
// found: with or without a stored bit 6 in video RAM, and on as many banks
// of DRAM as answered.
void HardwareDetectionConsole::_runQuickProbes() {
  Probes::Findings findings;
  _askQuickProbes(findings);
  _quickProbes = (uint8_t)(_quickProbes + findings.ran.count());
  _quickProbesFailed = (uint8_t)(_quickProbesFailed + findings.failed.count());
  if (_busTrusted) {
    _kept = Globals.recordEvidence(findings, detectionWho(), TestArea::DETECTION);
  } else {
    // A takeover that reads the ROM differently says nothing about a part.
    logWarn(TX("Detect: quick probes not kept, ROM canary (%u of %u failed)"), _quickProbesFailed,
            _quickProbes);
  }
}

// One round of the quick probes, as far as they hold for this board: for the
// run, and for each lap of the soak.
void HardwareDetectionConsole::_askQuickProbes(Probes::Findings& findings) {
  Model1Io io;
  findings.clear();
  Probes::probeDecoding(io, findings,
                        familyOf(Globals.getBoardRevision()) == BoardFamily::JAPANESE);
  Probes::probeVideoRam(
      io, storesVideoBit6(Globals.getBoardRevision(), Globals.getHasLowerCaseMod()), findings);
  // A bank is 16K. A machine with less - 4K, of other chips, with fewer
  // address lines - is not what the probe was made for and is left out;
  // with none found, the first bank is asked all the same, and says why.
  // A bank a faulty chip ended the size scan in is asked too.
  const uint16_t sizeKB = Detection::dramPresentKB(_dram);
  if (sizeKB == 0 || sizeKB >= 16) {
    uint8_t banks = (uint8_t)(sizeKB / 16);
    banks = banks == 0 ? 1 : (banks > Probes::DRAM_BANKS ? Probes::DRAM_BANKS : banks);
    for (uint8_t bank = 0; bank < banks; bank++) {
      Probes::probeDram(io, bank, findings);
    }
  }
  Probes::probeModePort(io, findings);
  // The probe writes port FF with bit 7, the character generator's select,
  // clear: where B was written, it is written again.
  if (Globals.getCharGenWritten() == CharGen::B) {
    Globals.cassette.setCharGenB();
  }
  Probes::probeKeyboardAtRest(io, findings);
  // As it was read, for the revision hint: the ledger does not keep it on a
  // Japanese board.
  _romDrives = !findings.failed.has(Probes::id(Probes::ROM_DRIVEN));
  // Counted, shown and kept as far as they hold for this board.
  ProbeEvidence::keepForBoard(Globals.getBoardRevision(), Globals.getHasLowerCaseMod(), findings);
}

// Where the buttons lead once the run has said what it found, in the prompt
// and the footer: SELECT soaks where it can (_soaks()).
void HardwareDetectionConsole::_printPrompt() {
  if (!_soaks()) {
    printPrompt(*this, Text::pressForWayBack());
    return;
  }
  printPromptOr(*this, TX("SELECT: soak the quick probes."));
  const __FlashStringHelper* buttons[] = {Hint::anyBack(), F("SEL:Soak")};
  showHints(*this, buttons, countOf(buttons));
}

// SELECT's soak, for a fault that comes when the machine is warm, or now and
// then: the quick probes lap after lap in one takeover with the refresh
// running, as the RAM suites hold the bus, until MENU is held between two
// laps. Asked only of a takeover the canary trusts, and asked again at the
// end: a takeover it does not trust keeps nothing. The laps ask what the run
// found - its banks, its lower-case reading - and set nothing. The log says
// how many probes have failed when one fails for the first time, and at the
// end which; the ledger then takes what passed and what failed, two lines
// (ProbeSoak.h). There is no verdict: the LED goes out, and the run's
// verdict stays where it is kept. Not inlined: loop() calls it.
__attribute__((noinline)) void HardwareDetectionConsole::_soak() {
  Paging::newPage(*this);
  // A full page is cleared and the laps go on: no page waits with the bus
  // held.
  setAutoClearPaging(*this);
  setInk(*this, Ink::STEP);
  const PackedText label = TX("Soaking...");
  const PackedText done = TX(" done");
  const uint8_t used = printStep(*this, label, label, done);
  BusScope bus;
  bool trusted = false;
  const bool taken = acquireTrusted(bus, detectionWho(), trusted);
  bool kept = taken && trusted;
  if (kept) {
    StatusLed::working();
    // Held for as long as the operator likes: a panel without a footer says
    // in the title how to stop it, until the bus is back.
    cueInTitle(*this, Hint::holdToStop());
    showOneHint(*this, Hint::holdToStop());
    ProbeSoak::Run& run = _soakRun;
    run.clear();
    const unsigned long startedAt = millis();
    do {
      _askQuickProbes(run.lap);
      const uint32_t soakMs = millis() - startedAt;
      run.lapEnded(soakMs);
      if (!run.lap.failed.empty()) {
        logWarn(TX("Detect: SOAK lap %u, %u failing"), run.laps.done, run.gathered.failed.count());
      }
    } while (!menuHeld());
    kept = busCanaryAgrees(detectionWho(), true);
    bus.release();
    StatusLed::off();  // no verdict: the run's stays where it is kept
    cueInTitle(*this, ScreenName::hwDetection());
    printStepResult(*this, used, done);
    char names[LedgerText::FAILURE_SIZE + 5];
    LedgerText::failures(run.gathered.failed, names, sizeof(names));
    if (names[0] == '\0') {
      names[0] = '-';
      names[1] = '\0';
    }
    logInfo(TX("Detect: SOAK laps=%u failing=%s"), run.laps.done, names);
    if (kept) {
      run.gathered.passes(run.lap);
      Globals.recordEvidence(run.lap, detectionWho(), TestArea::DETECTION);
      run.gathered.failures(run.lap);
      Globals.recordEvidence(run.lap, detectionWho(), TestArea::DETECTION);
    }
    waitForMenuRelease();  // the press that ended the soak does not also leave the screen

    // Read, not watched: a full page of it waits for a button.
    setPagingMode(PAGING_WAIT_BUTTON);
    RAMTestSuiteConsole::printLaps(*this, run.laps, true);
    if (kept && !run.gathered.failed.empty()) {
      printWrappedIn(*this, Ink::WARN, TX("Quick probes found faults: Diagnosis names the parts."));
    }
  } else {
    bus.release();
    println();
  }
  if (!taken) {
    printBusRefused(*this);
  } else if (!kept) {
    printWrappedIn(*this, Ink::WARN, busUnreliableText());
  }
  println();
  _printPrompt();
}

// Between the ROM and the keyboard, and the edges around it: in the log
// and on the screen, not judged (Detection.h).
void HardwareDetectionConsole::_readRegion() {
  Model1Io io;
  Detection::readRegion(io, familyOf(Globals.getBoardRevision()) == BoardFamily::JAPANESE, _region);
  logInfo(TX("Detect: gap %04X-37DF changing=%u at=%04X edges %04X=%02X %04X=%02X "
             "37DF=%02X 3C00=%02X 3FFF=%02X"),
          _region.first, _region.changing, _region.changedAt, (uint16_t)(_region.first - 1),
          _region.romEnd, _region.first, _region.gapFirst, _region.gapLast, _region.videoFirst,
          _region.videoLast);
}

// Which of the three made the run inconclusive, each as that part's own
// verdict: the lower-case probe, the DRAM scan (nothing answered) and the ROM
// canary (the takeover is not trusted).
void HardwareDetectionConsole::_logWhyInconclusive() const {
  logWarn(TX("Detect: inconclusive: lowerCaseProbe=%S dramScan=%S canary=%S"),
          detectionAnswerWord(_lowerCase.verdict != Detection::LowerCase::INCONCLUSIVE),
          detectionAnswerWord(_dram.sizeKB != 0), detectionAnswerWord(_busTrusted));
}

void HardwareDetectionConsole::_detectLowerCaseMod() {
  Model1Io io;
  _lowerCase = Detection::lowerCaseMod(io);

  // A reading replaces the stored setting; no reading leaves it alone, and
  // neither does one from a takeover the ROM canary rejects.
  const bool fitted = _lowerCase.verdict == Detection::LowerCase::FITTED;
  if (_busTrusted && _lowerCase.verdict != Detection::LowerCase::INCONCLUSIVE) {
    Globals.setHasLowerCaseMod(fitted);
  }

  if (_lowerCase.verdict == Detection::LowerCase::INCONCLUSIVE) {
    logWarn(TX("Detect: lower-case mod inconclusive (3C00: 00 read %02X, 60 read %02X)"),
            _lowerCase.readAfter00, _lowerCase.readAfter60);
  } else {
    logInfo(TX("Detect: lower-case mod %S (3C00: 00 read %02X, 60 read %02X)"),
            fitted ? F("fitted") : F("not fitted"), _lowerCase.readAfter00, _lowerCase.readAfter60);
  }
}

void HardwareDetectionConsole::_detectDRAMSize() {
  Model1Io io;
  _dram = Detection::dramSize(io);

  // The detected size is what was measured, including "none" - where the
  // ROM canary trusts the takeover.
  if (_busTrusted) {
    Globals.setDetectedDRAMSizeKB(_dram.sizeKB);
  }

  if (_dram.endAddress != 0) {
    // What ended the scan: the first block that did not return what was
    // written to it.
    logInfo(TX("Detect: DRAM scan ended at %04X (wrote %02X/%02X, read %02X/%02X)"),
            _dram.endAddress, _dram.wroteFirst, _dram.wroteSecond, _dram.readFirst,
            _dram.readSecond);
  }

  // The configured size is the operator's once they have chosen it
  // (DRAMMenu). Until then every detection sets it: to what is there, the
  // bank a faulty chip ended the scan in included - and when nothing
  // answered to 16 KB, the standard machine, so that the DRAM tests can
  // still be run and show what is wrong. What the scan did not measure is
  // an assumption and is shown as one. A takeover the ROM canary rejects
  // sets nothing: the size stays, assumed or not, as it was.
  _dramAssumed = false;
  if (!_busTrusted) {
    _dramAssumed = dramSizeAssumed();
  } else if (!Globals.isDRAMSizeChosen()) {
    const Detection::ConfiguredDram configured = Detection::configuredDram(_dram);
    Globals.setDRAMSizeKB(configured.sizeKB);
    _dramAssumed = configured.assumed;
  }

  // Memory that answers with a bit or two wrong ends the scan like no memory
  // at all, and calls for the opposite: a chip, not the power.
  const uint8_t faulty = Detection::dramFaultyBits(_dram);
  if (faulty != 0) {
    logWarn(TX("Detect: DRAM at %04X answers with bits %02X wrong - a chip or a data line, run the "
               "DRAM tests"),
            _dram.endAddress, faulty);
  }
  // Memory that repeats a block below it is an address that does not reach
  // the chips, not a wrong bit.
  const uint16_t repeats = Detection::dramRepeatOf(_dram);
  if (repeats != 0) {
    logWarn(TX("Detect: DRAM at %04X repeats %04X - an address line or the multiplexer, run the "
               "DRAM tests"),
            _dram.endAddress, repeats);
  }
  if (_dram.sizeKB != 0) {
    logInfo(TX("Detect: DRAM %uKB"), _dram.sizeKB);
    // Judged by the table of a board alone (TargetMemory.h): said, so that
    // an interface Target did not see is looked for.
    if (Target::boardAloneAbove16K(Globals.getTarget(), _dram.sizeKB)) {
      logWarn(TX("Detect: memory above 16K, Target says no interface"));
    }
  } else if (faulty == 0) {
    logWarn(TX("Detect: no DRAM answered at 4000 - check Model I power and connector"));
  }
}

void HardwareDetectionConsole::_displayResults(bool complete) {
  println();
  // The verdict first (conventions 2.1), about the settings. Quick probes
  // that failed are the ledger's and leave it as it is, but they are said
  // under it, where a small panel shows them: further down they are pages
  // away. Without the bus there is no verdict: the refusal below says why.
  if (_probed) {
    printVerdict(*this, complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);
    printWrapped(*this,
                 complete ? TX("The settings were read.") : TX("Not every setting could be read."));
    if (_quickProbesFailed != 0) {
      printWrappedIn(*this, Ink::WARN,
                     _kept ? TX("Quick probes found faults: Diagnosis names the parts.")
                           : TX("Quick probes found faults."));
    }
    println();
  }
  printLineIn(*this, Ink::STEP, TX("DETECTED"));

  // The board revision cannot be detected from the expansion connector. It is
  // the operator's setting, shown as such and never changed here. Each
  // label's value goes under it where the two do not fit (printLabelled()).
  const __FlashStringHelper* board = Globals.getBoardRevisionString();
  const bool boardSet = Globals.getBoardRevision() != BoardRevision::UNKNOWN;
  const PackedText manual = TX(" (manual)");
  printLabelFor(*this, TX("Board Rev: "), Ink::VALUE,
                (uint8_t)(strlen_P((PGM_P)board) + (boardSet ? textLength(manual) : 0)));
  print(board);
  if (!boardSet) {
    println();
    printWrappedIn(*this, Ink::TEXT, TX("Set Board Rev in the main menu."), 2);
  } else {
    printLine(*this, manual);
  }
  // What it looks like from here: a hint, with its other explanations in
  // the guide. No line when nothing is ruled out.
  if (_probed && RevisionHints::narrows(_fittingBoards)) {
    char boards[RevisionHints::TEXT_SIZE];
    RevisionHints::describe(_fittingBoards, boards, sizeof(boards));
    const bool wrong = RevisionHints::contradicts(Globals.getBoardRevision(), _fittingBoards);
    setInk(*this, wrong || _fittingBoards == 0 ? Ink::WARN : Ink::TEXT);
    if (_fittingBoards == 0) {
      printWrapped(*this, TX("Pin 39 and RAS*, CAS* fit no board together: see Bus Check."), 2);
    } else {
      printWrapped(
          *this,
          Sentence().add(wrong ? TX("does not fit: looks like ") : TX("looks like ")).add(boards),
          2);
    }
  }

  if (!_probed) {
    printBusRefused(*this);
    printWrapped(*this, TX("Nothing was probed. Settings kept."));
  } else {
    // What was read, and what is kept where it was not stored.
    const PackedText lowerCase = TX("Lowercase Mod: ");
    if (_lowerCase.verdict == Detection::LowerCase::INCONCLUSIVE) {
      printLabelled(*this, lowerCase, TX("INCONCLUSIVE"), Ink::WARN);
    } else {
      printLabelled(*this, lowerCase,
                    Text::yesNo(_lowerCase.verdict == Detection::LowerCase::FITTED), Ink::VALUE);
    }
    if (_lowerCase.verdict == Detection::LowerCase::INCONCLUSIVE || !_busTrusted) {
      setInk(*this, Ink::VALUE);
      printText(*this, TX("  keeping: "));
      println(Text::yesNo(Globals.getHasLowerCaseMod()));
    }

    printLabel(*this, TX("DRAM Detected: "), _dram.sizeKB == 0 ? Ink::FAIL : Ink::VALUE);
    if (_dram.sizeKB == 0) {
      printLine(*this, TX("none"));
    } else {
      print(_dram.sizeKB);
      println(F("KB"));
      if (Target::boardAloneAbove16K(Globals.getTarget(), _dram.sizeKB)) {
        printWrappedIn(*this, Ink::WARN, TX("Memory above 16K, Target says no interface."), 2);
      }
    }
    // Where the scan ended there is memory, with a fault: the size above is
    // not the whole story, and the DRAM tests name the chip - or the cells
    // of a block below answer there too: "6000 repeats 4000".
    const uint8_t faulty = Detection::dramFaultyBits(_dram);
    const uint16_t repeats = Detection::dramRepeatOf(_dram);
    if (faulty != 0 || repeats != 0) {
      setInk(*this, Ink::WARN);
      print(F("  "));
      printHex(*this, _dram.endAddress, 4);
      if (faulty != 0) {
        // "  8000 answers, wrong bits 0x08": on 21 columns the bits go under
        // the address.
        const PackedText answers = TX(" answers, ");
        const PackedText bits = TX("wrong bits 0x");
        printText(*this, answers);
        breakForValue(*this, (uint8_t)(2 + 4 + textLength(answers)),
                      (uint8_t)(textLength(bits) + 2));
        printText(*this, bits);
        printHex(*this, faulty, 2);
      } else {
        printText(*this, TX(" repeats "));
        printHex(*this, repeats, 4);
      }
      println();
    }

    // What the quick probes found is the diagnosis's to explain: the line
    // under the verdict says so.
    const PackedText probes = TX("Quick probes: ");
    if (_quickProbesFailed == 0) {
      const PackedText passed = TX(" passed");
      printLabelFor(*this, probes, Ink::PASS,
                    (uint8_t)(ConsoleFit::digits(_quickProbes) + textLength(passed)));
      print(_quickProbes);
      printLine(*this, passed);
    } else {
      const PackedText of = TX(" of ");
      const PackedText failed = TX(" failed");
      printLabelFor(*this, probes, Ink::FAIL,
                    (uint8_t)(ConsoleFit::digits(_quickProbesFailed) + textLength(of) +
                              ConsoleFit::digits(_quickProbes) + textLength(failed)));
      print(_quickProbesFailed);
      printText(*this, of);
      print(_quickProbes);
      printLine(*this, failed);
    }
    if (!_kept) {
      printWrappedIn(*this, Ink::WARN, Text::notKeptForDiagnosis());
    }

    // Shown, not judged: between the ROM and the keyboard, and its edges.
    setTextInk(*this);
    printHex(*this, _region.first, 4);
    const PackedText gap = TX("-37DF: ");
    printText(*this, gap);
    setInk(*this, _region.changing == 0 ? Ink::VALUE : Ink::WARN);
    if (_region.changing == 0) {
      printLine(*this, TX("quiet"));
    } else {
      const PackedText change = TX(" of 16 change");
      breakForValue(*this, (uint8_t)(4 + textLength(gap)),
                    (uint8_t)(ConsoleFit::digits(_region.changing) + textLength(change)));
      print(_region.changing);
      printLine(*this, change);
    }
    const Detection::Edges edges =
        Detection::edgesOf(_region, familyOf(Globals.getBoardRevision()) == BoardFamily::JAPANESE);
    printLabelled(*this, TX("Edges: "),
                  edges == Detection::Edges::AS_EXPECTED ? TX("as on a stock board")
                  : edges == Detection::Edges::ODD       ? TX("odd, see log")
                                                         : TX("not judged"),
                  edges == Detection::Edges::ODD ? Ink::WARN : Ink::VALUE);

    // Not settings, and not part of the result: what else the machine is.
    printLabelled(*this, TX("ROM: "), _romType != nullptr ? _romType : detectionRomNotRecognised(),
                  _romType != nullptr ? Ink::VALUE : Ink::WARN);
    printLabel(*this, TX("Char Mode: "), Ink::VALUE);
    println(_is64Characters ? F("64") : F("32"));

    if (!_busTrusted) {
      // What was found is shown and not stored; that it may be wrong is said,
      // and the result is not a pass.
      printWrappedIn(*this, Ink::WARN, busUnreliableText());
      printWrappedIn(*this, Ink::WARN, TX("Settings kept: nothing read here is stored."));
    }
  }

  // Configured size can differ from detected once the operator overrides it
  // in DRAMMenu.
  const PackedText configured = TX("DRAM Configured: ");
  const uint16_t sizeKB = Globals.getDRAMSizeKB();
  if (sizeKB == 0) {
    printLabelled(*this, configured, TX("not set"), Ink::VALUE);
  } else {
    const __FlashStringHelper* unit = _dramAssumed ? F("KB (assumed)") : F("KB");
    printLabelFor(*this, configured, Ink::VALUE,
                  (uint8_t)(ConsoleFit::digits(sizeKB) + strlen_P((PGM_P)unit)));
    print(sizeKB);
    println(unit);
  }
}
