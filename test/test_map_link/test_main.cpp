// The board map's link (MapLink.h): the three links retrostack-web's
// decoder is tested with as well, runs of references, the states two to a
// character, and a link that does not fit.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "LedgerMap.h"
#include "MapLink.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

void setUp() {}
void tearDown() {}

namespace {

const char* const SITE = "https://retrostack.github.io/h/";

// A link for these parts and states, or "" when it does not fit `size`;
// `fitted`, where given, says which.
const char* linkOf(char board, const char* const* refs, const uint8_t* states, uint8_t count,
                   char* out, uint16_t size, bool* fitted = nullptr) {
  MapLink::Builder link(out, size);
  link.begin(board);
  for (uint8_t i = 0; i < count; i++) {
    link.part(refs[i]);
  }
  link.states();
  for (uint8_t i = 0; i < count; i++) {
    link.state(states[i]);
  }
  const bool ended = link.end();
  if (fitted != nullptr) {
    *fitted = ended;
  }
  return out;
}

// The query of a link: what follows the site's address.
const char* queryOf(const char* link) {
  return strncmp(link, SITE, strlen(SITE)) == 0 ? link + strlen(SITE) : "(another site)";
}

const uint8_t NOT_IN_TABLE = 0xFF;

// The state of the part with this reference on this board, or NOT_IN_TABLE
// - R50 is on the Rev G alone, not on the Rev G with an interface.
uint8_t stateOfPart(const FaultDictionary::Dictionary& dictionary, const Ledger::Judged& judged,
                    uint8_t board, const char* ref) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    if (part.board == board && strncmp(part.ref, ref, sizeof(part.ref)) == 0) {
      return judged.states[i];
    }
  }
  return NOT_IN_TABLE;
}

}  // namespace

// The vectors both repositories share.
void test_the_three_shared_links() {
  char out[160];
  const char* const main[] = {"Z1", "Z2", "Z3"};
  const uint8_t mainStates[] = {0, 4, 7};  // suspect, tested good, out of reach
  TEST_ASSERT_EQUAL_STRING("?v=1&b=g&p=Z1-3&s=E_",
                           queryOf(linkOf('g', main, mainStates, 3, out, sizeof(out))));

  const char* const keys[] = {"SW1", "SW2", "Z4"};
  const uint8_t keyStates[] = {2, 3, 5};  // not tested, partly tested, seen working
  TEST_ASSERT_EQUAL_STRING("?v=1&b=k&p=SW1-2.Z4&s=Tv",
                           queryOf(linkOf('k', keys, keyStates, 3, out, sizeof(out))));

  const char* const ei[] = {"J2", "Z1", "Z2"};
  const uint8_t eiStates[] = {6, 1, 0};  // by eye, undecided, suspect
  TEST_ASSERT_EQUAL_STRING("?v=1&b=i&p=J2.Z1-2&s=xH",
                           queryOf(linkOf('i', ei, eiStates, 3, out, sizeof(out))));
}

void test_base64url_is_the_alphabet_of_the_format() {
  const char* const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  for (uint8_t value = 0; value < 64; value++) {
    TEST_ASSERT_EQUAL_CHAR(alphabet[value], MapLink::base64url(value));
  }
}

// A run is broken by a gap, by another prefix, and by the ledger's order -
// the link keeps the order, it does not sort.
void test_runs_follow_the_order_and_break_where_it_does() {
  char out[160];
  const char* const refs[] = {"J4", "Q1", "Q2", "Q3", "R50", "R51", "R58", "Y1", "Z2", "Z1"};
  const uint8_t states[10] = {4, 4, 4, 4, 4, 4, 4, 4, 4, 4};
  TEST_ASSERT_EQUAL_STRING("?v=1&b=g&p=J4.Q1-3.R50-51.R58.Y1.Z2.Z1&s=kkkkk",
                           queryOf(linkOf('g', refs, states, 10, out, sizeof(out))));
}

