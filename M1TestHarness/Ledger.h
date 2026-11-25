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
#include "./SwapCheck.h"

namespace Ledger {

// The suspects that are named one by one. With more, the rest are counted.
const uint8_t SUSPECTS_LISTED = 12;

enum class Failure : uint8_t {
  NOT_EXPLAINED,   // no fault of any part in the table fails this
  COMES_AND_GOES,  // it has passed as well
  WITHOUT_TABLE    // there is no table of parts for this board
};

class Reader {
 public:
  virtual ~Reader() {}
  // The board that is set has no table of parts. Only failures follow.
  virtual void noTable() = 0;
  // How many parts are in each state: PartState::COUNT numbers.
  virtual void counts(const uint8_t* byState) = 0;
  // Everything that could fail has: the machine is probably off.
  virtual void nothingAnswers() = 0;
  virtual void interfaceSilent() = 0;
  // Two parts have changed places, "Z19" and "Z18": what the tests since
  // say, and while that is WAITING the test to run again, a TestArea.
  virtual void swapPending(const char* from, const char* with, SwapCheck::Outcome outcome,
                           uint8_t runAgain) = 0;
  // A suspect that could change places with a part of its value that is
  // tested good: both by name and by their numbers in the table.
  virtual void swapOffer(const char* part, const char* with, const char* value, uint8_t partIndex,
                         uint8_t withIndex) = 0;
  // A suspect: "Z19", "4116", "DRAM 4000 bit 3". alone: one fault of this
  // part explains everything that failed.
  virtual void suspect(const char* part, const char* value, const char* explains, bool alone) = 0;
  virtual void moreSuspects(uint8_t count) = 0;
  virtual void failure(const char* what, Failure kind) = 0;
  // NONE when no probe is left that would decide anything.
  virtual void next(Diagnosis::Test test, uint16_t decides) = 0;
  // The parts of one state, as words: "Z13-21", "kb.SW1-65".
  virtual void stateBegin(Diagnosis::PartState state, uint8_t count) = 0;
  virtual void word(const char* text) = 0;
  virtual void stateEnd() = 0;
};

void read(Reader& reader);

// The reader that writes the ledger into the serial log, a line per call:
// "Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1". Whoever
// reads the ledger anyway hands each call on to one of these, between
// logBegin() and logEnd(), and has the log written in the same pass.
class LogReader : public Reader {
 public:
  void noTable() override;
  void counts(const uint8_t* byState) override;
  void nothingAnswers() override;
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
