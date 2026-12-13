// The Rev G main board as scripts/boardsim/gen_board.py writes it from the
// reference's netlist: that the generated tables are a board the simulator
// can power up, and that its expansion connector carries what the Model I's
// documentation says it carries.
#include <stdint.h>
#include <unity.h>

#include "PartLookup.h"
#include "boardsim/BoardSim.h"
#include "boardsim/boards/BoardRevG.h"

using BoardSim::Board;
using BoardSim::L0;
using BoardSim::L1;
using PartLookup::checkedNet;

void setUp() {}
void tearDown() {}

namespace {

struct ConnectorPin {
  uint8_t pin;
  const char* net;
};

// The Model I's expansion connector, from its documentation (not from the
// netlist this board was generated from).
const ConnectorPin EXPANSION_CONNECTOR[] = {
    {1, "~{RAS}"},   {2, "~{SYSRES}"}, {3, "~{CAS}"},    {4, "A10"},    {5, "A12"},
    {6, "A13"},      {7, "A15"},       {9, "A11"},       {10, "A14"},   {11, "A8"},
    {12, "~{OUT}"},  {13, "~{WR}"},    {14, "~{INTAK}"}, {15, "~{RD}"}, {16, "MUX"},
    {17, "A9"},      {18, "D4"},       {19, "~{IN}"},    {20, "D7"},    {21, "~{INT}"},
    {22, "D1"},      {23, "~{TEST}"},  {24, "D6"},       {25, "A0"},    {26, "D3"},
    {27, "A1"},      {28, "D5"},       {30, "D0"},       {31, "A4"},    {32, "D2"},
    {33, "~{WAIT}"}, {34, "A3"},       {35, "A5"},       {36, "A7"},    {38, "A6"},
    {40, "A2"},
};

}  // namespace

void test_the_board_powers_up_and_comes_to_rest() {
  Board board;
  board.add(BoardRevG::DEF);
  board.powerUp();
  TEST_ASSERT_FALSE_MESSAGE(board.unstable(), board.unstableAt());
  TEST_ASSERT_EQUAL_UINT32(0, board.contentions());
}

void test_the_expansion_connector_carries_the_documented_lines() {
  Board board;
  board.add(BoardRevG::DEF);
  board.powerUp();
  for (size_t i = 0; i < sizeof(EXPANSION_CONNECTOR) / sizeof(EXPANSION_CONNECTOR[0]); i++) {
    const uint16_t named = checkedNet(board, BoardRevG::DEF, EXPANSION_CONNECTOR[i].net);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(named, board.connectorNet(0, "J4", EXPANSION_CONNECTOR[i].pin),
                                     EXPANSION_CONNECTOR[i].net);
  }
  // Ground on 8, 29 and 37 - and on 39, which is +5 V on the older boards
  // (docs/constraints.md, section 21).
  const uint8_t ground[] = {8, 29, 37, 39};
  for (size_t i = 0; i < sizeof(ground); i++) {
    TEST_ASSERT_EQUAL_UINT16(checkedNet(board, BoardRevG::DEF, "GND"),
                             board.connectorNet(0, "J4", ground[i]));
  }
}

void test_the_shared_lines_have_their_pull_ups() {
  // TEST*, INT* and WAIT* each have a 4.7k pull-up on the main board
  // (docs/constraints.md, section 22). Nothing else holds them.
  Board board;
  board.add(BoardRevG::DEF);
  board.powerUp();
  TEST_ASSERT_EQUAL(L1, board.level(checkedNet(board, BoardRevG::DEF, "~{TEST}")));
  TEST_ASSERT_EQUAL(L1, board.level(checkedNet(board, BoardRevG::DEF, "~{INT}")));
  TEST_ASSERT_EQUAL(L1, board.level(checkedNet(board, BoardRevG::DEF, "~{WAIT}")));
  TEST_ASSERT_EQUAL(L0, board.level(checkedNet(board, BoardRevG::DEF, "GND")));
  TEST_ASSERT_EQUAL(L1, board.level(checkedNet(board, BoardRevG::DEF, "+5V")));
}

void test_which_parts_are_simulated() {
  Board board;
  board.add(BoardRevG::DEF);
  TEST_ASSERT_EQUAL_UINT32(230, board.partCount());
  // Memories, gates and buffers are; the Z80, the counters of the video
  // chain and everything analogue are not.
  const char* simulated[] = {"Z19", "Z21", "Z33", "Z34", "Z45", "Z59",
                             "Z67", "Z75", "Z3",  "Z71", "Z41"};
  for (size_t i = 0; i < sizeof(simulated) / sizeof(simulated[0]); i++) {
    TEST_ASSERT_TRUE_MESSAGE(board.part(simulated[i]) >= 0, simulated[i]);
    TEST_ASSERT_TRUE_MESSAGE(board.partDef(board.part(simulated[i])).simulated, simulated[i]);
  }
  const char* notSimulated[] = {"Z40", "Z4", "Z29", "Z56", "Z12", "Z1"};
  for (size_t i = 0; i < sizeof(notSimulated) / sizeof(notSimulated[0]); i++) {
    TEST_ASSERT_TRUE_MESSAGE(board.part(notSimulated[i]) >= 0, notSimulated[i]);
    TEST_ASSERT_FALSE_MESSAGE(board.partDef(board.part(notSimulated[i])).simulated,
                              notSimulated[i]);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_board_powers_up_and_comes_to_rest);
  RUN_TEST(test_the_expansion_connector_carries_the_documented_lines);
  RUN_TEST(test_the_shared_lines_have_their_pull_ups);
  RUN_TEST(test_which_parts_are_simulated);
  return UNITY_END();
}
