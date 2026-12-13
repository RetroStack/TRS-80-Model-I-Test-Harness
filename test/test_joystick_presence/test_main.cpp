// JoystickPresence::found() (M1TestHarness/JoystickPresence.h): whether the
// shield's joystick is fitted, from its two axes read at power-on with the
// pins' pull-ups on.
//
// The readings are worked out from the circuit: a potentiometer between
// ground and 5 V whose wiper is wired straight to the pin, against the Mega's
// pull-up of 20 to 50 kOhm; or nothing on the pin at all. The rule has to
// tell the two apart for every pull-up and every pot a module has, with the
// stick at rest or held to one side.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "JoystickPresence.h"

void setUp() {}
void tearDown() {}

namespace {

const double PULL_UPS[] = {20e3, 35e3, 50e3};  // the ATmega2560's range
const double POTS[] = {5e3, 10e3, 100e3};      // 10 k is the usual module

// What the library reads (analogRead() >> 2) with the wiper at `fraction` of
// the way from ground to 5 V, the pull-up pulling the pin up as well.
uint8_t reading(double pot, double fraction, double pullUp) {
  const double source = 5.0 * fraction;                       // the wiper, unloaded
  const double resistance = pot * fraction * (1 - fraction);  // seen from the pin
  const double volts = (source * pullUp + 5.0 * resistance) / (pullUp + resistance);
  int adc = (int)(volts / 5.0 * 1023.0);
  if (adc > 1023) {
    adc = 1023;
  }
  return (uint8_t)(adc >> 2);
}

}  // namespace

void test_no_joystick_reads_full_scale_and_is_not_found() {
  TEST_ASSERT_FALSE(JoystickPresence::found(255, 255));
  // The input's leakage pulls a count or two off.
  TEST_ASSERT_FALSE(JoystickPresence::found(253, 254));
}

void test_a_stick_at_rest_is_found_with_every_pull_up_and_pot() {
  for (double pullUp : PULL_UPS) {
    for (double pot : POTS) {
      const uint8_t centre = reading(pot, 0.5, pullUp);
      char message[48];
      snprintf(message, sizeof(message), "at rest: pull-up %.0f, pot %.0f", pullUp, pot);
      TEST_ASSERT_TRUE_MESSAGE(JoystickPresence::found(centre, centre), message);
    }
  }
}

void test_a_stick_held_to_one_side_is_found_by_the_other_axis() {
  for (double pullUp : PULL_UPS) {
    const uint8_t rest = reading(10e3, 0.5, pullUp);
    const uint8_t high = reading(10e3, 1.0, pullUp);  // right, or down
    const uint8_t low = reading(10e3, 0.0, pullUp);   // left, or up
    TEST_ASSERT_TRUE(JoystickPresence::found(high, rest));
    TEST_ASSERT_TRUE(JoystickPresence::found(rest, high));
    TEST_ASSERT_TRUE(JoystickPresence::found(low, rest));
    TEST_ASSERT_TRUE(JoystickPresence::found(low, low));   // up and to the left
    TEST_ASSERT_TRUE(JoystickPresence::found(high, low));  // up and to the right
  }
}

void test_a_stick_held_down_and_right_reads_as_no_stick() {
  // Both axes at the supply: what an empty pin reads too. The known limit;
  // the next power-on with the stick at rest finds it.
  const uint8_t high = reading(10e3, 1.0, 35e3);
  TEST_ASSERT_EQUAL_UINT8(255, high);
  TEST_ASSERT_FALSE(JoystickPresence::found(high, high));
}

void test_the_line_lies_between_a_stick_and_an_empty_pin() {
  TEST_ASSERT_TRUE(JoystickPresence::found(JoystickPresence::FOUND_BELOW - 1, 255));
  TEST_ASSERT_TRUE(JoystickPresence::found(255, JoystickPresence::FOUND_BELOW - 1));
  TEST_ASSERT_FALSE(
      JoystickPresence::found(JoystickPresence::FOUND_BELOW, JoystickPresence::FOUND_BELOW));
  // The highest a stick at rest reads - the strongest pull-up, 20 kOhm, on
  // the largest pot - stays well below it.
  TEST_ASSERT_LESS_THAN_UINT8(JoystickPresence::FOUND_BELOW - 16, reading(100e3, 0.5, 20e3));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_no_joystick_reads_full_scale_and_is_not_found);
  RUN_TEST(test_a_stick_at_rest_is_found_with_every_pull_up_and_pot);
  RUN_TEST(test_a_stick_held_to_one_side_is_found_by_the_other_axis);
  RUN_TEST(test_a_stick_held_down_and_right_reads_as_no_stick);
  RUN_TEST(test_the_line_lies_between_a_stick_and_an_empty_pin);
  return UNITY_END();
}
