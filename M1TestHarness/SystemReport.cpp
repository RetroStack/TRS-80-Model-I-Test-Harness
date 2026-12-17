#include "./SystemReport.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "./BridgedLines.h"
#include "./BusCanary.h"
#include "./BusScope.h"
#include "./FreeRam.h"
#include "./Ledger.h"
#include "./RevisionHints.h"
#include "./Texts.h"
#include "./globals.h"

namespace {

// What the session learnt that is text: the lines the last Bus Check found
// following each other (BridgedLines.h) - "D3 D4", "none", "not run" - and
// the operator's answer on Test Screens with the boards that fit what HW
// Detection saw - "Rev A, D or E"; "none fits" where the signs fit no board
// together, "not run" before HW Detection has a verdict (RevisionHints.h).
// Each on a line of its own, the text that can hold spaces last. Out of line:
// the text has a frame of its own, gone before the ledger is judged on the
// stack.
__attribute__((noinline)) void logLearntText() {
  char text[BridgedLines::TEXT_SIZE];
  static_assert(sizeof(text) >= RevisionHints::TEXT_SIZE, "the boards fit the text too");
  TextBuilder pairs(text, sizeof(text));
  BridgedLines::describe(Globals.getBridgedLines(), pairs);
  logInfo(TX("Report: crosstalk=%s"), text);

  const uint8_t fitting = Globals.getFittingBoards();
  if (fitting != 0) {
    RevisionHints::describe(fitting, text, sizeof(text));
  } else {
    strcpy_P(text,
             Globals.hasLastOutcome(TestArea::DETECTION) ? PSTR("none fits") : PSTR("not run"));
  }
  const Picture picture = Globals.getPictureJudged();
  logInfo(TX("Report: picture=%S fits=%s"),
          picture == Picture::RIGHT   ? F("right")
          : picture == Picture::WRONG ? F("wrong")
                                      : F("-"),
          text);
}

}  // namespace

