#include "./HardwareDetectionConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../AutoForward.h"
#include "../BusScope.h"
#include "../ConsoleStyle.h"
#include "../Detection.h"
#include "../ScreenFactory.h"
#include "../StatusLed.h"
#include "../Texts.h"
#include "../globals.h"
#include "./MainMenu.h"

namespace {

// The size the DRAM tests are set up for when no DRAM answered and the
// operator has not chosen one: the standard machine.
const uint16_t ASSUMED_DRAM_KB = 16;

}  // namespace

HardwareDetectionConsole::HardwareDetectionConsole() : ConsoleScreen() {
  _probed = false;
  _busTrusted = true;
  _dramAssumed = false;
  _dram = Detection::DramSize();
  _lowerCase = Detection::LowerCaseProbe();
  _lowerCase.verdict = Detection::LowerCase::Inconclusive;
  _romType = nullptr;
  _is64Characters = true;

  setTitleF(F("HW Detection"));

  clearButtonItems();
}

void HardwareDetectionConsole::loop() {
  ConsoleScreen::loop();
  autoForwardIfDue(_autoForward, *this);  // may delete this screen: keep it last
}

void HardwareDetectionConsole::_executeOnce() {
  setInk(*this, Ink::STEP);
  println(F("Detecting hardware configuration..."));

  StatusLed::working();
  Globals.logger.infoF(F("Detect: START"));

  // One bus takeover for both probes. Without the bus nothing is probed and
  // nothing that is stored changes.
  BusScope bus;
  _probed = bus.acquire(F("hardware detection"));
  if (_probed) {
    _busTrusted = busCanaryAgrees(F("hardware detection"));
    _detectLowerCaseMod();
    _detectDRAMSize();
    // While the bus is held anyway: which ROMs these are, and the video mode.
    // Both are only reported. Nothing is stored, and neither decides whether
    // detection was complete.
    _romType = Globals.rom.identifyROM();
    _is64Characters = Globals.cassette.is64CharacterMode();
    bus.release();
    Globals.logger.infoF(F("Detect: ROM %S, character mode %u"),
                         _romType != nullptr ? _romType : F("not recognised"),
                         (unsigned int)(_is64Characters ? 64 : 32));
  }

  _displayResults();

  // Green only when every probe gave an answer; yellow when something could
  // not be determined and the screen says so.
  const bool complete = _probed && _busTrusted &&
                        _lowerCase.verdict != Detection::LowerCase::Inconclusive &&
                        _dram.sizeKB != 0;
  StatusLed::show(complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);
  Globals.setLastOutcome(TestArea::DETECTION,
                         complete ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE);

  // What is set after this run, whether detection set it or left it. The
  // lines above this one in the log say what each probe read.
  if (!_probed) {
    Globals.logger.errF(F("Detect: RESULT SKIPPED bus not available"));
  } else {
    const __FlashStringHelper* format =
        F("Detect: RESULT %S board=%S lcmod=%S dram=%uKB configured=%uKB");
    const __FlashStringHelper* lowerCase = Globals.getHasLowerCaseMod() ? F("Yes") : F("No");
    if (complete) {
      Globals.logger.infoF(format, Text::outcomeWord(TestOutcome::PASS),
                           Globals.getBoardRevisionString(), lowerCase,
                           Globals.getDetectedDRAMSizeKB(), Globals.getDRAMSizeKB());
    } else {
      Globals.logger.warnF(format, Text::outcomeWord(TestOutcome::INCONCLUSIVE),
                           Globals.getBoardRevisionString(), lowerCase,
                           Globals.getDetectedDRAMSizeKB(), Globals.getDRAMSizeKB());
    }
  }

  setInk(*this, Ink::TEXT);
  println();
  printWrapped(*this, Text::pressForMainMenu());
  println();

  announceAutoForward(*this);
  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

Screen* HardwareDetectionConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_ANY) {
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
};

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

  // The configured size is the operator's once it is set (DRAMMenu). While it
  // is not, it follows detection - and when nothing answered it is set to
  // 16 KB, the standard machine, so that the DRAM tests can still be run and
  // show what is wrong. That is an assumption and is shown as one.
  _dramAssumed = false;
  if (Globals.getDRAMSizeKB() == 0) {
    if (_dram.sizeKB == 0) {
      Globals.setDRAMSizeKB(ASSUMED_DRAM_KB);
      _dramAssumed = true;
    } else {
      Globals.setDRAMSizeKB(_dram.sizeKB);
    }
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

void HardwareDetectionConsole::_displayResults() {
  println();
  setInk(*this, Ink::TEXT);
  println(F("=== DETECTION RESULTS ==="));

  // The board revision cannot be detected from the expansion connector. It is
  // the operator's setting, shown as such and never changed here.
  setInk(*this, Ink::TEXT);
  print(F("Board Rev: "));
  setInk(*this, Ink::VALUE);
  print(Globals.getBoardRevisionString());
  println(Globals.getBoardRevision() == BoardRevision::UNKNOWN ? F(" (set in main menu)")
                                                               : F(" (manual)"));

  if (!_probed) {
    setInk(*this, Ink::FAIL);
    println(busRefusedText());
    setInk(*this, Ink::TEXT);
    println(F("Nothing was probed. Settings kept."));
  } else {
    setInk(*this, Ink::TEXT);
    print(F("Lowercase Mod: "));
    if (_lowerCase.verdict == Detection::LowerCase::Inconclusive) {
      setInk(*this, Ink::FAIL);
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
  print(Globals.getDRAMSizeKB());
  println(_dramAssumed ? F("KB (assumed)") : F("KB"));
}