// An even count needs no pad; an odd one ends with 7 in the low half.
void test_two_states_to_a_character_and_the_pad() {
  char out[160];
  const char* const refs[] = {"Z1", "Z2", "Z3", "Z4"};
  const uint8_t states[] = {7, 7, 1, 2};
  TEST_ASSERT_EQUAL_STRING("?v=1&b=g&p=Z1-4&s=_K",
                           queryOf(linkOf('g', refs, states, 4, out, sizeof(out))));
  TEST_ASSERT_EQUAL_STRING("?v=1&b=g&p=Z1-3&s=_P",
                           queryOf(linkOf('g', refs, states, 3, out, sizeof(out))));
}

// A link that does not fit is no link at all, never a cut one.
void test_a_link_that_does_not_fit_is_empty() {
  const char* const refs[] = {"Z1", "Z2", "Z3"};
  const uint8_t states[] = {0, 4, 7};
  char exact[64];
  linkOf('g', refs, states, 3, exact, sizeof(exact));
  const uint16_t length = (uint16_t)strlen(exact);
  char tight[64];
  TEST_ASSERT_EQUAL_STRING(exact, linkOf('g', refs, states, 3, tight, (uint16_t)(length + 1)));
  bool fitted = true;
  linkOf('g', refs, states, 3, tight, length, &fitted);
  TEST_ASSERT_FALSE(fitted);
  TEST_ASSERT_EQUAL_STRING("", tight);
}

// ---------------------------------------------------------------------------
// The links of the ledger's three tables
// ---------------------------------------------------------------------------

namespace {

// A ledger with nothing recorded, judged.
void judgeNothing(const FaultDictionary::Dictionary& dictionary, Ledger::Judged& judged) {
  Diagnosis::Evidence evidence;
  evidence.clear();
  Ledger::judgeLedger(dictionary, evidence, judged);
}

// The `p` and `s` of one board's link, on a ledger with nothing recorded.
void boardLink(const FaultDictionary::Dictionary& dictionary, uint8_t board, char* out,
               uint16_t size) {
  Ledger::Judged judged;
  judgeNothing(dictionary, judged);
  TEST_ASSERT_TRUE(Ledger::mapLink(dictionary, judged, board, out, size));
}

void assertParts(const char* link, const char* parts, uint16_t count) {
  const char* p = strstr(link, "&p=");
  const char* s = strstr(link, "&s=");
  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_NOT_NULL(s);
  TEST_ASSERT_EQUAL_UINT32(strlen(parts), (uint32_t)(s - (p + 3)));
  TEST_ASSERT_EQUAL_INT(0, strncmp(p + 3, parts, strlen(parts)));
  TEST_ASSERT_EQUAL_UINT32((count + 1) / 2, strlen(s + 3));
}

}  // namespace

// The five lists the site's drift test holds against its boards
// (retrostack-web, harnessLink.test.ts): what each table has on each board.
void test_the_tables_name_their_boards_as_the_site_expects() {
  char link[Ledger::MAP_LINK_SIZE];
  boardLink(DictionaryRevG::dictionary(), FaultDictionary::MAIN_BOARD, link, sizeof(link));
  assertParts(link, "J4.Q1-6.R50-51.R58.Y1.Z1-76", 1 + 6 + 2 + 1 + 1 + 76);
  TEST_ASSERT_EQUAL_INT(0, strncmp(link, "https://retrostack.github.io/h/?v=1&b=g&p=", 42));
  boardLink(DictionaryRevG::dictionary(), FaultDictionary::KEYBOARD, link, sizeof(link));
  assertParts(link, "SW1-65.Z1-4", 69);
  boardLink(DictionaryRevGEi::dictionary(), FaultDictionary::MAIN_BOARD, link, sizeof(link));
  assertParts(link, "J4.Q1-6.R51.R58.Y1.Z1-76", 1 + 6 + 1 + 1 + 1 + 76);
  boardLink(DictionaryRevGEi::dictionary(), FaultDictionary::EXPANSION_INTERFACE, link,
            sizeof(link));
  assertParts(link, "Q1-3.R19.R26-27.Y1.Z1-51", 3 + 1 + 2 + 1 + 51);
  boardLink(DictionaryEi::dictionary(), FaultDictionary::EXPANSION_INTERFACE, link, sizeof(link));
  assertParts(link, "J2.Q1-3.R19.R26-27.Y1.Z1-51", 1 + 3 + 1 + 2 + 1 + 51);
  TEST_ASSERT_FALSE(Ledger::hasBoard(DictionaryEi::dictionary(), FaultDictionary::MAIN_BOARD));
}

