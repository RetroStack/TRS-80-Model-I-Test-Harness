// RevisionHints.h: which boards fit what was seen. The rules, and then what
// each board model shows of the three signs.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include <string>

#include "Detection.h"
#include "ModelIo.h"
#include "RevisionHints.h"
#include "boardsim/ProbeRun.h"

using RevisionHints::Signs;

void setUp() {}
void tearDown() {}

namespace {

std::string textOf(uint8_t boards) {
  char text[RevisionHints::TEXT_SIZE];
  RevisionHints::describe(boards, text, sizeof(text));
  return text;
}

// A board that answers, checked and probed, with nothing unusual.
Signs answering(bool pin39Low) {
  const Signs signs = {true, pin39Low, true, false, true, false};
  return signs;
}

// The three signs as a machine of the board model shows them: pin 39 with
// the Mega's pull-up, RAS* and CAS* in the bus check, bit 6 of video RAM by
// hardware detection's own probe.

Signs signsOf(BoardSim::Revision revision) {
  BoardSim::ModelIMachine machine(revision);
  Signs signs = {false, false, false, false, false, false};
  const uint16_t net = machine.board.connectorNet(machine.main, "J4", 39);
  const int pin = machine.board.addDriver(net);
  machine.board.drive(pin, BoardSim::LZ, true);
  signs.pin39Low = machine.board.level(net) == BoardSim::L0;

  const Probes::Findings findings = BoardSim::runProbes(machine);
  signs.busChecked = findings.ran.has(Probes::id(Probes::CONTROL_NOT_HIGH, 0));
  signs.rasCasHeldHigh = findings.failed.has(Probes::id(Probes::CONTROL_NOT_HIGH, 0)) &&
                         findings.failed.has(Probes::id(Probes::CONTROL_NOT_HIGH, 2));
  signs.modelIAnswers = findings.ran.has(Probes::id(Probes::ROM_DRIVEN)) &&
                        !findings.failed.has(Probes::id(Probes::ROM_DRIVEN));

  BasicModelIo<BoardSim::SimBus> io(machine.bus);
  const Detection::LowerCaseProbe video = Detection::lowerCaseMod(io);
  signs.videoKnown = video.verdict != Detection::LowerCase::INCONCLUSIVE;
  signs.storesBit6 = video.verdict == Detection::LowerCase::FITTED;
  return signs;
}

}  // namespace

// ---------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------

void test_a_board_that_does_not_answer_gives_no_hint() {
  // Switched off, the +5 V of an older board reads as ground too.
  Signs signs = {false, true, false, false, false, false};
  TEST_ASSERT_EQUAL_HEX8(RevisionHints::ALL, RevisionHints::fitting(signs));
  TEST_ASSERT_FALSE(RevisionHints::narrows(RevisionHints::fitting(signs)));
}

void test_pin_39_splits_the_boards_in_two() {
  Signs signs = {true, true, false, false, false, false};
  TEST_ASSERT_EQUAL_STRING("Rev G or Japanese", textOf(RevisionHints::fitting(signs)).c_str());
  signs.pin39Low = false;
  TEST_ASSERT_EQUAL_STRING("Rev A, D or E", textOf(RevisionHints::fitting(signs)).c_str());
}

void test_ras_and_cas_held_is_a_rev_a_and_let_go_is_not() {
  Signs signs = answering(false);
  signs.rasCasHeldHigh = true;
  TEST_ASSERT_EQUAL_STRING("Rev A", textOf(RevisionHints::fitting(signs)).c_str());
  signs.rasCasHeldHigh = false;
  TEST_ASSERT_EQUAL_STRING("Rev D or E", textOf(RevisionHints::fitting(signs)).c_str());
  // Not checked: nothing is said about it either way.
  signs.busChecked = false;
  TEST_ASSERT_EQUAL_STRING("Rev A, D or E", textOf(RevisionHints::fitting(signs)).c_str());
}

void test_seven_bits_of_video_ram_is_not_a_japanese_board() {
  Signs signs = answering(true);
  TEST_ASSERT_EQUAL_STRING("Rev G", textOf(RevisionHints::fitting(signs)).c_str());
  // Eight bits: a Japanese board, or a Rev G with the lower-case modification.
  signs.storesBit6 = true;
  TEST_ASSERT_EQUAL_STRING("Rev G or Japanese", textOf(RevisionHints::fitting(signs)).c_str());
  // No answer from video RAM: nothing is said.
  signs.videoKnown = false;
  signs.storesBit6 = false;
  TEST_ASSERT_EQUAL_STRING("Rev G or Japanese", textOf(RevisionHints::fitting(signs)).c_str());
}

