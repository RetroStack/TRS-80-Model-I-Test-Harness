#ifndef HARDWARE_DETECTION_CONSOLE_H
#define HARDWARE_DETECTION_CONSOLE_H

#include <ConsoleScreen.h>

#include "../Detection.h"
#include "../RevisionHints.h"
#include "../Timing.h"

// Hardware detection: what can be found out about the machine through its
// bus, and the settings the other screens take from it. The third screen of
// the boot chain and "HW Detection" in the main menu.
//
// It probes for the lower-case modification and for the size of the DRAM
// (Detection.h) and stores what it finds; a probe without an answer leaves
// its setting as it was, and so does a takeover the ROM canary rejects
// (BusCanary.h): what it read is shown, and nothing of it is stored. It also reports the ROM set
// and the character mode, which are not stored. The board revision cannot be detected and is shown
// as the operator set it.
//
// With the bus held anyway it asks the quick probes of Probes.h - is the
// ROM's place driven and the gap behind it silent, does each bit of video
// RAM and of each 16K of DRAM keep what is written, does port FF answer, is
// the keyboard at rest - and hands what they find to the diagnosis. They
// decide nothing here: the result of this screen is about the settings.
//
// What it does to the Model I. One takeover of the bus, with DRAM refresh
// running. It writes to two cells of video RAM and to the first two
// addresses of each 4 KB block of DRAM, and puts back what was there. The
// quick probes write to eleven cells of video RAM and fifteen of each 16K of
// DRAM and put those back too, and write the display width to port FF and
// set it back.
//
// In the boot chain it moves on to the main menu after five seconds or on
// any button. Opened on request - from the main menu or from Diagnosis - it
// stays until a button is pressed, and a full page of results waits for one.
// A button counts once the run has said what it found, as in Bus Check and
// Target: a press before it would skip the run.
class HardwareDetectionConsole : public ConsoleScreen {
 public:
  explicit HardwareDetectionConsole(bool onRequest = false);
  void loop() override;
  void close() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  struct Io;  // the Model I through the library; defined in the .cpp

  void _lookForPrompt();
  void _detectLowerCaseMod();
  void _detectDRAMSize();
  void _runQuickProbes();
  void _hintAtRevision();
  void _readRegion();
  void _displayResults(bool complete);
  void _logWhyInconclusive() const;

  // What this run found, for _displayResults().
  bool _probed;       // the bus was available and the probes ran
  bool _busTrusted;   // the takeover read the ROM as earlier ones did (BusCanary.h)
  bool _dramAssumed;  // the configured size is not what the scan measured
  Detection::DramSize _dram;
  Detection::LowerCaseProbe _lowerCase;
  Detection::Region _region;            // shown, not judged
  const __FlashStringHelper* _romType;  // the ROM set, or null when it is not recognised
  bool _is64Characters;                 // the video mode port 0xFF reports
  bool _romDrives;                      // something drives the bus where the ROM is
  uint8_t _fittingBoards;               // the boards that fit what was seen (RevisionHints.h)
  uint8_t _quickProbes;                 // how many quick probes ran
  uint8_t _quickProbesFailed;           // and how many of them failed
  bool _kept;                           // and whether the ledger kept them
  bool _onRequest;                      // opened from a menu, not by the boot chain
  bool _ready;                          // the run has said what it found: buttons count

  OneShotTimer _autoForward;  // see AutoForward.h
};

#endif  // HARDWARE_DETECTION_CONSOLE_H
