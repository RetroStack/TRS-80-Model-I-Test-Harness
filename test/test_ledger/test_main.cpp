// The parts ledger (LedgerRead.h) on the Rev G table, with evidence from the
// board model: what a reader is told and in which order. The suspects come
// the most telling first, twelve by name and the rest as a count; a swap is
// offered only when no test is left that would decide, or that test has
// run; a failure that has passed as well is told as coming and going; and a
// board without a table gets its failures and nothing else.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "DiagnosisKit.h"
#include "LedgerRead.h"
#include "PartLookup.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/ProbeRun.h"
#include "dictionaries/DictionaryRevG.h"

using Diagnosis::PartState;
using Diagnosis::Test;
using DiagnosisKit::evidenceOf;
using DiagnosisKit::REV_G;
using FaultDictionary::Dictionary;
using Ledger::Failure;
using PartLookup::checkedPart;

void setUp() {}
void tearDown() {}

namespace {

// A reader that keeps what it is told.
struct Told : Ledger::Reader {
  static const uint8_t MAX = 40;
  char kinds[64];  // one letter per call, in order: see the members below
  uint8_t calls;
  bool noTableSeen;
  uint8_t byState[(uint8_t)PartState::COUNT];
  char suspects[MAX][12];
  bool alone[MAX];
  uint8_t suspectCount;
  uint8_t more;
  bool offered;
  char offerPart[12];
  char offerWith[12];
  uint8_t notExplained;
  uint8_t comesAndGoes;
  uint8_t withoutTable;
  char comesAndGoesText[40];
  Test nextTest;
  uint8_t then;      // the suite offered with it (Ledger::Reader::next())
  char cleared[64];  // the words of Ledger::CLEARED_BY_SWAP, a blank after each
  bool inCleared;

  Told()
      : calls(0),
        noTableSeen(false),
        suspectCount(0),
        more(0),
        offered(false),
        then(Ledger::NO_SUITE_OFFERED),
        inCleared(false) {
    memset(kinds, 0, sizeof(kinds));
    cleared[0] = '\0';
    memset(byState, 0, sizeof(byState));
    notExplained = comesAndGoes = withoutTable = 0;
    comesAndGoesText[0] = '\0';
    nextTest = Test::NONE;
  }
  void kind(char k) {
    if (calls < sizeof(kinds) - 1) {
      kinds[calls++] = k;
    }
  }

  void noTable() override {
    kind('T');
    noTableSeen = true;
  }
  void counts(const uint8_t* states) override {
    kind('C');
    memcpy(byState, states, sizeof(byState));
  }
  void nothingAnswers() override {
    kind('N');
  }
  void answeredSince() override {
    kind('A');
  }
  void interfaceSilent() override {
    kind('I');
  }
  void swapPending(const char*, const char*, SwapCheck::Outcome, uint8_t) override {
    kind('P');
  }
  void swapOffer(const char* part, const char* with, const char*, uint8_t, uint8_t) override {
    kind('O');
    offered = true;
    strncpy(offerPart, part, sizeof(offerPart) - 1);
    offerPart[sizeof(offerPart) - 1] = '\0';
    strncpy(offerWith, with, sizeof(offerWith) - 1);
    offerWith[sizeof(offerWith) - 1] = '\0';
  }
  void suspect(const char* part, const char*, const char*, bool isAlone) override {
    kind('S');
    if (suspectCount < MAX) {
      strncpy(suspects[suspectCount], part, sizeof(suspects[0]) - 1);
      suspects[suspectCount][sizeof(suspects[0]) - 1] = '\0';
      alone[suspectCount] = isAlone;
      suspectCount++;
    }
  }
  void moreSuspects(uint8_t count) override {
    kind('M');
    more = count;
  }
  void failure(const char* what, Failure failure) override {
    kind('F');
    if (failure == Failure::NOT_EXPLAINED) {
      notExplained++;
    } else if (failure == Failure::COMES_AND_GOES) {
      comesAndGoes++;
      strncpy(comesAndGoesText, what, sizeof(comesAndGoesText) - 1);
      comesAndGoesText[sizeof(comesAndGoesText) - 1] = '\0';
    } else {
      withoutTable++;
    }
  }
  void next(Test test, uint16_t, uint8_t offer) override {
    kind('X');
    nextTest = test;
    then = offer;
  }
  void stateBegin(PartState state, uint8_t) override {
    inCleared = state == Ledger::CLEARED_BY_SWAP;
    kind(inCleared ? 'K' : 'B');
  }
  void word(const char* text) override {
    if (inCleared) {
      strncat(cleared, text, sizeof(cleared) - strlen(cleared) - 2);
      strcat(cleared, " ");
    }
  }
  void stateEnd() override {
    kind('E');
    inCleared = false;
  }

