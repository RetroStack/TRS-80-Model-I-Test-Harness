// The RS-232 card's reads (Rs232Check.h) on a fake card: what each port
// answers, and when that is a card, no card, or something that answers
// oddly. The io has no write at all: the check cannot make one.
#include <stdint.h>
#include <unity.h>

#include "Rs232Check.h"

using Rs232Check::Verdict;

void setUp() {}
void tearDown() {}

namespace {

// E8-EF: the lines each port drives and what it drives on them. A line
// nobody drives reads what the last pull left on it.
struct FakeCard {
  uint8_t driven[Rs232Check::PORTS];
  uint8_t value[Rs232Check::PORTS];
  uint8_t pulled;
  uint16_t reads;

  FakeCard() : pulled(0), reads(0) {
    for (uint8_t i = 0; i < Rs232Check::PORTS; i++) {
      driven[i] = 0;
      value[i] = 0;
    }
  }

  // The modern rebuild, idle: modem lines and RXD at E8, nothing at E9,
  // the UART's six status lines at EA with the transmitter empty, the
  // received byte at EB, nothing above.
  void rebuild() {
    driven[0] = 0xF1;
    value[0] = 0x31;
    driven[2] = 0xFC;
    value[2] = 0xC0;
    driven[3] = 0xFF;
    value[3] = 0x00;
  }

  void pull(uint8_t v) {
    pulled = v;
  }
  uint8_t in(uint8_t port) {
    reads++;
    const uint8_t i = (uint8_t)(port - Rs232Check::FIRST_PORT);
    if (i >= Rs232Check::PORTS) {
      return pulled;
    }
    return (uint8_t)((value[i] & driven[i]) | (pulled & ~driven[i]));
  }
};

Verdict verdictOf(FakeCard& card) {
  Rs232Check::Result result;
  Rs232Check::read(card, result);
  return Rs232Check::verdictOf(result);
}

}  // namespace

void test_a_port_reads_its_driven_lines_and_its_value_with_the_pull_ups_on() {
  FakeCard card;
  card.driven[0] = 0xF1;
  card.value[0] = 0x10;
  const Rs232Check::Port port = Rs232Check::readPort(card, 0xE8);
  TEST_ASSERT_EQUAL_HEX8(0xF1, port.driven);
  TEST_ASSERT_EQUAL_HEX8(0x1E, port.value);  // D3-D1 undriven: 1
  TEST_ASSERT_EQUAL_UINT16(2, card.reads);
}

void test_nothing_driven_anywhere_is_no_card() {
  FakeCard card;
  Rs232Check::Result result;
  Rs232Check::read(card, result);
  TEST_ASSERT_EQUAL((int)Verdict::NO_CARD, (int)Rs232Check::verdictOf(result));
  for (uint8_t i = 0; i < Rs232Check::PORTS; i++) {
    TEST_ASSERT_EQUAL_HEX8(0xFF, result.ports[i].value);
  }
  // Every port of the window was read, each twice, and nothing else.
  TEST_ASSERT_EQUAL_UINT16(2 * Rs232Check::PORTS, card.reads);
}

void test_the_rebuilt_card_idle_answers_as_a_card() {
  FakeCard card;
  card.rebuild();
  TEST_ASSERT_EQUAL((int)Verdict::ANSWERS, (int)verdictOf(card));
}

// The original card is said to read sense switches at E9: that is not held
// against it.
void test_switches_at_e9_are_not_held_against_a_card() {
  FakeCard card;
  card.rebuild();
  card.driven[1] = 0xFF;
  card.value[1] = 0x65;
  TEST_ASSERT_EQUAL((int)Verdict::ANSWERS, (int)verdictOf(card));
}

// An idle UART says its transmitter is empty: a status of nothing but zeros
// is no UART at rest.
void test_a_status_of_zero_is_odd() {
  FakeCard card;
  card.rebuild();
  card.value[2] = 0x00;
  TEST_ASSERT_EQUAL((int)Verdict::ODDLY, (int)verdictOf(card));
}

// A card that answers where A2 is high as well does not decode it.
void test_an_answer_above_eb_is_odd() {
  FakeCard card;
  card.rebuild();
  card.driven[6] = card.driven[2];  // EE: the status again, A2 ignored
  card.value[6] = card.value[2];
  TEST_ASSERT_EQUAL((int)Verdict::ODDLY, (int)verdictOf(card));
}

void test_modem_status_on_other_lines_or_data_half_driven_is_odd() {
  FakeCard card;
  card.rebuild();
  card.driven[0] = 0xF3;  // D1 driven as well
  TEST_ASSERT_EQUAL((int)Verdict::ODDLY, (int)verdictOf(card));
  card.rebuild();
  card.driven[3] = 0x0F;  // the received byte on four lines
  TEST_ASSERT_EQUAL((int)Verdict::ODDLY, (int)verdictOf(card));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_port_reads_its_driven_lines_and_its_value_with_the_pull_ups_on);
  RUN_TEST(test_nothing_driven_anywhere_is_no_card);
  RUN_TEST(test_the_rebuilt_card_idle_answers_as_a_card);
  RUN_TEST(test_switches_at_e9_are_not_held_against_a_card);
  RUN_TEST(test_a_status_of_zero_is_odd);
  RUN_TEST(test_an_answer_above_eb_is_odd);
  RUN_TEST(test_modem_status_on_other_lines_or_data_half_driven_is_odd);
  return UNITY_END();
}
