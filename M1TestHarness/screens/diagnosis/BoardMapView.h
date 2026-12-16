#ifndef BOARD_MAP_VIEW_H
#define BOARD_MAP_VIEW_H

#include <stdint.h>

#include "../../config.h"

#if HARNESS_BOARD_MAP

// The board map and its link, drawn over the whole panel: Diagnosis's MAP
// and LINK modes (DiagnosisConsole). Free functions, no class: a class with
// virtual functions would take static RAM.
namespace BoardMapView {

// The boards the table in use has, in the order the map shows them - main
// board, keyboard, interface: how many (0 without a table), and the n-th as
// a FaultDictionary::Board.
uint8_t boardCount();
uint8_t boardAt(uint8_t n);

// The n-th board: its name and the buttons on top, the board below with
// each part of the ledger in the look of its state (BoardMap.h) and the
// first nine suspects numbered, a legend and the suspects at the bottom. "Reading the ledger..."
// first: judging takes about a second.
void drawMap(uint8_t n);

// The n-th board's link to the site's map as a QR code, as large as the
// panel allows, with the board's name and the short link where there is
// room. The link is made, and the ledger let go, before the code is: the
// two are not on the stack together. False when there is no link.
bool drawLink(uint8_t n);

}  // namespace BoardMapView

#endif  // HARNESS_BOARD_MAP

#endif  // BOARD_MAP_VIEW_H