void logSystemReport() {
  logInfo(TX("Report: BEGIN"));
  logInfo(TX("Report: firmware=%S build=%S library=%u.%u.%u"), GlobalsClass::VERSION,
          GlobalsClass::BUILD_ID, Model1.getVersionMajor(), Model1.getVersionMinor(),
          Model1.getVersionRevision());
  // How it was built: the line above names a version that two commits of
  // the library carry, and the boot line, which names the path, is gone by
  // the time a report is asked for.
  logInfo(TX("Report: path=%S libraryId=%S"), GlobalsClass::buildPath(),
          (const __FlashStringHelper*)GlobalsClass::LIBRARY_ID);
  logInfo(TX("Report: display=%s %ux%u refresh=OCR2A:%u joystick=%u"),
          M1Shield.getDisplayProvider().getName(), M1Shield.getScreenWidth(),
          M1Shield.getScreenHeight(), (unsigned int)OCR2A,
          (unsigned int)M1Shield.isJoystickActive());

  // What the harness wrote last to the two video settings; they cannot be
  // read back from the machine.
  const __FlashStringHelper* charGen = F("not written");
  if (Globals.getCharGenWritten() != CharGen::UNKNOWN) {
    charGen = Globals.getCharGenWritten() == CharGen::A ? F("A") : F("B");
  }
  const __FlashStringHelper* charMode = F("not written");
  if (Globals.getCharModeWritten() != CharMode::UNKNOWN) {
    charMode = Globals.getCharModeWritten() == CharMode::CHARS_64 ? F("64") : F("32");
  }
  // One key a value: dram= is the DRAM test's verdict, on the line below.
  logInfo(TX("Report: target=%S board=%S lowerCase=%S dramSize=%uKB%S dramDetected=%uKB"),
          Globals.getTargetString(), Globals.getBoardRevisionString(),
          Text::yesNo(Globals.getHasLowerCaseMod()), Globals.getDRAMSizeKB(), dramSizeAssumedText(),
          Globals.getDetectedDRAMSizeKB());
  logInfo(TX("Report: charGen=%S charMode=%S"), charGen, charMode);
  // Where a run of all tests from Diagnosis is, and what the operator says
  // of the TESTMod fix, which it runs only with (1.8.0; RunAll.h).
  const RunAll::Phase run = Globals.getRun().phase;
  logInfo(TX("Report: runAll=%S%S testMod=%S"), RunAll::stopped(run) ? F("stopped-") : F(""),
          (const __FlashStringHelper*)RunAll::wordOf(run), Globals.getTestModString());
  // What the session learnt that changes what the harness does: the lines
  // the last Bus Check found held - the screens that drive them ask twice,
  // with the flags above them in control= (HeldLines.h) - and whether the
  // operator chose the DRAM size, which HW Detection then leaves alone. Then
  // the lines it found following each other, which change nothing yet.
  const HeldLines::Record& held = Globals.getHeldLines();
  logInfo(TX("Report: held address=%04X data=%02X control=%04X dramChosen=%S"), held.address,
          held.data, held.control, Text::yesNo(Globals.isDRAMSizeChosen()));
  logLearntText();

  // What each test said when it last ran; "none" where it has not, "skipped"
  // where its last run could not begin and "aborted" where it was stopped
  // (1.8.0). Two lines, each within the log's 100 characters with every word
  // INCONCLUSIVE (1.8.0; one line before).
  logInfo(TX("Report: busCheck=%S detection=%S dram=%S vram=%S"),
          Globals.getLastOutcomeWord(TestArea::BUS_CHECK),
          Globals.getLastOutcomeWord(TestArea::DETECTION),
          Globals.getLastOutcomeWord(TestArea::DRAM), Globals.getLastOutcomeWord(TestArea::VRAM));
  logInfo(TX("Report: rom=%S eiCheck=%S eiRam=%S"), Globals.getLastOutcomeWord(TestArea::ROM),
          Globals.getLastOutcomeWord(TestArea::EI_CHECK),
          Globals.getLastOutcomeWord(TestArea::EI_RAM));
  // The ROM set the last ROM or HW Detection recognised: its own line, as a
  // name holds spaces ("LII v1.3").
  const __FlashStringHelper* romSet = Globals.getRomSet();
  logInfo(TX("Report: romSet=%S"), romSet != nullptr ? romSet : F("-"));
  logInfo(TX("Report: keyboard=%S eiWrites=%S"), Globals.getLastOutcomeWord(TestArea::KEYBOARD),
          Globals.getLastOutcomeWord(TestArea::EI_WRITES));
  logInfo(TX("Report: cassette=%S"), Globals.getLastOutcomeWord(TestArea::CASSETTE));
  // How often the bus was taken since start-up, and refused, what the canary
  // said and how often a takeover was tried again: two runs that read alike
  // can have taken it once or a thousand times, and a PASS after a retry is
  // not a silent one (docs/architecture/bus-acquisition.md, "Accounting").
  const BusCanary::Tally& tally = busTally();
  logInfo(TX("Report: takeovers=%lu refused=%u raw=%u canaryUnstable=%u canaryChanged=%u "
             "retries=%u"),
          (unsigned long)tally.taken, tally.refused, tally.raw, tally.canaryUnstable,
          tally.canaryChanged, tally.retried);
  // And whether this start was a reset (startedWithoutReset()).
  logInfo(TX("Report: freeRam=%u minFree=%u uptime=%lus startedWithoutReset=%S"), freeRamBytes(),
          minFreeRamBytes(), millis() / 1000UL, Text::yesNo(startedWithoutReset()));

  // The parts ledger, as the Diagnosis screen has it.
  // The ledger, also while a swap is being judged and nothing is recorded
  // yet; "Ledger: empty" otherwise, so that a report without one can be told
  // from that of an older firmware.
  // The same lines as the Diagnosis screen's, each board's map link last: the
  // 128x64 panels have no map, and replay.cpp writes them too.
  if (Ledger::hasAnything()) {
    Ledger::logLedger();
  } else {
    Ledger::logEmpty();
  }
  logInfo(TX("Report: END"));
}