  int indexOf(const char* part) const {
    for (uint8_t i = 0; i < suspectCount; i++) {
      if (strcmp(suspects[i], part) == 0) {
        return i;
      }
    }
    return -1;
  }
};

bool noResult(TestArea) {
  return false;
}
bool everyResult(TestArea) {
  return true;
}
// The tests that have a result, a bit each by TestArea, for ranArea().
uint8_t ran = 0;
bool ranArea(TestArea area) {
  return (ran & (1 << (uint8_t)area)) != 0;
}
const uint8_t MODEL_I = (uint8_t)Target::Kind::MODEL_I;

SwapCheck::Swap noSwap() {
  SwapCheck::Swap swap;
  swap.clear();
  return swap;
}

// Evidence of one probe, failed, and of nothing else.
Diagnosis::Evidence oneFailure(uint8_t probe) {
  Probes::Findings findings;
  findings.clear();
  findings.note(probe, false);
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(findings);
  return evidence;
}

// What every probe that ran found, but the probes of `group`.
Probes::Findings withoutGroup(const Probes::Findings& asked, Probes::Group group) {
  Probes::Findings findings;
  findings.clear();
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    uint8_t index = 0;
    if (asked.ran.has(probe) && Probes::groupOf(probe, index) != group) {
      findings.note(probe, !asked.failed.has(probe));
    }
  }
  return findings;
}

// What a machine's probes find, but for the ROMs': ROMs that ROM Detection
// does not know, which it notes nothing of.
Diagnosis::Evidence withoutRoms(BoardSim::RevGMachine& machine) {
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(withoutGroup(BoardSim::allProbes(machine), Probes::ROM_AREA));
  return evidence;
}

// A Rev G with pin `pin` of part `ref` open, probed; then the fault gone,
// probed again: what failed comes and goes.
Diagnosis::Evidence comesAndGoesAt(const char* ref, uint8_t pin) {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(checkedPart(machine, ref), pin, BoardSim::PinFault::OPEN);
  Diagnosis::Evidence evidence = evidenceOf(machine);
  machine.board.clearFaults();
  evidence.record(BoardSim::runProbes(machine));
  return evidence;
}

void read(Told& told, const Diagnosis::Evidence& evidence, bool (*hasResult)(TestArea),
          const Dictionary* table = &REV_G) {
  Ledger::readLedger(told, table, evidence, noSwap(), 0, hasResult, MODEL_I);
}

}  // namespace

// The log and the screen are told one judgement (Ledger::logThenRead): told
// twice from it, two readers hear what one reader hears from readLedger -
// the counts, the suspects in their order, the swap offered and what is
// worth running next.
void test_one_judgement_tells_the_log_and_the_screen_the_same_ledger() {
  // A dead DRAM: one suspect and its swap. D7 held low beside it: the six
  // on D7 and the DRAM, in the order of what they explain.
  for (uint8_t held = 0; held < 2; held++) {
    BoardSim::RevGMachine machine;
    machine.board.faultPin(checkedPart(machine, "Z19"), 14, BoardSim::PinFault::OPEN);
    if (held != 0) {
      machine.board.stickNet(machine.bus.netOfData(7), BoardSim::L0);
    }
    const Diagnosis::Evidence evidence = evidenceOf(machine);
    Told alone;
    read(alone, evidence, everyResult);
    TEST_ASSERT_TRUE_MESSAGE(held != 0 ? alone.suspectCount >= 7 : alone.offered,
                             "the case has the suspects, or the swap, it is chosen for");

    Ledger::Judged judged;
    Ledger::judgeLedger(REV_G, evidence, judged);
    Told log;
    Told page;
    Ledger::tellLedger(log, REV_G, judged, evidence, noSwap(), 0, everyResult, MODEL_I);
    Ledger::tellLedger(page, REV_G, judged, evidence, noSwap(), 0, everyResult, MODEL_I);
    const Told* told[] = {&log, &page};
    for (const Told* reader : told) {
      TEST_ASSERT_EQUAL_STRING(alone.kinds, reader->kinds);
      TEST_ASSERT_EQUAL_UINT8_ARRAY(alone.byState, reader->byState, sizeof(alone.byState));
      TEST_ASSERT_EQUAL_UINT8(alone.suspectCount, reader->suspectCount);
      for (uint8_t i = 0; i < alone.suspectCount; i++) {
        TEST_ASSERT_EQUAL_STRING(alone.suspects[i], reader->suspects[i]);
      }
      TEST_ASSERT_EQUAL(alone.offered, reader->offered);
      if (alone.offered) {
        TEST_ASSERT_EQUAL_STRING(alone.offerPart, reader->offerPart);
        TEST_ASSERT_EQUAL_STRING(alone.offerWith, reader->offerWith);
      }
      TEST_ASSERT_EQUAL(alone.nextTest, reader->nextTest);
      TEST_ASSERT_EQUAL_UINT8(alone.then, reader->then);
    }
  }
}

