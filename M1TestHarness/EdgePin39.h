#ifndef EDGE_PIN_39_H
#define EDGE_PIN_39_H

// Pin 39 of the expansion edge connector, which the shield wires to the
// Mega's pin 17 with nothing in between.
//
// It is +5 V on a Rev A, D and E main board and ground on a Rev G and on
// the Japanese boards (docs/constraints.md, section 21). The Mega's pin on
// it must never be an output: driven low it shorts the +5 V rail of an older
// board, driven high the ground of a newer one. It is read here, with its
// pull-up on, and this is the only place that names it - scripts/check.sh
// holds the firmware to that.

#include <Arduino.h>

const uint8_t EDGE_PIN_39 = 17;

// Whether pin 39 is at ground: a main board is on the cable - a Rev G or a
// Japanese one, powered or not, or an older one that is switched off.
// False says nothing by itself: a powered older board, an Expansion
// Interface alone and the bare cable all read high.
inline bool edgePin39IsLow() {
  pinMode(EDGE_PIN_39, INPUT_PULLUP);
  delay(1);  // the pull-up against the capacitance of the cable
  return digitalRead(EDGE_PIN_39) == LOW;
}

#endif  // EDGE_PIN_39_H
