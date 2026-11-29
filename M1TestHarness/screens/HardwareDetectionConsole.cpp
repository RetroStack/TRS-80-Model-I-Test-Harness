#include "./HardwareDetectionConsole.h"

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>
#include <utils.h>

#include "../AutoForward.h"
#include "../BusScope.h"
#include "../ConsoleStyle.h"
#include "../CountOf.h"
#include "../Detection.h"
#include "../EdgePin39.h"
#include "../ProbeEvidence.h"
#include "../Probes.h"
#include "../ScreenFactory.h"
#include "../SeenWorking.h"
#include "../StatusLed.h"
#include "../Texts.h"
#include "../globals.h"
#include "./MainMenu.h"
#include "./diagnosis/DiagnosisConsole.h"

namespace {

// The size the DRAM tests are set up for when no DRAM answered and the
// operator has not chosen one: the standard machine.

}  // namespace

HardwareDetectionConsole::HardwareDetectionConsole(bool onRequest) : ConsoleScreen() {
  _probed = false;
  _busTrusted = true;
  _dramAssumed = false;
  _dram = Detection::DramSize();
  _lowerCase = Detection::LowerCaseProbe();
  _lowerCase.verdict = Detection::LowerCase::Inconclusive;
  _romType = nullptr;
  _is64Characters = true;
  _romDrives = false;
  _fittingBoards = RevisionHints::ALL;
  _quickProbes = 0;
  _quickProbesFailed = 0;
  _kept = true;
  _onRequest = onRequest;

  setTitleF(F("HW Detection"));

  if (_onRequest) {
    const __FlashStringHelper* buttons[] = {Hint::back()};
    setButtonItemsF(buttons, countOf(buttons));
  } else {
    clearButtonItems();
  }
}

void HardwareDetectionConsole::loop() {
  ConsoleScreen::loop();
  autoForwardIfDue(_autoForward, *this);  // may delete this screen: keep it last
}

void HardwareDetectionConsole::_executeOnce() {
  setInk(*this, Ink::STEP);
  printWrapped(*this, F("Detecting hardware configuration..."));

  StatusLed::working();
  Globals.logger.infoF(F("Detect: START"));

  // One bus takeover for both probes. Without the bus nothing is probed and
  // nothing that is stored changes.
  BusScope bus;
  _probed = bus.acquire(F("hardware detection"));
  if (_probed) {
    _busTrusted = busCanaryAgrees(F("hardware detection"));
    _lookForPrompt();  // before anything is written to video RAM
    _detectLowerCaseMod();
    _detectDRAMSize();
    _runQuickProbes();
    _hintAtRevision();
    // While the bus is held anyway: which ROMs these are, and the video mode.
    // Both are only reported. Nothing is stored, and neither decides whether
    // detection was complete.
    _romType = Globals.rom.identifyROM();
    _is64Characters = Globals.cassette.is64CharacterMode();
    bus.release();
    if (_onRequest) {
      // The results are read, not watched: a full page waits for a button.
      setPagingMode(PAGING_WAIT_BUTTON);
    }
    // A set that is not recognised is shown as a warning, and logged as one.
    if (_romType != nullptr) {
      Globals.logger.infoF(F("Detect: ROM %S, character mode %u"), _romType,
                           (unsigned int)(_is64Characters ? 64 : 32));
    } else {
      Globals.logger.warnF(F("Detect: ROM %S, character mode %u"), F("not recognised"),
                           (unsigned int)(_is64Characters ? 64 : 32));
    }
  }

  // Green only when every probe gave an answer; yellow when something could
  // not be determined and the screen says so. Without the bus there is no
  // verdict: nothing to report, and no result kept. Before the results: a
  // full page of them waits for a button, and the LED would wait with it.
  const bool complete = _probed && _busTrusted &&
                        _lowerCase.verdict != Detection::LowerCase::Inconclusive &&
                        _dram.sizeKB != 0;
  if (_probed) {
    StatusLed::show(complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);
    Globals.setLastOutcome(TestArea::DETECTION,
                           complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);
  } else {
    StatusLed::off();
    Globals.clearLastOutcome(TestArea::DETECTION);
  }

  _displayResults(complete);

  // What is set after this run, whether detection set it or left it. The
  // lines above this one in the log say what each probe read.
  if (!_probed) {
    Globals.logger.errF(F("Detect: RESULT SKIPPED bus not available"));
  } else {
    // One key a value: what answered, and what is set - "assumed" where
    // nothing answered and the size is the fallback, not a measurement.
    const __FlashStringHelper* format =
        F("Detect: RESULT %S board=%S lowerCase=%S dramDetected=%uKB dramSize=%uKB%S");
    const __FlashStringHelper* lowerCase = Globals.getHasLowerCaseMod() ? F("Yes") : F("No");
    if (complete) {
      Globals.logger.infoF(
          format, Text::outcomeWord(TestOutcome::PASS), Globals.getBoardRevisionString(), lowerCase,
          Globals.getDetectedDRAMSizeKB(), Globals.getDRAMSizeKB(), dramSizeAssumedText());
    } else {
      Globals.logger.warnF(format, Text::outcomeWord(TestOutcome::INCONCLUSIVE),
                           Globals.getBoardRevisionString(), lowerCase,
                           Globals.getDetectedDRAMSizeKB(), Globals.getDRAMSizeKB(),
                           dramSizeAssumedText());
    }
  }

  setInk(*this, Ink::TEXT);
  println();
  printWrapped(*this, Text::pressForMainMenu());
  println();

  if (!_onRequest) {
    announceAutoForward(*this);
    _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
  }
}