// D7 held low leaves six suspects, each of which explains all five of its
// failures; a dead DRAM beside it adds suspects that explain fewer. The six
// come before the DRAM. With two faults no one fault explains everything:
// none of them is told as alone.
void test_the_suspects_come_the_most_telling_first() {
  BoardSim::RevGMachine machine;
  machine.board.stickNet(machine.bus.netOfData(7), BoardSim::L0);
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, BoardSim::PinFault::OPEN);
  Told told;
  read(told, evidenceOf(machine), noResult);

  const int dram = told.indexOf("Z19");
  TEST_ASSERT_TRUE_MESSAGE(dram >= 0, "the dead DRAM is a suspect");
  TEST_ASSERT_FALSE_MESSAGE(told.alone[dram], "Z19 explains bit 3 and not D7");
  static const char* const onD7[] = {"J4", "Z44", "Z60", "Z67", "Z75", "kb.Z4"};
  for (uint8_t i = 0; i < sizeof(onD7) / sizeof(onD7[0]); i++) {
    const int at = told.indexOf(onD7[i]);
    TEST_ASSERT_TRUE_MESSAGE(at >= 0 && at < dram, onD7[i]);
    TEST_ASSERT_FALSE_MESSAGE(told.alone[at], onD7[i]);
  }
}

// One failure that many parts could have caused: twelve are named, and the
// rest are counted, so that the screen and the log stay within bounds.
void test_twelve_suspects_are_named_and_the_rest_counted() {
  uint8_t probe = 0;
  uint8_t most = 0;
  for (uint8_t p = 0; p < Probes::COUNT; p++) {
    Told told;
    read(told, oneFailure(p), noResult);
    if (told.byState[(uint8_t)PartState::SUSPECT] > most) {
      most = told.byState[(uint8_t)PartState::SUSPECT];
      probe = p;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(most > Ledger::SUSPECTS_LISTED,
                           "some single failure has more than twelve suspects");

  Told told;
  read(told, oneFailure(probe), noResult);
  TEST_ASSERT_EQUAL_UINT8(Ledger::SUSPECTS_LISTED, told.suspectCount);
  TEST_ASSERT_EQUAL_UINT8(most - Ledger::SUSPECTS_LISTED, told.more);
  // Named before counted.
  TEST_ASSERT_TRUE(strchr(told.kinds, 'M') > strrchr(told.kinds, 'S'));
}

// A dead DRAM with every probe run: no test is left that would decide, and
// its swap with a 4116 that is tested good is offered. Without the ROM's
// probes ROM Detection is the next test, and the swap waits until it has a
// result. One fault of the DRAM explains every failure: it is told as alone.
void test_a_swap_is_offered_only_when_no_test_is_left_or_it_has_run() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, BoardSim::PinFault::OPEN);
  const Diagnosis::Evidence all = evidenceOf(machine);
  Told everything;
  read(everything, all, noResult);
  TEST_ASSERT_EQUAL((int)Test::NONE, (int)everything.nextTest);
  TEST_ASSERT_TRUE(everything.offered);
  TEST_ASSERT_EQUAL_STRING("Z19", everything.offerPart);
  TEST_ASSERT_EQUAL_STRING("Z18", everything.offerWith);
  const int dram = everything.indexOf("Z19");
  TEST_ASSERT_TRUE_MESSAGE(dram >= 0, "the dead DRAM is a suspect");
  TEST_ASSERT_TRUE_MESSAGE(everything.alone[dram], "Z19 explains every failure");

  Diagnosis::Evidence withoutRom;
  withoutRom.clear();
  withoutRom.record(withoutGroup(BoardSim::runProbes(machine), Probes::ROM_AREA));
  Told waiting;
  read(waiting, withoutRom, noResult);
  TEST_ASSERT_EQUAL((int)Test::ROM_DETECTION, (int)waiting.nextTest);
  TEST_ASSERT_FALSE(waiting.offered);
  Told ran;
  read(ran, withoutRom, everyResult);
  TEST_ASSERT_TRUE(ran.offered);
}

