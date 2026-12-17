// The RS-232 card's reads (Rs232Check.h) on a fake card: what each port
// answers, and when that is a card, no card, or something that answers
// oddly. The io has no write at all: the check cannot make one.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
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

// The bits of E8 and EA as the emulator has them (TRS80_M1_Emulator,
// crates/trs80-core/src/serial.rs: modem::CTS 0x80 ... RXD 0x01, UNDRIVEN
// 0x0E; status::DATA_RECEIVED 0x80, TX_BUFFER_EMPTY 0x40, OVERRUN 0x20,
// FRAMING_ERROR 0x10, PARITY_ERROR 0x08, UNDRIVEN 0x07) - EA's by the
// published programming model, not the drawing.
void test_the_bits_are_the_emulators() {
  TEST_ASSERT_EQUAL_HEX8(0x80, Rs232Check::CTS);
  TEST_ASSERT_EQUAL_HEX8(0x40, Rs232Check::DSR);
  TEST_ASSERT_EQUAL_HEX8(0x20, Rs232Check::CD);
  TEST_ASSERT_EQUAL_HEX8(0x10, Rs232Check::RI);
  TEST_ASSERT_EQUAL_HEX8(0x01, Rs232Check::RXD);
  TEST_ASSERT_EQUAL_HEX8(Rs232Check::MODEM_LINES, Rs232Check::CTS | Rs232Check::DSR |
                                                      Rs232Check::CD | Rs232Check::RI |
                                                      Rs232Check::RXD);
  TEST_ASSERT_EQUAL_HEX8(0x80, Rs232Check::DATA_RECEIVED);
  TEST_ASSERT_EQUAL_HEX8(0x40, Rs232Check::TX_EMPTY);
  TEST_ASSERT_EQUAL_HEX8(0x20, Rs232Check::OVERRUN);
  TEST_ASSERT_EQUAL_HEX8(0x10, Rs232Check::FRAMING_ERROR);
  TEST_ASSERT_EQUAL_HEX8(0x08, Rs232Check::PARITY_ERROR);
}

// What E8 and EA say, read through a card as the emulator's answers: its
// idle E8 (modem_in | UNDRIVEN) and EA (TX_BUFFER_EMPTY | UNDRIVEN), then
// each bit alone - every name on its own line of the bus.
void test_the_decode_names_each_bit_of_e8_and_ea() {
  FakeCard card;
  card.driven[0] = Rs232Check::MODEM_LINES;
  card.driven[2] = 0xF8;
  card.driven[3] = 0xFF;
  card.value[0] = Rs232Check::CTS | Rs232Check::RXD;
  card.value[2] = Rs232Check::TX_EMPTY;
  Rs232Check::Result result;
  Rs232Check::read(card, result);
  TEST_ASSERT_EQUAL_HEX8(0x8F, result.ports[0].value);  // D3-D1 read 1, as the emulator's
  TEST_ASSERT_EQUAL_HEX8(0x47, result.ports[2].value);
  char text[Rs232Check::DECODE_SIZE];
  Rs232Check::decode(result, text);
  TEST_ASSERT_EQUAL_STRING("E8 CTS=1 DSR=0 CD=0 RI=0 RXD=1, EA DR=0 TBE=1 OE=0 FE=0 PE=0", text);
  TEST_ASSERT_EQUAL_UINT(Rs232Check::DECODE_SIZE - 1, strlen(text));

  const uint8_t modem[5] = {Rs232Check::CTS, Rs232Check::DSR, Rs232Check::CD, Rs232Check::RI,
                            Rs232Check::RXD};
  const uint8_t status[5] = {Rs232Check::DATA_RECEIVED, Rs232Check::TX_EMPTY, Rs232Check::OVERRUN,
                             Rs232Check::FRAMING_ERROR, Rs232Check::PARITY_ERROR};
  const char* const names[10] = {"CTS", "DSR", "CD", "RI", "RXD", "DR", "TBE", "OE", "FE", "PE"};
  for (uint8_t bit = 0; bit < 10; bit++) {
    card.value[0] = bit < 5 ? modem[bit] : 0;
    card.value[2] = bit < 5 ? 0 : status[bit - 5];
    Rs232Check::read(card, result);
    Rs232Check::decode(result, text);
    // The one bit set reads 1, every other 0.
    for (uint8_t other = 0; other < 10; other++) {
      char named[8];
      snprintf(named, sizeof(named), " %s=%c", names[other], other == bit ? '1' : '0');
      TEST_ASSERT_NOT_NULL_MESSAGE(strstr(text, named), named);
    }
  }
  // The log's line with the decode, at its longest, within 100 characters.
  char line[200];
  TEST_ASSERT_LESS_OR_EQUAL_INT(
      100, snprintf(line, sizeof(line), "EI: RS-232 %s (programming model)", text));
}

// A fake bus for the scan: every port reads what the last pull left, but
// those `drives` lists, which drive their lines.
struct FakePorts {
  uint8_t driven[256];
  uint8_t value[256];
  uint8_t pulled;
  uint16_t reads;

