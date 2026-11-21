#include "./HardwareDetectionConsole.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../AutoForward.h"
#include "../BusScope.h"
#include "../Detection.h"
#include "../ScreenFactory.h"
#include "../globals.h"
#include "./MainMenu.h"

namespace {

// The size the DRAM tests are set up for when no DRAM answered and the
// operator has not chosen one: the standard machine.
const uint16_t ASSUMED_DRAM_KB = 16;

}  // namespace

HardwareDetectionConsole::HardwareDetectionConsole() : ConsoleScreen() {
  _probed = false;
  _dramAssumed = false;
  _dram = Detection::DramSize();
  _lowerCase = Detection::LowerCaseProbe();
  _lowerCase.verdict = Detection::LowerCase::Inconclusive;

  setTitleF(F("Auto Detection"));
  setConsoleBackground(0x0000);
  setTextColor(0xFFFF, 0x0000);

  clearButtonItems();
}

void HardwareDetectionConsole::loop() {
  ConsoleScreen::loop();
  autoForwardIfDue(_autoForward, *this);  // may delete this screen: keep it last
}

void HardwareDetectionConsole::_executeOnce() {
  setTextColor(0x07FF, 0x0000);  // Cyan
  println(F("Detecting hardware configuration..."));

  // Set LED to blue to indicate detection in progress
  M1Shield.setLEDColor(COLOR_BLUE);
  Globals.logger.infoF(F("Detect: START"));

  // One bus takeover for both probes. Without the bus nothing is probed and
  // nothing that is stored changes.
  BusScope bus;
  _probed = bus.acquire(F("Hardware detection"));
  if (_probed) {
    detectLowerCaseMod();
    detectDRAMSize();
    bus.release();
  }

  displayResults();

  // Green only when every probe gave an answer; yellow when something could
  // not be determined and the screen says so.
  const bool complete = _probed && _lowerCase.verdict != Detection::LowerCase::Inconclusive &&
                        _dram.sizeKB != 0;
  M1Shield.setLEDColor(complete ? COLOR_GREEN : COLOR_YELLOW);

  setTextColor(0xFFFF, 0x0000);  // White
  println();
  println(F("Detection complete! Press MENU to"));
  println(F("continue to main menu."));
  println();

  // Use notification instead of manual println for auto-forward message
  notifyF(F("Auto-forward in 5 seconds"), BOOT_AUTO_FORWARD_MS);
  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

Screen *HardwareDetectionConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & (BUTTON_ANY | BUTTON_MENU)) {
    Screen *next = makeScreen<MainMenu>();
    if (next != nullptr) {
      // Turn off LED when exiting
      M1Shield.setLEDColor(COLOR_OFF);
    }
    return next;
  }

  return nullptr;
}

// The probes themselves are in Detection.h, where the host tests run them
// against a model of the Model I's memory. Here they run on the machine.
struct HardwareDetectionConsole::Io {
  uint8_t read(uint16_t address) { return Model1.readMemory(address); }
  void write(uint16_t address, uint8_t value) { Model1.writeMemory(address, value); }
  void pause(uint32_t ms) { delay(ms); }
};

void HardwareDetectionConsole::detectLowerCaseMod() {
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

void HardwareDetectionConsole::detectDRAMSize() {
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

  if (_dram.sizeKB == 0) {
    Globals.logger.warnF(F("Detect: no DRAM answered at 4000 - check Model I power and connector"));
  } else {
    Globals.logger.infoF(F("Detect: DRAM %u KB"), _dram.sizeKB);
  }
}

void HardwareDetectionConsole::displayResults() {
  println();
  setTextColor(0xFFFF, 0x0000);  // White
  println(F("=== DETECTION RESULTS ==="));

  // The board revision cannot be detected from the expansion connector. It is
  // the operator's setting, shown as such and never changed here.
  setTextColor(0xFFFF, 0x0000);  // White
  print(F("Board Revision: "));
  setTextColor(0xFFE0, 0x0000);  // Yellow
  print(Globals.getBoardRevisionString(Globals.getBoardRevision()));
  println(Globals.getBoardRevision() == UNKNOWN ? F(" (set in main menu)") : F(" (manual)"));

  if (!_probed) {
    setTextColor(0xF800, 0x0000);  // Red
    println(busRefusedText());
    setTextColor(0xFFFF, 0x0000);  // White
    println(F("Nothing was probed. Settings kept."));
  } else {
    setTextColor(0xFFFF, 0x0000);  // White
    print(F("Lower-case Mod: "));
    if (_lowerCase.verdict == Detection::LowerCase::Inconclusive) {
      setTextColor(0xF800, 0x0000);  // Red
      println(F("inconclusive"));
      setTextColor(0xFFE0, 0x0000);  // Yellow
      print(F("  keeping: "));
      println(Globals.getHasLowerCaseMod() ? F("Yes") : F("No"));
    } else {
      setTextColor(0xFFE0, 0x0000);  // Yellow
      println(Globals.getHasLowerCaseMod() ? F("Yes") : F("No"));
    }

    setTextColor(0xFFFF, 0x0000);  // White
    print(F("DRAM Detected: "));
    if (_dram.sizeKB == 0) {
      setTextColor(0xF800, 0x0000);  // Red
      println(F("none"));
    } else {
      setTextColor(0xFFE0, 0x0000);  // Yellow
      print(_dram.sizeKB);
      println(F("KB"));
    }
  }

  // Configured size can differ from detected once the operator overrides it
  // in DRAMMenu.
  setTextColor(0xFFFF, 0x0000);  // White
  print(F("DRAM Configured: "));
  setTextColor(0xFFE0, 0x0000);  // Yellow
  print(Globals.getDRAMSizeKB());
  println(_dramAssumed ? F("KB (assumed)") : F("KB"));

  Globals.logger.infoF(F("Detect: SUMMARY board=%S lcmod=%S dram=%uKB configured=%uKB"),
                       Globals.getBoardRevisionString(Globals.getBoardRevision()),
                       Globals.getHasLowerCaseMod() ? F("yes") : F("no"),
                       Globals.getDetectedDRAMSizeKB(), Globals.getDRAMSizeKB());
}