// Failed on one run and passed on the next: told as coming and going, and
// the part stays a suspect.
void test_a_failure_that_has_passed_as_well_comes_and_goes() {
  Told told;
  read(told, comesAndGoesAt("Z19", 14), noResult);
  TEST_ASSERT_EQUAL_UINT8(1, told.comesAndGoes);
  TEST_ASSERT_NOT_NULL(strstr(told.comesAndGoesText, "bit 3"));
  TEST_ASSERT_TRUE(told.indexOf("Z19") >= 0);
}

// A failure that no fault of the table explains - a probe that no class of
// the Rev G table fails - is told as not explained, and as nothing else.
void test_a_failure_no_fault_explains_is_told_as_not_explained() {
  int unexplained = -1;
  for (uint8_t probe = 0; probe < Probes::COUNT && unexplained < 0; probe++) {
    bool inAClass = false;
    for (uint16_t c = 0; c < REV_G.classCount && !inAClass; c++) {
      inAClass = FaultDictionary::fails(REV_G, c, probe);
    }
    unexplained = inAClass ? -1 : probe;
  }
  TEST_ASSERT_TRUE_MESSAGE(unexplained >= 0, "some probe fails in no class of the Rev G table");
  Told told;
  read(told, oneFailure((uint8_t)unexplained), noResult);
  TEST_ASSERT_EQUAL_UINT8(1, told.notExplained);
  TEST_ASSERT_EQUAL_UINT8(0, told.comesAndGoes);
  TEST_ASSERT_EQUAL_UINT8(0, told.withoutTable);
  TEST_ASSERT_NOT_NULL_MESSAGE(strchr(told.kinds, 'F'), told.kinds);
}

// The order the header promises: counts, offer, suspects, failures, next
// test, parts by state.
void test_the_reader_is_told_in_one_order() {
  Told told;
  read(told, comesAndGoesAt("Z19", 14), everyResult);
  const char* order = "COSFXB";
  const char* previous = told.kinds;
  for (const char* k = order; *k != '\0'; k++) {
    const char* at = strchr(told.kinds, *k);
    TEST_ASSERT_NOT_NULL_MESSAGE(at, told.kinds);
    TEST_ASSERT_TRUE_MESSAGE(at >= previous, told.kinds);
    previous = at;
  }
}