Screen* HardwareDetectionConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_ANY) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<MainMenu>();
  }

  return nullptr;
}

void HardwareDetectionConsole::close() {
  StatusLed::off();
  ConsoleScreen::close();
}

// The probes themselves are in Detection.h, where the host tests run them
// against a model of the Model I's memory. Here they run on the machine.
struct HardwareDetectionConsole::Io {
  uint8_t read(uint16_t address) {
    return Model1.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    Model1.writeMemory(address, value);
  }
  void pause(uint32_t ms) {
    delay(ms);
  }
  // For the quick probes (Probes.h). The library's readIO() samples the
  // data bus right after IN* falls (docs/constraints.md, section 16), and
  // the ledger judges port FF by this read. It is the same cycle with the
  // wait readMemory() has before it samples, 772 ns; whether a board needs
  // that long or longer has not been measured (TODO). Interrupts are off
  // for about a microsecond, as in every library cycle.
  uint8_t in(uint8_t port) {
    const uint8_t oldSREG = SREG;
    noInterrupts();
    Model1LowLevel::writeAddressBus(port);
    Model1LowLevel::writeIN(LOW);
    Model1LowLevel::writeMUX(HIGH);
    Model1LowLevel::writeCAS(LOW);
    asmWait(3);
    const uint8_t data = Model1LowLevel::readDataBus();
    Model1LowLevel::writeCAS(HIGH);
    Model1LowLevel::writeIN(HIGH);
    Model1LowLevel::writeMUX(LOW);
    SREG = oldSREG;
    return data;
  }
  void out(uint8_t port, uint8_t value) {
    Model1.writeIO(port, value);
  }
  // What an undriven data line reads next. Between two cycles the pins are
  // inputs: they drive the value for two instructions - a line with nothing
  // on it keeps that as its charge - and are inputs again, with their
  // pull-ups on for the 1 bits. Nothing on the Model I drives the data bus
  // between cycles while RAS* is high, and no refresh cycle, which pulls
  // RAS* low with the address as the last cycle left it (section 24), can
  // fall into those two instructions.
  void pull(uint8_t value) {
    const uint8_t oldSREG = SREG;
    noInterrupts();
    Model1LowLevel::writeDataBus(value);
    Model1LowLevel::configWriteDataBus(0xFF);
    Model1LowLevel::configWriteDataBus(0x00);
    SREG = oldSREG;
  }
};

// The ROM's prompt in video RAM, as the machine left it: for the diagnosis,
// the sign that the Z80 ran the ROM. Only read.
void HardwareDetectionConsole::_lookForPrompt() {
  Io io;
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
      _lowerCase.verdict != Detection::LowerCase::Inconclusive,
      _lowerCase.verdict == Detection::LowerCase::Fitted,
  };
  _fittingBoards = RevisionHints::fitting(signs);
  Globals.setFittingBoards(_fittingBoards);  // for Diagnosis on a board it has no table of
  char boards[RevisionHints::TEXT_SIZE];
  RevisionHints::describe(_fittingBoards, boards, sizeof(boards));
  if (_fittingBoards == 0) {
    strcpy_P(boards, PSTR("no board fits"));
  }
  Globals.logger.infoF(
      F("Detect: revision hint: %s (answers=%u pin39low=%u rasCasHeld=%u/%u bit6=%u/%u)"), boards,
      signs.modelIAnswers, signs.pin39Low, signs.rasCasHeldHigh, signs.busChecked, signs.storesBit6,
      signs.videoKnown);
  if (RevisionHints::contradicts(Globals.getBoardRevision(), _fittingBoards)) {
    Globals.logger.warnF(F("Detect: board revision is set to %S, which does not fit"),
                         Globals.getBoardRevisionString());
  }
}

