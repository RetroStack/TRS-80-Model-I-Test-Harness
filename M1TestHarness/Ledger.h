#ifndef LEDGER_H
#define LEDGER_H

// The parts ledger: what the evidence the tests have recorded (Globals) says
// about each part of the board that is set, by the rules of Diagnosis.h and
// the fault dictionary of that board.
//
// read() goes through it once and tells a Reader, in this order: how many
// parts are in which state; a swap that is being judged, and one that is
// offered (SwapCheck.h); the suspects, the most telling first; what failed
// and no part explains; what comes and goes; the test worth running next;
// and the parts, state by state. The Diagnosis screen is one reader and the
// serial log another.
//
// It reads nothing from the Model I.

#include <Arduino.h>

#include "./BoardRevision.h"
#include "./Diagnosis.h"
#include "./LedgerRead.h"
#include "./SwapCheck.h"

namespace Ledger {

// read() judges the evidence on the table of what is on the cable and tells
// one reader (LedgerRead.h).
void read(Reader& reader);

// The ledger into the serial log, from "Ledger: BEGIN" to "Ledger: END", and
// then to `page`: judged once, so that the page is drawn as soon as the log
// has it, and a page that waits for a button does not hold the log up.
void logThenRead(Reader& page);

// The reader that writes the ledger into the serial log, a line per call:
// "Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1".
class LogReader : public Reader {
 public:
  void noTable() override;
  void counts(const uint8_t* byState) override;
  void nothingAnswers() override;
  void answeredSince() override;
  void interfaceSilent() override;
  void swapPending(const char* from, const char* with, SwapCheck::Outcome outcome,
                   uint8_t runAgain) override;
  void swapOffer(const char* part, const char* with, const char* value, uint8_t partIndex,
                 uint8_t withIndex) override;
  void suspect(const char* part, const char* value, const char* explains, bool alone) override;
  void moreSuspects(uint8_t count) override;
  void failure(const char* what, Failure kind) override;
  void next(Diagnosis::Test test, uint16_t decides) override;
  void stateBegin(Diagnosis::PartState state, uint8_t count) override;
  void word(const char* text) override;
  void stateEnd() override;

 private:
  void _flush();

  Diagnosis::PartState _state = Diagnosis::PartState::SUSPECT;
  char _line[64];
  uint8_t _used = 0;
};

void logBegin();  // "Ledger: BEGIN board=Rev G passed=96 failed=1 ..."
void logEnd();    // "Ledger: END"

// Whether there is a ledger to read: something is recorded, or a swap is
// being judged - after a swap nothing is recorded, and the ledger says what
// to run again. The Diagnosis screen and the report ask this.
bool hasAnything();
// "Ledger: empty", for the log of a reader that found nothing to read.
void logEmpty();

const __FlashStringHelper* stateName(Diagnosis::PartState state);
const __FlashStringHelper* testName(Diagnosis::Test test);
// A test by the area its result is kept under: "DRAM Tests".
const __FlashStringHelper* areaName(TestArea area);

// A part of the table in use, by its number: "Z19", "4116", and whether it
// is on the Expansion Interface. False when there is no table or no such
// part; the texts are then empty.
bool describePart(uint8_t index, char* name, uint8_t nameSize, char* value, uint8_t valueSize,
                  bool& onInterface);

}  // namespace Ledger

#endif  // LEDGER_H
