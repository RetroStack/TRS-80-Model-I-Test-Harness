#include "./Ledger.h"

#include "./BoardRevision.h"
#include "./LedgerMap.h"
#include "./LedgerTables.h"
#include "./LedgerText.h"
#include "./TargetMemory.h"
#include "./globals.h"

namespace Ledger {

namespace {

// A ledger line is formatted already (LineWriter, mapLines()): it goes to
// the logger as it is, without a second buffer of the library's on the
// deepest stack there is, below the judged ledger. Its level is the
// logger's one step up.
static_assert((uint8_t)Level::INFO + 1 == ILogger::LOGGER_LEVEL_INFO &&
                  (uint8_t)Level::WARN + 1 == ILogger::LOGGER_LEVEL_WARN &&
                  (uint8_t)Level::ERR + 1 == ILogger::LOGGER_LEVEL_ERROR,
              "Ledger::Level is the logger's level less one");
static_assert(LINE_SIZE <= ILogger::LOG_MESSAGE_SIZE &&
                  MAP_LINE_PREFIX + MAP_LINK_SIZE <= ILogger::LOG_MESSAGE_SIZE,
              "a ledger line fits the line the library formats into");

void logLine(Level level, const char* text) {
  logText((ILogger::Level)((uint8_t)level + 1), text);
}

// Whether a test area has a result from its last run.
bool hasResult(TestArea area) {
  return Globals.hasLastOutcome(area);
}

// The operator found the picture on Test Screens wrong: Globals keeps the
// answer (Diagnosis::Evidence keeps only a picture found right).
bool pictureWrong() {
  return Globals.getPictureJudged() == Picture::WRONG;
}

// The table of parts for what is on the cable and the board revision that
// is set (LedgerTables.h). False when there is none.
bool tableInUse(FaultDictionary::Dictionary& dictionary) {
  return tableFor(Globals.getTarget(), Globals.getBoardRevision(), dictionary);
}

// The table in use, where its boards have a map and it has parts on
// `board`.
bool currentBoard(uint8_t board, FaultDictionary::Dictionary& dictionary) {
  return mapped() && tableInUse(dictionary) && hasBoard(dictionary, board);
}

// The judged ledger into the log, to its END line. Out of line: the line a
// board's map link is written into, some 170 bytes, is not on the stack
// while the page is drawn. After END, where a replay does not read it - the
// evidence does not keep the size - memory above 16K judged by the table of
// a board alone (TargetMemory.h).
__attribute__((noinline)) void logJudged(LineWriter& log,
                                         const FaultDictionary::Dictionary& dictionary,
                                         const Judged& judged) {
  tellLedger(log, dictionary, judged, Globals.getEvidence(), Globals.getSwap(),
             Globals.getAreasRecorded(), hasResult, (uint8_t)Globals.getTarget());
  if (pictureWrong()) {
    log.lookAt(dictionary);
  }
  if (mapped()) {
    mapLines(dictionary, judged, logLine);
  }
  logEnd();
  const uint16_t detectedKB = Globals.getDetectedDRAMSizeKB();
  if (Target::boardAloneAbove16K(Globals.getTarget(), detectedKB)) {
    logWarn(TX("Ledger: table assumes no interface, %uKB answered"), detectedKB);
  }
}

// The ledger judged by its table and told, the log first, then `page` where
// there is one. Out of line: the judged ledger, some 400 bytes, is on the
// stack only where there is a table to judge by, not below the page of a
// ledger without one.
__attribute__((noinline)) void judgeThenTell(Reader* page, LineWriter& log,
                                             const FaultDictionary::Dictionary& dictionary) {
  const Diagnosis::Evidence& evidence = Globals.getEvidence();
  Judged judged;
  judgeLedger(dictionary, evidence, judged);
  logJudged(log, dictionary, judged);
  if (page != nullptr) {
    tellLedger(*page, dictionary, judged, evidence, Globals.getSwap(), Globals.getAreasRecorded(),
               hasResult, (uint8_t)Globals.getTarget());
  }
}

// The ledger told, the log first, after its BEGIN line, then `page` where
// there is one. Out of line, and logBegin() too: the table and the judged
// ledger are not on the stack while "Ledger: BEGIN" is formatted, the
// deepest point there was on the Diagnosis screen.
__attribute__((noinline)) void judgeThenRead(Reader* page) {
  const Diagnosis::Evidence& evidence = Globals.getEvidence();
  LineWriter log = logWriter();
  FaultDictionary::Dictionary dictionary;
  if (!tableInUse(dictionary)) {
    tellWithoutTable(log, evidence);
    logEnd();
    if (page != nullptr) {
      tellWithoutTable(*page, evidence);
    }
    return;
  }
  judgeThenTell(page, log, dictionary);
}

}  // namespace

bool hasAnything() {
  return !Globals.getEvidence().empty() || Globals.getSwap().pending || pictureWrong();
}

bool lookAtWords(void (*visit)(const char* word, void* context), void* context) {
  FaultDictionary::Dictionary dictionary;
  if (!pictureWrong() || !tableInUse(dictionary)) {
    return false;
  }
  forEachByEyeWord(dictionary, visit, context);
  return true;
}

void logEmpty() {
  logInfo(TX("Ledger: empty"));
}

void read(Reader& reader) {
  FaultDictionary::Dictionary dictionary;
  const bool table = tableInUse(dictionary);
  readLedger(reader, table ? &dictionary : nullptr, Globals.getEvidence(), Globals.getSwap(),
             Globals.getAreasRecorded(), hasResult, (uint8_t)Globals.getTarget());
}

void logThenRead(Reader& page) {
  logBegin();
  judgeThenRead(&page);
}

void logLedger() {
  logBegin();
  judgeThenRead(nullptr);
}

// The names are the log's (LedgerLog.h).
const __FlashStringHelper* stateName(Diagnosis::PartState state) {
  return (const __FlashStringHelper*)stateNameOf(state);
}

const __FlashStringHelper* testName(Diagnosis::Test test) {
  return (const __FlashStringHelper*)testNameOf(test);
}

const __FlashStringHelper* areaName(TestArea area) {
  return (const __FlashStringHelper*)areaNameOf((uint8_t)area);
}

bool describePart(uint8_t index, char* name, uint8_t nameSize, char* value, uint8_t valueSize,
                  bool& onInterface) {
  name[0] = '\0';
  value[0] = '\0';
  onInterface = false;
  FaultDictionary::Dictionary dictionary;
  if (!tableInUse(dictionary) || index >= dictionary.partCount) {
    return false;
  }
  onInterface = Internal::nameAndValueOf(dictionary, index, name, nameSize, value, valueSize) ==
                FaultDictionary::EXPANSION_INTERFACE;
  return true;
}

bool mapped() {
  return hasMap(Globals.getTarget(), Globals.getBoardRevision());
}

uint8_t mapBoards() {
  FaultDictionary::Dictionary dictionary;
  if (!mapped() || !tableInUse(dictionary)) {
    return 0;
  }
  uint8_t boards = 0;
  for (uint8_t board = 0; board < FaultDictionary::BOARD_COUNT; board++) {
    if (hasBoard(dictionary, board)) {
      boards = (uint8_t)(boards | (1 << board));
    }
  }
  return boards;
}

bool visitBoard(uint8_t board, void (*visit)(const char* ref, uint8_t state, void* context),
                void* context) {
  FaultDictionary::Dictionary dictionary;
  if (!currentBoard(board, dictionary)) {
    return false;
  }
  Judged judged;
  judgeLedger(dictionary, Globals.getEvidence(), judged);
  forEachPartOn(dictionary, board, [&](uint8_t i, const FaultDictionary::Part& part) {
    visit(part.ref, judged.states[i], context);
    return true;
  });
  return true;
}

bool mapLinkOf(uint8_t board, char* out, uint16_t size) {
  FaultDictionary::Dictionary dictionary;
  if (!currentBoard(board, dictionary)) {
    return false;
  }
  Judged judged;
  judgeLedger(dictionary, Globals.getEvidence(), judged);
  return mapLink(dictionary, judged, board, out, size);
}

// ---------------------------------------------------------------------------
// The ledger in the serial log
// ---------------------------------------------------------------------------

LineWriter logWriter() {
  return LineWriter(logLine, (const char*)Globals.getTargetString(),
                    (const char*)Globals.getBoardRevisionString());
}

__attribute__((noinline)) void logBegin() {
  const Diagnosis::Evidence& evidence = Globals.getEvidence();
  logInfo(TX("Ledger: BEGIN board=%S passed=%u failed=%u ran=%S%S target=%S"),
          Globals.getBoardRevisionString(), evidence.passed.count(), evidence.failed.count(),
          evidence.machineRan ? F("yes") : F("no"),
          evidence.pictureGood ? F(" picture=yes") : F(""), Globals.getTargetString());

  // What the ledger is computed from, for a replay (LedgerLog.h).
  uint16_t results = 0;
  for (uint8_t area = 0; area < LEDGER_AREA_COUNT; area++) {
    if (Globals.hasLastOutcome((TestArea)area)) {
      results = (uint16_t)(results | (1u << area));
    }
  }
  char text[LINE_SIZE];
  const BridgedLines::Record& bridged = Globals.getBridgedLines();
  evidenceLine(text, sizeof(text), (uint8_t)Globals.getTarget(),
               (uint8_t)Globals.getBoardRevision(), evidence, results, Globals.getAreasRecorded(),
               BridgedLines::pairs(bridged), pictureWrong());
  logLine(Level::INFO, text);
  if (swapLine(text, sizeof(text), Globals.getSwap())) {
    logLine(Level::INFO, text);
  }
  // The lines the last Bus Check found following each other: said, not
  // judged (BridgedLines.h). In the same buffer: no other on this chain,
  // the Diagnosis screen's deepest.
  if (BridgedLines::pairs(bridged) != 0) {
    bridgedLine(text, sizeof(text), bridged);
    logLine(Level::WARN, text);
  }
}

void logEnd() {
  logInfo(TX("Ledger: END"));
}

}  // namespace Ledger