void test_signs_that_fit_no_board_together_give_none() {
  // Ground on pin 39 and RAS*, CAS* held: no board is both.
  Signs signs = answering(true);
  signs.rasCasHeldHigh = true;
  TEST_ASSERT_EQUAL_HEX8(0, RevisionHints::fitting(signs));
  TEST_ASSERT_EQUAL_STRING("", textOf(0).c_str());
  // And that is not held against whatever is set.
  TEST_ASSERT_FALSE(RevisionHints::contradicts(BoardRevision::REV_G, 0));
}

void test_a_setting_that_does_not_fit_is_said_and_no_setting_is_not() {
  const uint8_t older = RevisionHints::REV_A | RevisionHints::REV_D | RevisionHints::REV_E;
  TEST_ASSERT_TRUE(RevisionHints::contradicts(BoardRevision::REV_G, older));
  TEST_ASSERT_TRUE(RevisionHints::contradicts(BoardRevision::REV_TEC_20, older));
  TEST_ASSERT_FALSE(RevisionHints::contradicts(BoardRevision::REV_D, older));
  TEST_ASSERT_FALSE(RevisionHints::contradicts(BoardRevision::UNKNOWN, older));
  TEST_ASSERT_FALSE(RevisionHints::contradicts(BoardRevision::REV_E, RevisionHints::ALL));
  TEST_ASSERT_TRUE(RevisionHints::contradicts(BoardRevision::REV_TEC_50, RevisionHints::REV_G));
  TEST_ASSERT_FALSE(RevisionHints::contradicts(BoardRevision::REV_TEC_50,
                                               RevisionHints::REV_G | RevisionHints::JAPANESE));
}

// The Board Rev menu's "fits": each revision in a set that narrows, the
// five Japanese boards together; none where every board fits, where none
// does or HW Detection has not run (0), and never Unknown.
void test_the_rows_that_fit_are_those_of_a_set_that_narrows() {
  const uint8_t older = RevisionHints::REV_A | RevisionHints::REV_D | RevisionHints::REV_E;
  TEST_ASSERT_TRUE(RevisionHints::fits(BoardRevision::REV_D, older));
  TEST_ASSERT_TRUE(RevisionHints::fits(BoardRevision::REV_A, older));
  TEST_ASSERT_FALSE(RevisionHints::fits(BoardRevision::REV_G, older));
  TEST_ASSERT_FALSE(RevisionHints::fits(BoardRevision::REV_TEC_10, older));
  const uint8_t ground = RevisionHints::REV_G | RevisionHints::JAPANESE;
  TEST_ASSERT_TRUE(RevisionHints::fits(BoardRevision::REV_G, ground));
  TEST_ASSERT_TRUE(RevisionHints::fits(BoardRevision::REV_TEC_10, ground));
  TEST_ASSERT_TRUE(RevisionHints::fits(BoardRevision::REV_TEC_50, ground));
  TEST_ASSERT_FALSE(RevisionHints::fits(BoardRevision::REV_E, ground));
  for (uint8_t revision = 0; revision < BOARD_REVISION_COUNT; revision++) {
    TEST_ASSERT_FALSE_MESSAGE(RevisionHints::fits((BoardRevision)revision, RevisionHints::ALL),
                              "nothing ruled out");
    TEST_ASSERT_FALSE_MESSAGE(RevisionHints::fits((BoardRevision)revision, 0),
                              "none fits, or not run");
    TEST_ASSERT_FALSE(RevisionHints::fits(BoardRevision::UNKNOWN, (uint8_t)(1u << revision % 5)));
  }
}

void test_every_set_is_said_and_fits_its_buffer() {
  for (uint8_t boards = 0; boards <= RevisionHints::ALL; boards++) {
    char text[64];
    RevisionHints::describe(boards, text, sizeof(text));
    TEST_ASSERT_TRUE_MESSAGE(strlen(text) < RevisionHints::TEXT_SIZE, text);
    TEST_ASSERT_EQUAL(boards == 0, text[0] == '\0');
  }
  TEST_ASSERT_EQUAL_STRING("Rev A, D, E, G or Japanese", textOf(RevisionHints::ALL).c_str());
  TEST_ASSERT_EQUAL_STRING("Japanese", textOf(RevisionHints::JAPANESE).c_str());
  char cut[6];
  RevisionHints::describe(RevisionHints::ALL, cut, sizeof(cut));
  TEST_ASSERT_EQUAL_STRING("Rev A", cut);
}