// The quick probes, for the diagnosis. They run on what detection has just
// found: with or without a stored bit 6 in video RAM, and on as many banks
// of DRAM as answered.
void HardwareDetectionConsole::_runQuickProbes() {
  Io io;
  Probes::Findings findings;
  findings.clear();
  Probes::probeDecoding(io, findings);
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
  // Counted, shown and kept as far as they hold for this board.
  ProbeEvidence::keepForBoard(Globals.getBoardRevision(), Globals.getHasLowerCaseMod(), findings);

  _romDrives = !findings.failed.has(Probes::id(Probes::ROM_DRIVEN));
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    _quickProbes = (uint8_t)(_quickProbes + (findings.ran.has(probe) ? 1 : 0));
    _quickProbesFailed = (uint8_t)(_quickProbesFailed + (findings.failed.has(probe) ? 1 : 0));
  }
  if (_busTrusted) {
    _kept = Globals.recordEvidence(findings, F("hardware detection"), TestArea::DETECTION);
  } else {
    // A takeover that reads the ROM differently says nothing about a part.
    Globals.logger.warnF(F("Detect: quick probes not kept, ROM canary (%u of %u failed)"),
                         _quickProbesFailed, _quickProbes);
  }
}

void HardwareDetectionConsole::_detectLowerCaseMod() {
  Io io;
  _lowerCase = Detection::lowerCaseMod(io);

  // A reading replaces the stored setting; no reading leaves it alone.
  if (_lowerCase.verdict == Detection::LowerCase::Fitted) {
    Globals.setHasLowerCaseMod(true);
  } else if (_lowerCase.verdict == Detection::LowerCase::Stock) {
    Globals.setHasLowerCaseMod(false);
  }

  if (_lowerCase.verdict == Detection::LowerCase::Inconclusive) {
    Globals.logger.warnF(
        F("Detect: lower-case mod inconclusive (3C00: 00 read %02X, 60 read %02X)"),
        _lowerCase.readAfter00, _lowerCase.readAfter60);
  } else {
    Globals.logger.infoF(F("Detect: lower-case mod %S (3C00: 00 read %02X, 60 read %02X)"),
                         Globals.getHasLowerCaseMod() ? F("fitted") : F("not fitted"),
                         _lowerCase.readAfter00, _lowerCase.readAfter60);
  }
}

void HardwareDetectionConsole::_detectDRAMSize() {
  Io io;
  _dram = Detection::dramSize(io);

  // The detected size is what was measured, including "none".
  Globals.setDetectedDRAMSizeKB(_dram.sizeKB);

  if (_dram.endAddress != 0) {
    // What ended the scan: the first block that did not return what was
    // written to it.
    Globals.logger.infoF(F("Detect: DRAM scan ended at %04X (wrote %02X/%02X, read %02X/%02X)"),
                         _dram.endAddress, _dram.wroteFirst, _dram.wroteSecond, _dram.readFirst,
                         _dram.readSecond);
  }

  // The configured size is the operator's once they have chosen it
  // (DRAMMenu). Until then every detection sets it: to what is there, the
  // bank a faulty chip ended the scan in included - and when nothing
  // answered to 16 KB, the standard machine, so that the DRAM tests can
  // still be run and show what is wrong. What the scan did not measure is
  // an assumption and is shown as one.
  _dramAssumed = false;
  if (!Globals.isDRAMSizeChosen()) {
    const Detection::ConfiguredDram configured = Detection::configuredDram(_dram);
    Globals.setDRAMSizeKB(configured.sizeKB);
    _dramAssumed = configured.assumed;
  }

  // Memory that answers with a bit or two wrong ends the scan like no memory
  // at all, and calls for the opposite: a chip, not the power.
  const uint8_t faulty = Detection::dramFaultyBits(_dram);
  if (faulty != 0) {
    Globals.logger.warnF(
        F("Detect: DRAM at %04X answers with bits %02X wrong - a chip or a data line, run the "
          "DRAM tests"),
        _dram.endAddress, faulty);
  }
  if (_dram.sizeKB != 0) {
    Globals.logger.infoF(F("Detect: DRAM %u KB"), _dram.sizeKB);
  } else if (faulty == 0) {
    Globals.logger.warnF(F("Detect: no DRAM answered at 4000 - check Model I power and connector"));
  }
}