  FakePorts() : pulled(0), reads(0) {
    memset(driven, 0, sizeof(driven));
    memset(value, 0, sizeof(value));
  }
  void pull(uint8_t v) {
    pulled = v;
  }
  uint8_t in(uint8_t port) {
    reads++;
    return (uint8_t)((value[port] & driven[port]) | (pulled & ~driven[port]));
  }
};

// Every port read, twice, and only the driven ones kept, in their order, each
// with what readPort() says of it: a Model I's FF (D7 and D6), a card's E8,
// EA and EB.
void test_the_scan_keeps_the_driven_ports_in_order() {
  FakePorts ports;
  ports.driven[0xFF] = 0xC0;
  ports.value[0xFF] = 0x40;
  ports.driven[0xE8] = 0xF1;
  ports.value[0xE8] = 0xA1;
  ports.driven[0xEA] = 0xF8;
  ports.value[0xEA] = 0x40;
  ports.driven[0xEB] = 0xFF;
  ports.value[0xEB] = 0x55;
  Rs232Check::Scan scan;
  Rs232Check::scan(ports, scan);
  TEST_ASSERT_EQUAL_UINT16(512, ports.reads);
  TEST_ASSERT_EQUAL_UINT16(4, scan.driven);
  char text[Rs232Check::SCAN_TEXT_SIZE];
  TEST_ASSERT_EQUAL_UINT8(1, Rs232Check::scanLines(scan));
  Rs232Check::formatScan(scan, 0, text);
  TEST_ASSERT_EQUAL_STRING("E8=AF/F1 EA=47/F8 EB=55/FF FF=7F/C0", text);
}

void test_a_scan_with_nothing_driven_says_none() {
  FakePorts ports;
  Rs232Check::Scan scan;
  Rs232Check::scan(ports, scan);
  TEST_ASSERT_EQUAL_UINT16(0, scan.driven);
  char text[Rs232Check::SCAN_TEXT_SIZE];
  TEST_ASSERT_EQUAL_UINT8(1, Rs232Check::scanLines(scan));
  Rs232Check::formatScan(scan, 0, text);
  TEST_ASSERT_EQUAL_STRING("none", text);
}

// A data line held drives it at every port: all 256 are counted, the first
// fourteen named over two lines - the count stands beside them in the log
// and on the screen - and every line of the log within 100 characters,
// whatever the number. Eight to fourteen driven ports take two lines.
void test_many_driven_ports_take_two_lines() {
  char text[Rs232Check::SCAN_TEXT_SIZE];
  char line[200];
  for (uint16_t driven = 1; driven <= 256; driven++) {
    FakePorts ports;
    for (uint16_t port = 0; port < driven; port++) {
      ports.driven[port] = 0x08;
    }
    Rs232Check::Scan scan;
    Rs232Check::scan(ports, scan);
    TEST_ASSERT_EQUAL_UINT16(driven, scan.driven);
    TEST_ASSERT_EQUAL_UINT8(driven > 7 ? 2 : 1, Rs232Check::scanLines(scan));
    uint16_t named = 0;
    for (uint8_t n = 0; n < Rs232Check::scanLines(scan); n++) {
      Rs232Check::formatScan(scan, n, text);
      TEST_ASSERT_LESS_OR_EQUAL_UINT(sizeof(text), strlen(text) + 1);
      TEST_ASSERT_LESS_OR_EQUAL_INT(100, snprintf(line, sizeof(line), "EI: port scan driven=%u: %s",
                                                  (unsigned)scan.driven, text));
      for (const char* c = text; *c != '\0'; c++) {
        named = (uint16_t)(named + (*c == '=' ? 1 : 0));
      }
    }
    TEST_ASSERT_EQUAL_UINT16(driven < Rs232Check::SCAN_KEPT ? driven : Rs232Check::SCAN_KEPT,
                             named);
  }
  FakePorts ports;
  for (uint16_t port = 0; port < 256; port++) {
    ports.driven[port] = 0x08;
  }
  Rs232Check::Scan scan;
  Rs232Check::scan(ports, scan);
  Rs232Check::formatScan(scan, 0, text);
  TEST_ASSERT_EQUAL_STRING("00=F7/08 01=F7/08 02=F7/08 03=F7/08 04=F7/08 05=F7/08 06=F7/08", text);
  Rs232Check::formatScan(scan, 1, text);
  TEST_ASSERT_EQUAL_STRING("07=F7/08 08=F7/08 09=F7/08 0A=F7/08 0B=F7/08 0C=F7/08 0D=F7/08", text);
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
  RUN_TEST(test_the_bits_are_the_emulators);
  RUN_TEST(test_the_decode_names_each_bit_of_e8_and_ea);
  RUN_TEST(test_the_scan_keeps_the_driven_ports_in_order);
  RUN_TEST(test_a_scan_with_nothing_driven_says_none);
  RUN_TEST(test_many_driven_ports_take_two_lines);
  return UNITY_END();
}
