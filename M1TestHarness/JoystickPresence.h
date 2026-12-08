#ifndef JOYSTICK_PRESENCE_H
#define JOYSTICK_PRESENCE_H

// Whether the shield's joystick is fitted, from one reading of its two axes
// taken with the pins' pull-ups on (findJoystick(), Buttons.h). The harness
// asks once, at power-on, and switches the joystick on only where one is.
//
// The joystick is an optional module. Its axes are potentiometers between
// ground and 5 V, their wipers wired straight to A12 and A13 (the shield's
// J6, without a resistor or a capacitor). Without the module nothing drives
// the two pins, and read as they are they float. With the Mega's pull-up on
// (20 to 50 kOhm):
// - no module: the pin is pulled to the supply and reads full scale, 255 of
//   255 - the input's leakage costs a count at most;
// - a module at rest: the wiper of a 10 kOhm pot holds the pin near the
//   middle, about 136 with the pull-up pulling it a little up; held to one
//   side, 0 or 255 on that axis.
// So either axis below FOUND_BELOW is a stick. One held at power-on to the
// corner where both axes read high - down and to the right - is not found:
// the harness starts without it, and finds it at the next power-on with the
// stick at rest. Not yet tried on a shield.
//
// No Arduino dependency: the host tests check the rule.

#include <stdint.h>

namespace JoystickPresence {

// Well below full scale, and well above where a stick at rest reads.
const uint8_t FOUND_BELOW = 224;

inline bool found(uint8_t x, uint8_t y) {
  return x < FOUND_BELOW || y < FOUND_BELOW;
}

}  // namespace JoystickPresence

#endif  // JOYSTICK_PRESENCE_H