void test_what_a_rev_a_holds_is_forgiven_on_a_rev_a_and_nothing_else_is() {
  // RAS* and CAS* high, MUX low: bits 0 and 2, and bit 1.
  uint16_t high = 0x0005;
  uint16_t low = 0x0002;
  TEST_ASSERT_TRUE(RevisionHints::showsRevAPattern(high, low));
  TEST_ASSERT_TRUE(RevisionHints::forgiveRevA(high, low));
  TEST_ASSERT_EQUAL_HEX16(0, high);
  TEST_ASSERT_EQUAL_HEX16(0, low);

  // RD* stuck high as well, and WR* low: those stay.
  high = 0x000D;
  low = 0x0012;
  TEST_ASSERT_TRUE(RevisionHints::forgiveRevA(high, low));
  TEST_ASSERT_EQUAL_HEX16(0x0008, high);
  TEST_ASSERT_EQUAL_HEX16(0x0010, low);

  // RAS* held LOW is not what the board does: it stays a stuck line.
  high = 0x0004;
  low = 0x0003;
  RevisionHints::forgiveRevA(high, low);
  TEST_ASSERT_EQUAL_HEX16(0x0001, low);
  TEST_ASSERT_FALSE(RevisionHints::showsRevAPattern(0x0004, 0x0003));

  // Nothing held: nothing forgiven.
  high = 0;
  low = 0;
  TEST_ASSERT_FALSE(RevisionHints::forgiveRevA(high, low));
  // Two of the three are not the pattern.
  TEST_ASSERT_FALSE(RevisionHints::showsRevAPattern(0x0005, 0x0000));
  TEST_ASSERT_FALSE(RevisionHints::showsRevAPattern(0x0001, 0x0002));
}

void test_the_rev_a_model_shows_exactly_that_pattern_and_the_others_none_of_it() {
  // The bus check on the board models, as masks of control lines.
  const BoardSim::Revision revisions[4] = {BoardSim::Revision::A, BoardSim::Revision::D,
                                           BoardSim::Revision::E, BoardSim::Revision::G};
  for (uint8_t r = 0; r < 4; r++) {
    BoardSim::ModelIMachine machine(revisions[r]);
    const Probes::Findings findings = BoardSim::runProbes(machine);
    uint16_t high = 0;
    uint16_t low = 0;
    for (uint8_t line = 0; line < 7; line++) {
      high = (uint16_t)(high |
                        (findings.failed.has(Probes::id(Probes::CONTROL_NOT_HIGH, line)) ? 1 << line
                                                                                         : 0));
      low = (uint16_t)(low |
                       (findings.failed.has(Probes::id(Probes::CONTROL_NOT_LOW, line)) ? 1 << line
                                                                                       : 0));
    }
    if (revisions[r] == BoardSim::Revision::A) {
      TEST_ASSERT_EQUAL_HEX16(RevisionHints::REV_A_HOLDS_HIGH, high);
      TEST_ASSERT_EQUAL_HEX16(RevisionHints::REV_A_HOLDS_LOW, low);
    } else {
      TEST_ASSERT_EQUAL_HEX16(0, high);
      TEST_ASSERT_EQUAL_HEX16(0, low);
    }
  }
}

// A Japanese board's pack holds D0-D7 high. Set to one of those boards, the
// lines that gave way to a LOW drive are not counted; one that did not is
// held by more than the pack and stays. On a US board, or one not set, all
// of them stay - a FAIL - and all eight giving way is the hint to set Board
// Rev.
void test_what_a_japanese_board_pack_holds_is_forgiven_there_and_hinted_elsewhere() {
  const BoardRevision japanese[] = {BoardRevision::REV_TEC_10, BoardRevision::REV_TEC_20,
                                    BoardRevision::REV_TEC_50};
  for (uint8_t i = 0; i < 3; i++) {
    uint16_t high = 0x00FF;
    TEST_ASSERT_TRUE(RevisionHints::forgivePullUpPack(japanese[i], high, 0xFF));
    TEST_ASSERT_EQUAL_HEX16(0, high);
  }
  // D3 shorted to +5 V does not give way: it stays a stuck line.
  uint16_t high = 0x00FF;
  TEST_ASSERT_TRUE(RevisionHints::forgivePullUpPack(BoardRevision::REV_TEC_20, high, 0xF7));
  TEST_ASSERT_EQUAL_HEX16(0x0008, high);
  TEST_ASSERT_FALSE(RevisionHints::showsPullUpPack(0x00FF, 0xF7));
  // Nothing held: nothing forgiven.
  high = 0;
  TEST_ASSERT_FALSE(RevisionHints::forgivePullUpPack(BoardRevision::REV_TEC_20, high, 0x00));

  const BoardRevision others[] = {BoardRevision::UNKNOWN, BoardRevision::REV_A,
                                  BoardRevision::REV_D, BoardRevision::REV_E, BoardRevision::REV_G};
  for (uint8_t i = 0; i < 5; i++) {
    high = 0x00FF;
    TEST_ASSERT_FALSE(RevisionHints::forgivePullUpPack(others[i], high, 0xFF));
    TEST_ASSERT_EQUAL_HEX16(0x00FF, high);
  }
  TEST_ASSERT_TRUE(RevisionHints::showsPullUpPack(0x00FF, 0xFF));
  // Seven of the eight is not the pack.
  TEST_ASSERT_FALSE(RevisionHints::showsPullUpPack(0x007F, 0xFF));
  TEST_ASSERT_FALSE(RevisionHints::showsPullUpPack(0x00FF, 0x7F));
}