// Z19's output stuck low fails bit 3 of the DRAM: with ROMs that ROM
// Detection does not know, as on the bench (swap-follows-the-chip), Z19, the
// two ROMs and the data buffer on that line are suspects. Swapped with Z18,
// its fault is in Z18's socket: bit 2 fails, which passed before the swap.
// The parts on bit 2's line that did not move - the ROMs and the buffer -
// would have failed it then: the swap has cleared them, and only Z18 stays a
// suspect. The table still counts four.
void test_a_swap_the_fault_went_with_clears_the_suspects_that_stayed() {
  BoardSim::RevGMachine before;
  before.board.faultPin(checkedPart(before, "Z19"), 14, BoardSim::PinFault::STUCK_LOW);
  BoardSim::RevGMachine after;
  after.board.faultPin(checkedPart(after, "Z18"), 14, BoardSim::PinFault::STUCK_LOW);
  const Diagnosis::Evidence was = withoutRoms(before);
  const Diagnosis::Evidence since = withoutRoms(after);
  SwapCheck::Swap swap = noSwap();
  swap.begin(DiagnosisKit::partIndex(REV_G, "Z19"), DiagnosisKit::partIndex(REV_G, "Z18"), was, 0,
             false);

  Told told;
  Ledger::readLedger(told, &REV_G, since, swap, 0xFFFF, everyResult, MODEL_I);
  TEST_ASSERT_EQUAL_UINT8(4, told.byState[(uint8_t)PartState::SUSPECT]);
  TEST_ASSERT_EQUAL_UINT8(1, told.suspectCount);
  TEST_ASSERT_EQUAL_STRING("Z18", told.suspects[0]);
  TEST_ASSERT_EQUAL_STRING("Z33 Z34 Z68 ", told.cleared);
  // After the swap's verdict, before the suspect that is left.
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(told.kinds, "PKES"), told.kinds);

  // The same fails as before, with Z18's chip in Z19's socket: the chip
  // was good, and nothing is cleared - every suspect stands.
  Told stayed;
  Ledger::readLedger(stayed, &REV_G, was, swap, 0xFFFF, everyResult, MODEL_I);
  TEST_ASSERT_EQUAL_UINT8(4, stayed.suspectCount);
  TEST_ASSERT_NULL_MESSAGE(strchr(stayed.kinds, 'K'), stayed.kinds);

  // And without a swap the same evidence names all four.
  Told alone;
  read(alone, since, everyResult);
  TEST_ASSERT_EQUAL_UINT8(4, alone.suspectCount);
  TEST_ASSERT_NULL_MESSAGE(strchr(alone.kinds, 'K'), alone.kinds);
}

// A board without a table: the failures, as such, and no counts.
// Where the ledger asks for no test, the suites are offered in turn - the
// main board's two where there is a Model I, EI RAM where there is an
// interface - and then nothing.
void test_the_suites_are_offered_in_turn_and_then_nothing() {
  const uint8_t withEi = (uint8_t)Target::Kind::MODEL_I_WITH_EI;
  const uint8_t eiAlone = (uint8_t)Target::Kind::EI_ALONE;
  const uint8_t dram = (uint8_t)(1 << (uint8_t)TestArea::DRAM);
  const uint8_t vram = (uint8_t)(1 << (uint8_t)TestArea::VRAM);
  const uint8_t eiRam = (uint8_t)(1 << (uint8_t)TestArea::EI_RAM);
  ran = 0;
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestArea::DRAM, Ledger::suiteOffered(MODEL_I, ranArea));
  ran = dram;
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestArea::VRAM, Ledger::suiteOffered(MODEL_I, ranArea));
  ran = (uint8_t)(dram | vram);
  TEST_ASSERT_EQUAL_UINT8(SwapCheck::NO_AREA, Ledger::suiteOffered(MODEL_I, ranArea));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestArea::EI_RAM, Ledger::suiteOffered(withEi, ranArea));
  // An interface alone has nothing at the main board's addresses.
  ran = 0;
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestArea::EI_RAM, Ledger::suiteOffered(eiAlone, ranArea));
  ran = eiRam;
  TEST_ASSERT_EQUAL_UINT8(SwapCheck::NO_AREA, Ledger::suiteOffered(eiAlone, ranArea));
}

// The offer comes with the next test, to the log and the screen alike: none
// while the test the ledger asks for has not run; the first suite once that
// test has run and decided nothing; nothing once every suite has run.
void test_the_offer_comes_with_the_next_test() {
  // A dead DRAM, and every probe but ROM Detection's: the ledger asks for
  // ROM Detection (test_a_swap_is_offered_only_when_no_test_is_left_or_it_has_run).
  BoardSim::RevGMachine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, BoardSim::PinFault::OPEN);
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(withoutGroup(BoardSim::runProbes(machine), Probes::ROM_AREA));
  Told asked;
  read(asked, evidence, noResult);
  TEST_ASSERT_EQUAL_MESSAGE((int)Test::ROM_DETECTION, (int)asked.nextTest,
                            "the case is one that asks for a test");
  TEST_ASSERT_EQUAL_UINT8(Ledger::NO_SUITE_OFFERED, asked.then);

  ran = (uint8_t)(1 << (uint8_t)SwapCheck::areaOfTest(asked.nextTest));
  Told passedOver;
  read(passedOver, evidence, ranArea);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestArea::DRAM, passedOver.then);

  Told allRun;
  read(allRun, evidence, everyResult);
  TEST_ASSERT_EQUAL_UINT8(SwapCheck::NO_AREA, allRun.then);

  // The screen has one NEXT line: ROM Detection while it has not run, the
  // suite in its place once it has, and nothing once every suite has run.
  const uint8_t noSwap = SwapCheck::NO_AREA;
  TEST_ASSERT_TRUE(Ledger::testStands(asked.nextTest, asked.then, noSwap));
  TEST_ASSERT_FALSE_MESSAGE(Ledger::testStands(passedOver.nextTest, passedOver.then, noSwap),
                            "ROM Detection has run: the suite is NEXT, not it");
  TEST_ASSERT_FALSE_MESSAGE(Ledger::testStands(allRun.nextTest, allRun.then, noSwap),
                            "ROM Detection has run: nothing is NEXT, not it");
}