void HardwareDetectionConsole::_displayResults(bool complete) {
  println();
  setInk(*this, Ink::STEP);
  println(F("DETECTED"));

  // The board revision cannot be detected from the expansion connector. It is
  // the operator's setting, shown as such and never changed here.
  setInk(*this, Ink::TEXT);
  print(F("Board Rev: "));
  setInk(*this, Ink::VALUE);
  print(Globals.getBoardRevisionString());
  if (Globals.getBoardRevision() == BoardRevision::UNKNOWN) {
    println();
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("Set Board Rev in the main menu."), 2);
  } else {
    println(F(" (manual)"));
  }
  // What it looks like from here: a hint, with its other explanations in
  // the guide. No line when nothing is ruled out.
  if (_probed && RevisionHints::narrows(_fittingBoards)) {
    char boards[RevisionHints::TEXT_SIZE];
    RevisionHints::describe(_fittingBoards, boards, sizeof(boards));
    const bool wrong = RevisionHints::contradicts(Globals.getBoardRevision(), _fittingBoards);
    setInk(*this, wrong || _fittingBoards == 0 ? Ink::WARN : Ink::TEXT);
    if (_fittingBoards == 0) {
      printWrapped(*this, F("Pin 39 and RAS*, CAS* fit no board together: see Bus Check."), 2);
    } else {
      print(wrong ? F("  does not fit: looks like ") : F("  looks like "));
      println(boards);
    }
  }

  if (!_probed) {
    printBusRefused(*this);
    printWrapped(*this, F("Nothing was probed. Settings kept."));
  } else {
    setInk(*this, Ink::TEXT);
    print(F("Lowercase Mod: "));
    if (_lowerCase.verdict == Detection::LowerCase::Inconclusive) {
      setInk(*this, Ink::WARN);
      println(F("inconclusive"));
      setInk(*this, Ink::VALUE);
      print(F("  keeping: "));
      println(Globals.getHasLowerCaseMod() ? F("Yes") : F("No"));
    } else {
      setInk(*this, Ink::VALUE);
      println(Globals.getHasLowerCaseMod() ? F("Yes") : F("No"));
    }

    setInk(*this, Ink::TEXT);
    print(F("DRAM Detected: "));
    if (_dram.sizeKB == 0) {
      setInk(*this, Ink::FAIL);
      println(F("none"));
    } else {
      setInk(*this, Ink::VALUE);
      print(_dram.sizeKB);
      println(F("KB"));
    }
    // Where the scan ended there is memory, with a fault: the size above is
    // not the whole story, and the DRAM tests name the chip.
    const uint8_t faulty = Detection::dramFaultyBits(_dram);
    if (faulty != 0) {
      setInk(*this, Ink::WARN);
      print(F("  "));
      printHex(*this, _dram.endAddress, 4);
      print(F(" answers, wrong bits "));
      printHex(*this, faulty, 2);
      println();
    }

    // What the quick probes found is the diagnosis's to explain.
    setInk(*this, Ink::TEXT);
    print(F("Quick probes: "));
    if (_quickProbesFailed == 0) {
      setInk(*this, Ink::PASS);
      print(_quickProbes);
      println(F(" passed"));
    } else {
      setInk(*this, Ink::FAIL);
      print(_quickProbesFailed);
      print(F(" of "));
      print(_quickProbes);
      println(F(" failed"));
      if (_kept) {
        setInk(*this, Ink::TEXT);
        printWrapped(*this, Text::diagnosisNamesParts());
      }
    }
    if (!_kept) {
      setInk(*this, Ink::WARN);
      printWrapped(*this, Text::notKeptForDiagnosis());
    }

    // Not settings, and not part of the result: what else the machine is.
    setInk(*this, Ink::TEXT);
    print(F("ROM: "));
    if (_romType != nullptr) {
      setInk(*this, Ink::VALUE);
      println(_romType);
    } else {
      setInk(*this, Ink::WARN);
      println(F("not recognised"));
    }
    setInk(*this, Ink::TEXT);
    print(F("Char Mode: "));
    setInk(*this, Ink::VALUE);
    println(_is64Characters ? F("64") : F("32"));

    if (!_busTrusted) {
      // What was found is shown and stored as found; that it may be wrong is
      // said, and the result is not a pass.
      setInk(*this, Ink::WARN);
      printWrapped(*this, busUnreliableText());
    }
  }

  // Configured size can differ from detected once the operator overrides it
  // in DRAMMenu.
  setInk(*this, Ink::TEXT);
  print(F("DRAM Configured: "));
  setInk(*this, Ink::VALUE);
  if (Globals.getDRAMSizeKB() == 0) {
    println(F("not set"));
  } else {
    print(Globals.getDRAMSizeKB());
    println(_dramAssumed ? F("KB (assumed)") : F("KB"));
  }

  // The result is about the settings; failed quick probes are the ledger's.
  // Without the bus there is none.
  if (_probed) {
    printVerdict(*this, F("RESULT"), complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);
  }
}
