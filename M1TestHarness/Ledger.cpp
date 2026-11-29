#include "./Ledger.h"

#include "./LedgerText.h"
#include "./ProbeEvidence.h"
#include "./dictionaries/DictionaryEi.h"
#include "./dictionaries/DictionaryRevG.h"
#include "./dictionaries/DictionaryRevGEi.h"
#include "./globals.h"

namespace Ledger {

namespace {

// The table of what is on the cable. An Expansion Interface alone has its
// own, whatever board revision is set. A Model I has one when it is a
// Rev G - one without an Expansion Interface and one with; a target that
// is not set is taken for a Model I, as everywhere.
//
// Each table is computed with exactly the boards it is for (docs/reference/
// parts-coverage.md), and only one is ever read. A table judges findings of
// another set of boards wrongly: a fault on an address line of one board
// makes it answer where the other's memory is.
bool tableFor(Target::Kind target, BoardRevision revision, FaultDictionary::Dictionary& out) {
  if (target == Target::Kind::EI_ALONE) {
    out = DictionaryEi::dictionary();
    return true;
  }
  if (revision == BoardRevision::REV_G) {
    out = target == Target::Kind::MODEL_I_WITH_EI ? DictionaryRevGEi::dictionary()
                                                  : DictionaryRevG::dictionary();
    return true;
  }
  return false;
}

static_assert(DictionaryRevG::CLASS_COUNT <= Diagnosis::MAX_CLASSES &&
                  DictionaryEi::CLASS_COUNT <= Diagnosis::MAX_CLASSES &&
                  DictionaryRevGEi::CLASS_COUNT <= Diagnosis::MAX_CLASSES,
              "more classes than Diagnosis::Verdicts holds");

// Whether a test area has a result from its last run.
bool hasResult(TestArea area) {
  return Globals.hasLastOutcome(area);
}

}  // namespace

bool hasAnything() {
  return !Globals.getEvidence().empty() || Globals.getSwap().pending;
}

void logEmpty() {
  Globals.logger.infoF(F("Ledger: empty"));
}

void read(Reader& reader) {
  FaultDictionary::Dictionary dictionary;
  const bool table = tableFor(Globals.getTarget(), Globals.getBoardRevision(), dictionary);
  readLedger(reader, table ? &dictionary : nullptr, Globals.getEvidence(), Globals.getSwap(),
             Globals.getAreasRecorded(), hasResult);
}

void logThenRead(Reader& page) {
  const Diagnosis::Evidence& evidence = Globals.getEvidence();
  logBegin();
  LogReader log;
  FaultDictionary::Dictionary dictionary;
  if (!tableFor(Globals.getTarget(), Globals.getBoardRevision(), dictionary)) {
    tellWithoutTable(log, evidence);
    logEnd();
    tellWithoutTable(page, evidence);
    return;
  }
  Judged judged;
  judgeLedger(dictionary, evidence, judged);
  tellLedger(log, dictionary, judged, evidence, Globals.getSwap(), Globals.getAreasRecorded(),
             hasResult);
  logEnd();
  tellLedger(page, dictionary, judged, evidence, Globals.getSwap(), Globals.getAreasRecorded(),
             hasResult);
}

// Tables, not switches: a switch that only returns addresses becomes a
// table of its own, in RAM (Texts.cpp). By PartState; NOT_REACHED, and
// anything beyond, is "OUT OF REACH".
const char STATE_NAMES[(uint8_t)Diagnosis::PartState::COUNT][14] PROGMEM = {
    "SUSPECT",     "UNDECIDED",    "NOT TESTED", "PARTLY TESTED",
    "TESTED GOOD", "SEEN WORKING", "BY EYE",     "OUT OF REACH",
};
static_assert((uint8_t)Diagnosis::PartState::NOT_REACHED == 7,
              "STATE_NAMES is in the order of Diagnosis::PartState");

// By Diagnosis::Test; NONE, and anything beyond, is "none".
const uint8_t TEST_NAME_COUNT = (uint8_t)Diagnosis::Test::NONE + 1;
const char TEST_NAMES[TEST_NAME_COUNT][14] PROGMEM = {
    "Bus Check", "HW Detection", "ROM Detection", "EI Check", "none",
};
static_assert((uint8_t)Diagnosis::Test::EI_CHECK == 3,
              "TEST_NAMES is in the order of Diagnosis::Test");

const __FlashStringHelper* stateName(Diagnosis::PartState state) {
  const uint8_t row = (uint8_t)state < (uint8_t)Diagnosis::PartState::COUNT
                          ? (uint8_t)state
                          : (uint8_t)Diagnosis::PartState::NOT_REACHED;
  return (const __FlashStringHelper*)STATE_NAMES[row];
}

const __FlashStringHelper* testName(Diagnosis::Test test) {
  const uint8_t row = (uint8_t)test < TEST_NAME_COUNT ? (uint8_t)test : TEST_NAME_COUNT - 1;
  return (const __FlashStringHelper*)TEST_NAMES[row];
}

// (Comparisons, here and below, and no switch: see SwapCheck::areaOfTest.)
const __FlashStringHelper* areaName(TestArea area) {
  if (area == TestArea::BUS_CHECK) {
    return testName(Diagnosis::Test::BUS_CHECK);
  }
  if (area == TestArea::DETECTION) {
    return testName(Diagnosis::Test::HW_DETECTION);
  }
  if (area == TestArea::ROM) {
    return testName(Diagnosis::Test::ROM_DETECTION);
  }
  if (area == TestArea::EI_CHECK) {
    return testName(Diagnosis::Test::EI_CHECK);
  }
  if (area == TestArea::DRAM) {
    return F("DRAM Tests");
  }
  return area == TestArea::VRAM ? F("VRAM Tests") : F("EI RAM");
}

bool describePart(uint8_t index, char* name, uint8_t nameSize, char* value, uint8_t valueSize,
                  bool& onInterface) {
  name[0] = '\0';
  value[0] = '\0';
  onInterface = false;
  FaultDictionary::Dictionary dictionary;
  if (!tableFor(Globals.getTarget(), Globals.getBoardRevision(), dictionary) ||
      index >= dictionary.partCount) {
    return false;
  }
  FaultDictionary::Part part;
  FaultDictionary::partAt(dictionary, index, part);
  LedgerText::partName(part, name, nameSize);
  FaultDictionary::valueOf(dictionary, part, value, valueSize);
  onInterface = part.board == FaultDictionary::EXPANSION_INTERFACE;
  return true;
}

namespace {

// What a swap has shown, for the log.
const __FlashStringHelper* outcomeName(SwapCheck::Outcome outcome) {
  if (outcome == SwapCheck::Outcome::FOLLOWED) {
    return F("went with the chip");
  }
  if (outcome == SwapCheck::Outcome::STAYED) {
    return F("stayed");
  }
  return outcome == SwapCheck::Outcome::GONE ? F("gone") : F("unclear");
}

}  // namespace

// ---------------------------------------------------------------------------
// The ledger in the serial log
// ---------------------------------------------------------------------------

void LogReader::noTable() {
  Globals.logger.warnF(F("Ledger: no table of parts for target %S, board %S"),
                       Globals.getTargetString(), Globals.getBoardRevisionString());
}

void LogReader::counts(const uint8_t* byState) {
  Globals.logger.infoF(
      F("Ledger: suspect=%u undecided=%u untested=%u partly=%u good=%u seen=%u eye=%u "
        "unreached=%u"),
      byState[0], byState[1], byState[2], byState[3], byState[4], byState[5], byState[6],
      byState[7]);
}

void LogReader::nothingAnswers() {
  Globals.logger.warnF(F("Ledger: nothing answers - is the Model I on, the connector seated?"));
}

void LogReader::answeredSince() {
  Globals.logger.warnF(F("Ledger: everything failed once and has answered since"));
}

void LogReader::interfaceSilent() {
  Globals.logger.warnF(
      F("Ledger: the Expansion Interface gives no sign of itself - is it there, has it power?"));
}

void LogReader::swapPending(const char* from, const char* with, SwapCheck::Outcome outcome,
                            uint8_t runAgain) {
  if (outcome == SwapCheck::Outcome::WAITING) {
    Globals.logger.infoF(F("Ledger: swapped %s and %s: waiting, run again %S"), from, with,
                         areaName((TestArea)runAgain));
  } else if (outcome == SwapCheck::Outcome::FOLLOWED) {
    // The line that convicts a chip.
    Globals.logger.errF(F("Ledger: swapped %s and %s: %S"), from, with, outcomeName(outcome));
  } else {
    Globals.logger.warnF(F("Ledger: swapped %s and %s: %S"), from, with, outcomeName(outcome));
  }
}

void LogReader::swapOffer(const char* part, const char* with, const char* value, uint8_t, uint8_t) {
  Globals.logger.infoF(F("Ledger: swap %s with %s (%s)"), part, with, value);
}

void LogReader::suspect(const char* part, const char* value, const char* explains, bool alone) {
  Globals.logger.errF(F("Ledger: suspect %s %s explains \"%s\" alone=%u"), part, value, explains,
                      alone ? 1 : 0);
}

void LogReader::moreSuspects(uint8_t count) {
  Globals.logger.errF(F("Ledger: and %u more suspects"), count);
}

void LogReader::failure(const char* what, Failure kind) {
  Globals.logger.warnF(F("Ledger: %S \"%s\""),
                       kind == Failure::COMES_AND_GOES  ? F("comes and goes")
                       : kind == Failure::NOT_EXPLAINED ? F("not explained")
                                                        : F("failed"),
                       what);
}

void LogReader::next(Diagnosis::Test test, uint16_t decides) {
  Globals.logger.infoF(F("Ledger: next %S decides=%u"), testName(test), decides);
}

void LogReader::stateBegin(Diagnosis::PartState state, uint8_t) {
  _state = state;
  _used = 0;
}

void LogReader::word(const char* text) {
  const uint8_t length = (uint8_t)strlen(text);
  if ((size_t)(_used + length + 2) > sizeof(_line)) {
    _flush();
  }
  if (_used != 0) {
    _line[_used++] = ' ';
  }
  memcpy(&_line[_used], text, length);
  _used = (uint8_t)(_used + length);
}

void LogReader::stateEnd() {
  _flush();
}

// A state's parts go out a line at a time: a log line is kept short.
void LogReader::_flush() {
  if (_used != 0) {
    _line[_used] = '\0';
    Globals.logger.infoF(F("Ledger: %S: %s"), stateName(_state), _line);
    _used = 0;
  }
}

void logBegin() {
  const Diagnosis::Evidence& evidence = Globals.getEvidence();
  Globals.logger.infoF(F("Ledger: BEGIN board=%S passed=%u failed=%u ran=%S%S target=%S"),
                       Globals.getBoardRevisionString(), LedgerReading::countOf(evidence.passed),
                       LedgerReading::countOf(evidence.failed),
                       evidence.machineRan ? F("yes") : F("no"),
                       evidence.pictureGood ? F(" picture=yes") : F(""), Globals.getTargetString());
}

void logEnd() {
  Globals.logger.infoF(F("Ledger: END"));
}

}  // namespace Ledger
