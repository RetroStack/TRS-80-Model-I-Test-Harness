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

uint8_t countOf(const Probes::Set& set) {
  uint8_t count = 0;
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    count = (uint8_t)(count + (set.has(probe) ? 1 : 0));
  }
  return count;
}

// A suspect and what ranks it: whether one fault of it explains everything,
// then how many failures it has a fault for.
struct Ranked {
  uint8_t part;
  uint8_t explains;
  bool alone;

  bool before(const Ranked& other) const {
    return alone != other.alone ? alone : explains > other.explains;
  }
};

// A part by its number: "Z19", "ei.Z13".
void nameOf(const FaultDictionary::Dictionary& dictionary, uint8_t index, char* out) {
  FaultDictionary::Part part;
  FaultDictionary::partAt(dictionary, index, part);
  LedgerText::partName(part, out, LedgerText::WORD_SIZE);
}

void tellFailures(Reader& reader, const Probes::Set& set, Failure kind) {
  char text[LedgerText::FAILURE_SIZE];
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    if (set.has(probe)) {
      LedgerText::failure(probe, text, sizeof(text));
      reader.failure(text, kind);
    }
  }
}

}  // namespace

void read(Reader& reader) {
  const Diagnosis::Evidence& evidence = Globals.getEvidence();
  FaultDictionary::Dictionary dictionary;
  if (!tableFor(Globals.getTarget(), Globals.getBoardRevision(), dictionary)) {
    reader.noTable();
    tellFailures(reader, evidence.failed, Failure::WITHOUT_TABLE);
    return;
  }

  Diagnosis::Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);

  // The state of every part, once.
  uint8_t states[255];
  uint8_t counts[(uint8_t)Diagnosis::PartState::COUNT] = {0};
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    states[i] =
        (uint8_t)Diagnosis::stateOf(part, Diagnosis::tallyOf(dictionary, verdicts, i), evidence);
    counts[states[i]]++;
  }
  reader.counts(counts);
  if (Diagnosis::nothingAnswers(evidence)) {
    reader.nothingAnswers();
  }
  if (ProbeEvidence::interfaceSilent(evidence.passed, evidence.failed)) {
    reader.interfaceSilent();
  }

  // The test worth running next: the ledger says so further down, and a
  // swap is offered only when it would decide nothing.
  uint16_t decides = 0;
  const Diagnosis::Test test = Diagnosis::nextTest(dictionary, evidence, verdicts, decides);

  // A swap that has been made, judged by what the tests since have found.
  const SwapCheck::Swap& swap = Globals.getSwap();
  SwapCheck::Outcome outcome = SwapCheck::Outcome::WAITING;
  if (swap.pending) {
    const uint8_t areas = Globals.getAreasRecorded();
    outcome = SwapCheck::outcomeOf(swap, evidence, areas,
                                   states[swap.with] == (uint8_t)Diagnosis::PartState::SUSPECT);
    char from[LedgerText::WORD_SIZE];
    char with[LedgerText::WORD_SIZE];
    nameOf(dictionary, swap.from, from);
    nameOf(dictionary, swap.with, with);
    reader.swapPending(from, with, outcome, SwapCheck::runAgain(swap, evidence, areas));
  }

  // The suspects, the most telling first.
  Ranked ranked[SUSPECTS_LISTED];
  uint8_t listed = 0;
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    if (states[i] != (uint8_t)Diagnosis::PartState::SUSPECT) {
      continue;
    }
    Probes::Set explained;
    Diagnosis::explainedBy(dictionary, evidence, verdicts, i, explained);
    Ranked suspect = {i, countOf(explained), false};
    Diagnosis::explainsAtOnce(dictionary, evidence, verdicts, i, suspect.alone);
    uint8_t at = listed;
    while (at > 0 && suspect.before(ranked[at - 1])) {
      if (at < SUSPECTS_LISTED) {
        ranked[at] = ranked[at - 1];
      }
      at--;
    }
    if (at < SUSPECTS_LISTED) {
      ranked[at] = suspect;
      listed = (uint8_t)(listed < SUSPECTS_LISTED ? listed + 1 : listed);
    }
  }
  // A swap for the first of them that has somebody to swap with, when no
  // test is left that would tell the suspects apart.
  const bool nextHasRun = test != Diagnosis::Test::NONE &&
                          Globals.getLastOutcomeMark(SwapCheck::areaOfTest(test)) != nullptr;
  if (SwapCheck::mayOffer(swap, outcome, test, nextHasRun)) {
    for (uint8_t i = 0; i < listed; i++) {
      const uint8_t partner = SwapCheck::offerFor(dictionary, states, swap, ranked[i].part);
      if (partner != SwapCheck::NO_PART) {
        FaultDictionary::Part part;
        FaultDictionary::partAt(dictionary, ranked[i].part, part);
        char name[LedgerText::WORD_SIZE];
        char with[LedgerText::WORD_SIZE];
        char value[SwapCheck::VALUE_SIZE];
        nameOf(dictionary, ranked[i].part, name);
        nameOf(dictionary, partner, with);
        FaultDictionary::valueOf(dictionary, part, value, sizeof(value));
        reader.swapOffer(name, with, value, ranked[i].part, partner);
        break;
      }
    }
  }

  for (uint8_t i = 0; i < listed; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, ranked[i].part, part);
    char name[LedgerText::WORD_SIZE];
    char value[20];
    char explains[LedgerText::FAILURE_SIZE + 5];
    LedgerText::partName(part, name, sizeof(name));
    FaultDictionary::valueOf(dictionary, part, value, sizeof(value));
    Probes::Set explained;
    Diagnosis::explainedBy(dictionary, evidence, verdicts, ranked[i].part, explained);
    LedgerText::failures(explained, explains, sizeof(explains));
    reader.suspect(name, value, explains, ranked[i].alone);
  }
  const uint8_t suspects = counts[(uint8_t)Diagnosis::PartState::SUSPECT];
  if (suspects > listed) {
    reader.moreSuspects((uint8_t)(suspects - listed));
  }

  Probes::Set left = evidence.failed;
  Diagnosis::removeExplained(dictionary, verdicts, left);
  tellFailures(reader, left, Failure::NOT_EXPLAINED);
  Probes::Set both;
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    both.bits[i] = (uint8_t)(evidence.passed.bits[i] & evidence.failed.bits[i]);
  }
  tellFailures(reader, both, Failure::COMES_AND_GOES);

  reader.next(test, decides);

  // The parts, state by state. The suspects have been named.
  for (uint8_t state = (uint8_t)Diagnosis::PartState::UNDECIDED;
       state < (uint8_t)Diagnosis::PartState::COUNT; state++) {
    if (counts[state] == 0) {
      continue;
    }
    reader.stateBegin((Diagnosis::PartState)state, counts[state]);
    LedgerText::Runs runs;
    char word[LedgerText::WORD_SIZE];
    for (uint8_t i = 0; i < dictionary.partCount; i++) {
      if (states[i] == state) {
        FaultDictionary::Part part;
        FaultDictionary::partAt(dictionary, i, part);
        if (runs.add(part, word, sizeof(word))) {
          reader.word(word);
        }
      }
    }
    if (runs.end(word, sizeof(word))) {
      reader.word(word);
    }
    reader.stateEnd();
  }
}