// Whether the test the ledger asks for stands: it does while it has not
// run, and an operator's test only where no suite goes before it; never
// where none is asked, or where a swap owes a test to run again first.
void test_the_test_asked_stands_only_where_nothing_takes_its_place() {
  const uint8_t dram = (uint8_t)TestArea::DRAM;
  const uint8_t none = SwapCheck::NO_AREA;
  const uint8_t standing = Ledger::NO_SUITE_OFFERED;
  // Not run: it stands. Run: the suite, or nothing, in its place.
  TEST_ASSERT_TRUE(Ledger::testStands(Test::ROM_DETECTION, standing, none));
  TEST_ASSERT_FALSE(Ledger::testStands(Test::ROM_DETECTION, dram, none));
  TEST_ASSERT_FALSE(Ledger::testStands(Test::ROM_DETECTION, none, none));
  // The operator's tests wait for the suites.
  TEST_ASSERT_TRUE(Ledger::testStands(Test::KEYBOARD, standing, none));
  TEST_ASSERT_FALSE(Ledger::testStands(Test::KEYBOARD, dram, none));
  TEST_ASSERT_FALSE(Ledger::testStands(Test::EI_WRITES, (uint8_t)TestArea::EI_RAM, none));
  // None asked, or a swap's test first.
  TEST_ASSERT_FALSE(Ledger::testStands(Test::NONE, standing, none));
  TEST_ASSERT_FALSE(Ledger::testStands(Test::NONE, dram, none));
  TEST_ASSERT_FALSE(
      Ledger::testStands(Test::ROM_DETECTION, standing, (uint8_t)TestArea::BUS_CHECK));
}

void test_without_a_table_only_the_failures_are_told() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, BoardSim::PinFault::OPEN);
  const Diagnosis::Evidence evidence = evidenceOf(machine);
  Told told;
  read(told, evidence, noResult, nullptr);
  TEST_ASSERT_TRUE(told.noTableSeen);
  TEST_ASSERT_EQUAL_CHAR('T', told.kinds[0]);
  TEST_ASSERT_NULL(strchr(told.kinds, 'C'));
  TEST_ASSERT_NULL(strchr(told.kinds, 'S'));
  TEST_ASSERT_TRUE(told.withoutTable > 0);
}

// Everything a machine answers failed once - it was off, or the cable was
// loose - and has passed since: no "Nothing answers", but a word that it
// answered after all.
void test_a_machine_off_then_on_is_not_one_where_nothing_answers() {
  Probes::Findings off;
  off.clear();
  off.note(Probes::id(Probes::ROM_DRIVEN), false);
  off.note(Probes::id(Probes::MODE_LATCH), false);
  for (uint8_t bit = 0; bit < 8; bit++) {
    off.note(Probes::id(Probes::VIDEO_BIT, bit), false);
    off.note(Probes::id(Probes::DRAM_BIT, bit), false);
  }
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(off);
  Told first;
  read(first, evidence, noResult);
  TEST_ASSERT_NOT_NULL(strchr(first.kinds, 'N'));
  TEST_ASSERT_NULL(strchr(first.kinds, 'A'));

  BoardSim::RevGMachine machine;
  evidence.record(BoardSim::runProbes(machine));
  Told then;
  read(then, evidence, noResult);
  TEST_ASSERT_NULL(strchr(then.kinds, 'N'));
  TEST_ASSERT_NOT_NULL(strchr(then.kinds, 'A'));
}