// A part by its reference: its state, or none where the table lacks it.
void test_a_part_is_found_by_its_reference_on_its_board() {
  Ledger::Judged judged;
  const FaultDictionary::Dictionary revGEi = DictionaryRevGEi::dictionary();
  judgeNothing(revGEi, judged);
  TEST_ASSERT_EQUAL_UINT8(NOT_IN_TABLE,
                          stateOfPart(revGEi, judged, FaultDictionary::MAIN_BOARD, "R50"));
  TEST_ASSERT_NOT_EQUAL(NOT_IN_TABLE,
                        stateOfPart(revGEi, judged, FaultDictionary::MAIN_BOARD, "Z19"));
  TEST_ASSERT_NOT_EQUAL(NOT_IN_TABLE,
                        stateOfPart(revGEi, judged, FaultDictionary::EXPANSION_INTERFACE, "Z42"));
}

namespace {

const uint8_t MAX_LINES = 4;
char lines[MAX_LINES][Ledger::MAP_LINE_PREFIX + Ledger::MAP_LINK_SIZE];
Ledger::Level levels[MAX_LINES];
uint8_t lineCount = 0;

void keepLine(Ledger::Level level, const char* text) {
  TEST_ASSERT_TRUE(lineCount < MAX_LINES);
  levels[lineCount] = level;
  strncpy(lines[lineCount], text, sizeof(lines[0]) - 1);
  lines[lineCount][sizeof(lines[0]) - 1] = 0;
  lineCount++;
}

void mapLinesOf(const FaultDictionary::Dictionary& dictionary) {
  Ledger::Judged judged;
  judgeNothing(dictionary, judged);
  lineCount = 0;
  Ledger::mapLines(dictionary, judged, keepLine);
}

}  // namespace

// The ledger's last lines, the same for the log and its replay: a line for
// each board of the table, in the dictionary's order of boards, at INFO, and
// each the link mapLink writes behind "Ledger: map ".
void test_the_ledger_ends_with_a_map_line_for_each_board() {
  const FaultDictionary::Dictionary revG = DictionaryRevG::dictionary();
  mapLinesOf(revG);
  TEST_ASSERT_EQUAL_UINT8(2, lineCount);
  TEST_ASSERT_EQUAL_INT(
      0, strncmp(lines[0], "Ledger: map https://retrostack.github.io/h/?v=1&b=g&p=", 54));
  TEST_ASSERT_EQUAL_INT(
      0, strncmp(lines[1], "Ledger: map https://retrostack.github.io/h/?v=1&b=k&p=", 54));
  TEST_ASSERT_TRUE(levels[0] == Ledger::Level::INFO && levels[1] == Ledger::Level::INFO);
  char link[Ledger::MAP_LINK_SIZE];
  boardLink(revG, FaultDictionary::KEYBOARD, link, sizeof(link));
  TEST_ASSERT_EQUAL_STRING(link, lines[1] + Ledger::MAP_LINE_PREFIX);

  mapLinesOf(DictionaryRevGEi::dictionary());
  TEST_ASSERT_EQUAL_UINT8(3, lineCount);
  TEST_ASSERT_NOT_NULL(strstr(lines[2], "&b=i&"));
  mapLinesOf(DictionaryEi::dictionary());
  TEST_ASSERT_EQUAL_UINT8(1, lineCount);
  TEST_ASSERT_NOT_NULL(strstr(lines[0], "&b=i&p=J2."));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_three_shared_links);
  RUN_TEST(test_base64url_is_the_alphabet_of_the_format);
  RUN_TEST(test_runs_follow_the_order_and_break_where_it_does);
  RUN_TEST(test_two_states_to_a_character_and_the_pad);
  RUN_TEST(test_a_link_that_does_not_fit_is_empty);
  RUN_TEST(test_the_tables_name_their_boards_as_the_site_expects);
  RUN_TEST(test_a_part_is_found_by_its_reference_on_its_board);
  RUN_TEST(test_the_ledger_ends_with_a_map_line_for_each_board);
  return UNITY_END();
}
