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

#include "./Diagnosis.h"
#include "./LedgerLog.h"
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

// The same ledger into the serial log alone, its map lines included: the
// system report's (logSystemReport()).
void logLedger();

// The reader that writes the ledger into the serial log, a line per call:
// "Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1" (LedgerLog.h).
LineWriter logWriter();

// "Ledger: BEGIN board=Rev G passed=96 failed=1 ...", and the evidence lines
// a replay computes the ledger again from (LedgerLog.h).
void logBegin();
void logEnd();  // "Ledger: END"

// Whether there is a ledger to read: something is recorded, a swap is being
// judged - after a swap nothing is recorded, and the ledger says what to run
// again - or the picture on Test Screens was judged wrong. The Diagnosis
// screen and the report ask this.
bool hasAnything();
// Where the picture on Test Screens was judged wrong and the table in use
// has the video chain: `visit` once a word of its parts, "Q1-2", in the
// table's order - the parts to look at after the monitor (LedgerLog.h's
// lookAt()). False where there is nothing to list.
bool lookAtWords(void (*visit)(const char* word, void* context), void* context);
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

// Whether the boards of the table in use have a map (LedgerTables.h's
// hasMap()): the board map, its links and the log's "Ledger: map" lines.
// Where there is one there is a table; the Rev D/E table has none.
bool mapped();
// The boards of the table in use, a bit each (1 << FaultDictionary::Board);
// 0 without a table or a map.
uint8_t mapBoards();
// One board of the table in use, judged now: `visit` once a part of it, in
// the table's order, with its state. False without a table, a map or the
// board.
bool visitBoard(uint8_t board, void (*visit)(const char* ref, uint8_t state, void* context),
                void* context);
// The board's link to the site's map (LedgerMap.h), judged now. False
// without a table, a map or the board, or where it does not fit `size`.
bool mapLinkOf(uint8_t board, char* out, uint16_t size);

}  // namespace Ledger

#endif  // LEDGER_H