const __FlashStringHelper* stateName(Diagnosis::PartState state) {
  switch (state) {
    case Diagnosis::PartState::SUSPECT:
      return F("SUSPECT");
    case Diagnosis::PartState::UNDECIDED:
      return F("UNDECIDED");
    case Diagnosis::PartState::NOT_TESTED:
      return F("NOT TESTED");
    case Diagnosis::PartState::PARTLY_TESTED:
      return F("PARTLY TESTED");
    case Diagnosis::PartState::TESTED_GOOD:
      return F("TESTED GOOD");
    case Diagnosis::PartState::SEEN_WORKING:
      return F("SEEN WORKING");
    case Diagnosis::PartState::BY_EYE:
      return F("BY EYE");
    default:
      return F("OUT OF REACH");
  }
}

const __FlashStringHelper* testName(Diagnosis::Test test) {
  switch (test) {
    case Diagnosis::Test::BUS_CHECK:
      return F("Bus Check");
    case Diagnosis::Test::HW_DETECTION:
      return F("HW Detection");
    case Diagnosis::Test::ROM_DETECTION:
      return F("ROM Detection");
    case Diagnosis::Test::EI_CHECK:
      return F("EI Check");
    default:
      return F("none");
  }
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
  Globals.logger.warnF(F("Ledger: nothing answers - is the Model I on, the cable seated?"));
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
  } else {
    Globals.logger.infoF(F("Ledger: swapped %s and %s: %S"), from, with, outcomeName(outcome));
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
                       Globals.getBoardRevisionString(), countOf(evidence.passed),
                       countOf(evidence.failed), evidence.machineRan ? F("yes") : F("no"),
                       evidence.pictureGood ? F(" picture=yes") : F(""), Globals.getTargetString());
}

void logEnd() {
  Globals.logger.infoF(F("Ledger: END"));
}

}  // namespace Ledger