// A Rev G with the lower-case modification set keeps no bit 6 of video RAM
// (ProbeEvidence::keepForBoard). Off, it is still a machine where nothing
// answers, and the Rev G ledger says so first.
void test_nothing_answers_on_a_board_that_keeps_no_bit_6() {
  Probes::Findings off;
  off.clear();
  off.note(Probes::id(Probes::ROM_DRIVEN), false);
  off.note(Probes::id(Probes::MODE_LATCH), false);
  off.noteBits(Probes::VIDEO_BIT, 0, 0xFF, 0xFF);
  off.noteBits(Probes::DRAM_BIT, 0, 0xFF, 0xFF);
  ProbeEvidence::keepForBoard(BoardRevision::REV_G, true, off);
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(off);
  Told told;
  read(told, evidence, noResult);
  TEST_ASSERT_NOT_NULL(strchr(told.kinds, 'N'));
  TEST_ASSERT_NULL(strchr(told.kinds, 'A'));
}

// HW Detection's quick probe passes a bit; the DRAM suite fails it for one
// bad cell among all of them. That is one finding, a failure - not a fault
// that comes and goes - and a later quick probe of the bit does not undo it.
// A pass and a failure that are both the suite's do come and go.
void test_one_bad_cell_the_quick_probe_missed_is_a_failure() {
  const uint8_t bit3 = Probes::id(Probes::DRAM_BIT, 3);
  BoardSim::RevGMachine machine;
  Diagnosis::Evidence evidence;
  evidence.clear();
  ProbeEvidence::RamSuites suites;
  suites.clear();
  Probes::Findings quick = BoardSim::runProbes(machine);  // all passed
  ProbeEvidence::supersedeQuickPasses(false, quick, evidence.passed, suites);
  evidence.record(quick);

  Probes::Findings suite;
  suite.clear();
  suite.note(bit3, false);
  ProbeEvidence::supersedeQuickPasses(true, suite, evidence.passed, suites);
  evidence.record(suite);
  TEST_ASSERT_FALSE(evidence.comesAndGoes(bit3));
  Told told;
  read(told, evidence, noResult);
  TEST_ASSERT_EQUAL_UINT8(0, told.comesAndGoes);
  TEST_ASSERT_TRUE(told.indexOf("Z19") >= 0);

  Probes::Findings again = BoardSim::runProbes(machine);
  ProbeEvidence::supersedeQuickPasses(false, again, evidence.passed, suites);
  evidence.record(again);
  TEST_ASSERT_FALSE(evidence.comesAndGoes(bit3));

  // The suite passes the bit on a later run: that comes and goes.
  Probes::Findings passes;
  passes.clear();
  passes.note(bit3, true);
  ProbeEvidence::supersedeQuickPasses(true, passes, evidence.passed, suites);
  evidence.record(passes);
  TEST_ASSERT_TRUE(evidence.comesAndGoes(bit3));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_suspects_come_the_most_telling_first);
  RUN_TEST(test_twelve_suspects_are_named_and_the_rest_counted);
  RUN_TEST(test_a_swap_is_offered_only_when_no_test_is_left_or_it_has_run);
  RUN_TEST(test_a_failure_that_has_passed_as_well_comes_and_goes);
  RUN_TEST(test_a_failure_no_fault_explains_is_told_as_not_explained);
  RUN_TEST(test_the_reader_is_told_in_one_order);
  RUN_TEST(test_a_swap_the_fault_went_with_clears_the_suspects_that_stayed);
  RUN_TEST(test_one_judgement_tells_the_log_and_the_screen_the_same_ledger);
  RUN_TEST(test_without_a_table_only_the_failures_are_told);
  RUN_TEST(test_the_suites_are_offered_in_turn_and_then_nothing);
  RUN_TEST(test_the_offer_comes_with_the_next_test);
  RUN_TEST(test_the_test_asked_stands_only_where_nothing_takes_its_place);
  RUN_TEST(test_a_machine_off_then_on_is_not_one_where_nothing_answers);
  RUN_TEST(test_nothing_answers_on_a_board_that_keeps_no_bit_6);
  RUN_TEST(test_one_bad_cell_the_quick_probe_missed_is_a_failure);
  return UNITY_END();
}