// ---------------------------------------------------------------------------
// What the board models show
// ---------------------------------------------------------------------------

void test_a_rev_g_is_told_apart_from_all_others() {
  const Signs signs = signsOf(BoardSim::Revision::G);
  TEST_ASSERT_TRUE(signs.modelIAnswers && signs.pin39Low && signs.busChecked);
  TEST_ASSERT_FALSE(signs.rasCasHeldHigh);
  TEST_ASSERT_TRUE(signs.videoKnown && !signs.storesBit6);
  TEST_ASSERT_EQUAL_STRING("Rev G", textOf(RevisionHints::fitting(signs)).c_str());
}

void test_rev_d_and_rev_e_look_the_same() {
  const Signs d = signsOf(BoardSim::Revision::D);
  const Signs e = signsOf(BoardSim::Revision::E);
  TEST_ASSERT_FALSE(d.pin39Low || e.pin39Low);
  TEST_ASSERT_FALSE(d.rasCasHeldHigh || e.rasCasHeldHigh);
  TEST_ASSERT_EQUAL_STRING("Rev D or E", textOf(RevisionHints::fitting(d)).c_str());
  TEST_ASSERT_EQUAL_STRING("Rev D or E", textOf(RevisionHints::fitting(e)).c_str());
}

void test_a_rev_a_gives_itself_away_by_holding_ras_and_cas() {
  const Signs signs = signsOf(BoardSim::Revision::A);
  TEST_ASSERT_TRUE(signs.modelIAnswers);
  TEST_ASSERT_FALSE(signs.pin39Low);
  TEST_ASSERT_TRUE(signs.rasCasHeldHigh);
  TEST_ASSERT_EQUAL_STRING("Rev A", textOf(RevisionHints::fitting(signs)).c_str());
  TEST_ASSERT_TRUE(RevisionHints::contradicts(BoardRevision::REV_G, RevisionHints::fitting(signs)));
  TEST_ASSERT_FALSE(
      RevisionHints::contradicts(BoardRevision::REV_A, RevisionHints::fitting(signs)));
}

void test_a_japanese_board_shows_ground_on_pin_39_and_all_eight_bits() {
  // The pin-39 hint does not tell it from a Rev G; nothing it shows says it
  // is not one of the Japanese boards, and pin 39 says it is no older US
  // board.
  const Signs signs = signsOf(BoardSim::Revision::JAP20);
  TEST_ASSERT_TRUE(signs.modelIAnswers && signs.pin39Low && signs.busChecked);
  TEST_ASSERT_FALSE(signs.rasCasHeldHigh);
  TEST_ASSERT_TRUE(signs.videoKnown && signs.storesBit6);
  const uint8_t boards = RevisionHints::fitting(signs);
  TEST_ASSERT_EQUAL_STRING("Rev G or Japanese", textOf(boards).c_str());
  TEST_ASSERT_FALSE(RevisionHints::contradicts(BoardRevision::REV_TEC_20, boards));
  TEST_ASSERT_FALSE(RevisionHints::contradicts(BoardRevision::REV_TEC_50, boards));
  TEST_ASSERT_TRUE(RevisionHints::contradicts(BoardRevision::REV_D, boards));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_board_that_does_not_answer_gives_no_hint);
  RUN_TEST(test_pin_39_splits_the_boards_in_two);
  RUN_TEST(test_ras_and_cas_held_is_a_rev_a_and_let_go_is_not);
  RUN_TEST(test_seven_bits_of_video_ram_is_not_a_japanese_board);
  RUN_TEST(test_signs_that_fit_no_board_together_give_none);
  RUN_TEST(test_a_setting_that_does_not_fit_is_said_and_no_setting_is_not);
  RUN_TEST(test_the_rows_that_fit_are_those_of_a_set_that_narrows);
  RUN_TEST(test_every_set_is_said_and_fits_its_buffer);
  RUN_TEST(test_what_a_rev_a_holds_is_forgiven_on_a_rev_a_and_nothing_else_is);
  RUN_TEST(test_the_rev_a_model_shows_exactly_that_pattern_and_the_others_none_of_it);
  RUN_TEST(test_what_a_japanese_board_pack_holds_is_forgiven_there_and_hinted_elsewhere);
  RUN_TEST(test_a_rev_g_is_told_apart_from_all_others);
  RUN_TEST(test_rev_d_and_rev_e_look_the_same);
  RUN_TEST(test_a_rev_a_gives_itself_away_by_holding_ras_and_cas);
  RUN_TEST(test_a_japanese_board_shows_ground_on_pin_39_and_all_eight_bits);
  return UNITY_END();
}
