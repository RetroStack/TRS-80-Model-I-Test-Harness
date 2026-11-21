/*
 * M1Terminal.cpp - a mirror of the TRS-80 Model I's screen
 * Authors: Marcel Erz (RetroStack)
 * Released under the MIT License.
 */

#include "./M1Terminal.h"

#include <M1Shield.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../CountOf.h"
#include "../../MirrorView.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../Timing.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./VideoMenu.h"

// ============================================================================
// Colors
// ============================================================================

constexpr uint16_t NO_DATA_COLOR_BG = 0x001F;
constexpr uint16_t NO_DATA_COLOR_FG = 0xFFE0;
constexpr uint16_t TERMINAL_COLOR_BG = 0x0000;
constexpr uint16_t TERMINAL_COLOR_FG = 0xFFFF;

constexpr uint16_t TERMINAL_PADDING = 3;

// The track of the bars that show where the view is; the bar itself has the
// colour of the characters. Dark gray: on a monochrome panel only the bar
// shows.
constexpr uint16_t MIRROR_BAR_TRACK = 0x4208;

// ============================================================================
// Character Display Constants
// ============================================================================

constexpr uint8_t TERM_CHAR_FULL_HEIGHT = MirrorView::CELL_HEIGHT_PX;  // a cell, with spacing
constexpr uint8_t TERM_CHAR_HEIGHT = 8;                                // the shape in it (px)
constexpr uint8_t TERM_CHAR_WIDTH = MirrorView::CELL_WIDTH_PX;
constexpr uint8_t TERM_CHAR_START_BIT = 2;  // bit shift applied when rendering character pixels
constexpr uint8_t TERM_CHAR_COUNT = 128;    // characters in each font set
constexpr uint8_t TERM_CHAR_FONTS = 2;      // font sets

// ============================================================================
// TRS-80 Character Font Data
// ============================================================================

// The character shapes: two fonts of 128 characters. A character is eight
// rows of five pixels, one byte per row from the top, with the leftmost pixel
// in bit 4. In its 6 x 12 pixel cell the shape has one empty column to its
// left and four empty rows below it.
//
// Codes 128-255 are not in this table. They are the block graphics below, the
// same in both fonts.
//
// Which character generator ROM each font was taken from is not recorded.
static const unsigned char PROGMEM
    TERM_CHARACTERS[TERM_CHAR_FONTS][TERM_CHAR_COUNT][TERM_CHAR_HEIGHT] = {
        {{14, 17, 1, 13, 21, 21, 14, 0},  {4, 10, 17, 17, 31, 17, 17, 0},
         {30, 9, 9, 14, 9, 9, 30, 0},     {14, 17, 16, 16, 16, 17, 14, 0},
         {30, 9, 9, 9, 9, 9, 30, 0},      {31, 16, 16, 28, 16, 16, 31, 0},
         {31, 16, 16, 28, 16, 16, 16, 0}, {15, 16, 16, 19, 17, 17, 15, 0},
         {17, 17, 17, 31, 17, 17, 17, 0}, {14, 4, 4, 4, 4, 4, 14, 0},
         {1, 1, 1, 1, 1, 17, 14, 0},      {17, 18, 20, 24, 20, 18, 17, 0},
         {16, 16, 16, 16, 16, 16, 31, 0}, {17, 27, 21, 21, 17, 17, 17, 0},
         {17, 25, 21, 19, 17, 17, 17, 0}, {14, 17, 17, 17, 17, 17, 14, 0},
         {30, 17, 17, 30, 16, 16, 16, 0}, {14, 17, 17, 17, 21, 18, 13, 0},
         {30, 17, 17, 30, 20, 18, 17, 0}, {14, 17, 16, 14, 1, 17, 14, 0},
         {31, 4, 4, 4, 4, 4, 4, 0},       {17, 17, 17, 17, 17, 17, 14, 0},
         {17, 17, 17, 10, 10, 4, 4, 0},   {17, 17, 17, 17, 21, 27, 17, 0},
         {17, 17, 10, 4, 10, 17, 17, 0},  {17, 17, 10, 4, 4, 4, 4, 0},
         {31, 1, 2, 4, 8, 16, 31, 0},     {4, 14, 21, 4, 4, 4, 4, 0},
         {4, 4, 4, 4, 21, 14, 4, 0},      {0, 4, 8, 31, 8, 4, 0, 0},
         {0, 4, 2, 31, 2, 4, 0, 0},       {0, 0, 0, 0, 0, 0, 0, 31},
         {0, 0, 0, 0, 0, 0, 0, 0},        {4, 4, 4, 4, 4, 0, 4, 0},
         {10, 10, 10, 0, 0, 0, 0, 0},     {10, 10, 31, 10, 31, 10, 10, 0},
         {4, 15, 20, 14, 5, 30, 4, 0},    {24, 25, 2, 4, 8, 19, 3, 0},
         {8, 20, 20, 8, 21, 18, 13, 0},   {12, 12, 8, 16, 0, 0, 0, 0},
         {2, 4, 8, 8, 8, 4, 2, 0},        {8, 4, 2, 2, 2, 4, 8, 0},
         {4, 21, 14, 31, 14, 21, 4, 0},   {0, 4, 4, 31, 4, 4, 0, 0},
         {0, 0, 0, 0, 12, 12, 8, 16},     {0, 0, 0, 31, 0, 0, 0, 0},
         {0, 0, 0, 0, 0, 12, 12, 0},      {0, 1, 2, 4, 8, 16, 0, 0},
         {14, 17, 19, 21, 25, 17, 14, 0}, {4, 12, 4, 4, 4, 4, 14, 0},
         {14, 17, 1, 14, 16, 16, 31, 0},  {14, 17, 1, 6, 1, 17, 14, 0},
         {2, 6, 10, 18, 31, 2, 2, 0},     {31, 16, 30, 1, 1, 17, 14, 0},
         {6, 8, 16, 30, 17, 17, 14, 0},   {31, 1, 2, 4, 8, 8, 8, 0},
         {14, 17, 17, 14, 17, 17, 14, 0}, {14, 17, 17, 15, 1, 2, 12, 0},
         {0, 12, 12, 0, 12, 12, 0, 0},    {0, 12, 12, 0, 12, 12, 8, 16},
         {2, 4, 8, 16, 8, 4, 2, 0},       {0, 0, 31, 0, 31, 0, 0, 0},
         {8, 4, 2, 1, 2, 4, 8, 0},        {14, 17, 1, 2, 4, 0, 4, 0},
         {14, 17, 1, 13, 21, 21, 14, 0},  {4, 10, 17, 17, 31, 17, 17, 0},
         {30, 9, 9, 14, 9, 9, 30, 0},     {14, 17, 16, 16, 16, 17, 14, 0},
         {30, 9, 9, 9, 9, 9, 30, 0},      {31, 16, 16, 28, 16, 16, 31, 0},
         {31, 16, 16, 28, 16, 16, 16, 0}, {15, 16, 16, 19, 17, 17, 15, 0},
         {17, 17, 17, 31, 17, 17, 17, 0}, {14, 4, 4, 4, 4, 4, 14, 0},
         {1, 1, 1, 1, 1, 17, 14, 0},      {17, 18, 20, 24, 20, 18, 17, 0},
         {16, 16, 16, 16, 16, 16, 31, 0}, {17, 27, 21, 21, 17, 17, 17, 0},
         {17, 25, 21, 19, 17, 17, 17, 0}, {14, 17, 17, 17, 17, 17, 14, 0},
         {30, 17, 17, 30, 16, 16, 16, 0}, {14, 17, 17, 17, 21, 18, 13, 0},
         {30, 17, 17, 30, 20, 18, 17, 0}, {14, 17, 16, 14, 1, 17, 14, 0},
         {31, 4, 4, 4, 4, 4, 4, 0},       {17, 17, 17, 17, 17, 17, 14, 0},
         {17, 17, 17, 10, 10, 4, 4, 0},   {17, 17, 17, 17, 21, 27, 17, 0},
         {17, 17, 10, 4, 10, 17, 17, 0},  {17, 17, 10, 4, 4, 4, 4, 0},
         {31, 1, 2, 4, 8, 16, 31, 0},     {4, 14, 21, 4, 4, 4, 4, 0},
         {4, 4, 4, 4, 21, 14, 4, 0},      {0, 4, 8, 31, 8, 4, 0, 0},
         {0, 4, 2, 31, 2, 4, 0, 0},       {0, 0, 0, 0, 0, 0, 0, 31},
         {4, 10, 8, 28, 8, 9, 30, 0},     {0, 0, 14, 1, 15, 17, 15, 0},
         {16, 16, 22, 25, 17, 25, 22, 0}, {0, 0, 14, 17, 16, 17, 14, 0},
         {1, 1, 13, 19, 17, 19, 13, 0},   {0, 0, 14, 17, 31, 16, 14, 0},
         {2, 5, 4, 14, 4, 4, 4, 0},       {0, 0, 14, 17, 17, 15, 1, 14},
         {16, 16, 22, 25, 17, 17, 17, 0}, {4, 0, 12, 4, 4, 4, 14, 0},
         {1, 0, 3, 1, 1, 1, 9, 6},        {8, 8, 9, 10, 12, 10, 9, 0},
         {12, 4, 4, 4, 4, 4, 14, 0},      {0, 0, 26, 21, 21, 21, 21, 0},
         {0, 0, 22, 25, 17, 17, 17, 0},   {0, 0, 14, 17, 17, 17, 14, 0},
         {0, 0, 22, 25, 25, 22, 16, 16},  {0, 0, 13, 19, 19, 13, 1, 1},
         {0, 0, 22, 25, 16, 16, 16, 0},   {0, 0, 15, 16, 14, 1, 30, 0},
         {4, 4, 14, 4, 4, 5, 2, 0},       {0, 0, 17, 17, 17, 19, 13, 0},
         {0, 0, 17, 17, 17, 10, 4, 0},    {0, 0, 17, 17, 21, 21, 10, 0},
         {0, 0, 17, 10, 4, 10, 17, 0},    {0, 0, 17, 17, 17, 15, 1, 14},
         {0, 0, 31, 2, 4, 8, 31, 0},      {2, 4, 4, 8, 4, 4, 2, 0},
         {4, 4, 4, 0, 4, 4, 4, 0},        {8, 4, 4, 2, 4, 4, 8, 0},
         {17, 10, 4, 31, 4, 31, 4, 0},    {21, 10, 21, 10, 21, 10, 21, 10}},
        {{0, 31, 17, 17, 17, 17, 17, 31}, {0, 31, 16, 16, 16, 16, 16, 16},
         {0, 4, 4, 4, 4, 4, 4, 31},       {0, 1, 1, 1, 1, 1, 1, 31},
         {0, 8, 4, 2, 15, 4, 2, 1},       {0, 31, 17, 27, 21, 27, 17, 31},
         {0, 0, 1, 2, 20, 24, 16, 0},     {0, 14, 17, 17, 31, 10, 10, 27},
         {0, 4, 8, 30, 9, 5, 1, 1},                                    // menu
         {0, 0, 4, 2, 31, 2, 4, 0},                                    // right
         {0, 31, 0, 0, 31, 0, 0, 31},     {0, 0, 4, 4, 21, 14, 4, 0},  // down
         {0, 4, 21, 14, 4, 21, 14, 4},    {0, 0, 4, 8, 31, 8, 4, 0},   // left
         {0, 14, 17, 27, 21, 27, 17, 14}, {0, 14, 17, 17, 21, 17, 17, 14},
         {0, 31, 17, 17, 31, 17, 17, 31}, {0, 14, 21, 21, 23, 17, 17, 14},
         {0, 14, 17, 17, 23, 21, 21, 14}, {0, 14, 17, 17, 29, 21, 21, 14},
         {0, 14, 21, 21, 29, 17, 17, 14}, {0, 0, 5, 2, 21, 24, 16, 0},
         {0, 14, 10, 10, 10, 10, 10, 27}, {0, 1, 1, 1, 31, 1, 1, 1},
         {0, 31, 17, 10, 4, 10, 17, 31},  {0, 4, 4, 14, 14, 4, 4, 4},  // up
         {0, 14, 17, 16, 8, 4, 0, 4},     {0, 14, 17, 17, 31, 17, 17, 14},
         {0, 31, 21, 21, 29, 17, 17, 31}, {0, 31, 17, 17, 29, 21, 21, 31},
         {0, 31, 17, 17, 23, 21, 21, 31}, {0, 31, 21, 21, 23, 17, 17, 31},
         {0, 0, 0, 0, 0, 0, 0, 0},        {0, 4, 4, 4, 4, 4, 0, 4},
         {0, 10, 10, 10, 0, 0, 0, 0},     {0, 10, 10, 31, 10, 31, 10, 10},
         {0, 4, 15, 20, 14, 5, 30, 4},    {0, 24, 25, 2, 4, 8, 19, 3},
         {0, 8, 20, 20, 8, 21, 18, 13},   {0, 12, 12, 8, 16, 0, 0, 0},
         {0, 2, 4, 8, 8, 8, 4, 2},        {0, 8, 4, 2, 2, 2, 4, 8},
         {0, 4, 21, 14, 31, 14, 21, 4},   {0, 0, 4, 4, 31, 4, 4, 0},
         {0, 0, 0, 0, 12, 12, 8, 16},     {0, 0, 0, 0, 31, 0, 0, 0},
         {0, 0, 0, 0, 0, 0, 12, 12},      {0, 0, 1, 2, 4, 8, 16, 0},
         {0, 14, 17, 19, 21, 25, 17, 14}, {0, 4, 12, 4, 4, 4, 4, 14},
         {0, 14, 17, 1, 14, 16, 16, 31},  {0, 14, 17, 1, 6, 1, 17, 14},
         {0, 2, 6, 10, 18, 31, 2, 2},     {0, 31, 16, 30, 1, 1, 17, 14},
         {0, 6, 8, 16, 30, 17, 17, 14},   {0, 31, 1, 2, 4, 8, 16, 16},
         {0, 14, 17, 17, 14, 17, 17, 14}, {0, 14, 17, 17, 15, 1, 2, 12},
         {0, 0, 12, 12, 0, 12, 12, 0},    {0, 12, 12, 0, 12, 12, 8, 16},
         {0, 2, 4, 8, 16, 8, 4, 2},       {0, 0, 0, 31, 0, 31, 0, 0},
         {0, 8, 4, 2, 1, 2, 4, 8},        {0, 14, 17, 1, 2, 4, 0, 4},
         {0, 14, 17, 1, 13, 21, 21, 14},  {0, 4, 10, 17, 17, 31, 17, 17},
         {0, 30, 9, 9, 14, 9, 9, 30},     {0, 14, 17, 16, 16, 16, 17, 14},
         {0, 30, 9, 9, 9, 9, 9, 30},      {0, 31, 16, 16, 28, 16, 16, 31},
         {0, 31, 16, 16, 28, 16, 16, 16}, {0, 15, 16, 16, 19, 17, 17, 15},
         {0, 17, 17, 17, 31, 17, 17, 17}, {0, 14, 4, 4, 4, 4, 4, 14},
         {0, 1, 1, 1, 1, 1, 17, 14},      {0, 17, 18, 20, 24, 20, 18, 17},
         {0, 16, 16, 16, 16, 16, 16, 31}, {0, 17, 27, 21, 21, 17, 17, 17},
         {0, 17, 25, 21, 19, 17, 17, 17}, {0, 14, 17, 17, 17, 17, 17, 14},
         {0, 30, 17, 17, 30, 16, 16, 16}, {0, 14, 17, 17, 17, 21, 18, 13},
         {0, 30, 17, 17, 30, 20, 18, 17}, {0, 14, 17, 16, 14, 1, 17, 14},
         {0, 31, 4, 4, 4, 4, 4, 4},       {0, 17, 17, 17, 17, 17, 17, 14},
         {0, 17, 17, 17, 10, 10, 4, 4},   {0, 17, 17, 17, 17, 21, 27, 17},
         {0, 17, 17, 10, 4, 10, 17, 17},  {0, 17, 17, 10, 4, 4, 4, 4},
         {0, 31, 1, 2, 4, 8, 16, 31},     {0, 14, 8, 8, 8, 8, 8, 14},
         {0, 0, 16, 8, 4, 2, 1, 0},       {0, 14, 2, 2, 2, 2, 2, 14},
         {0, 4, 10, 17, 0, 0, 0, 0},      {0, 0, 0, 0, 0, 0, 0, 31},
         {0, 6, 6, 4, 2, 0, 0, 0},        {0, 14, 1, 15, 17, 15, 0, 0},
         {0, 16, 16, 22, 25, 17, 25, 22}, {0, 0, 0, 14, 17, 16, 17, 14},
         {0, 1, 1, 13, 19, 17, 19, 13},   {0, 0, 0, 14, 17, 31, 16, 14},
         {0, 2, 5, 4, 14, 4, 4, 4},       {0, 13, 19, 19, 13, 1, 17, 14},
         {0, 16, 16, 22, 25, 17, 17, 17}, {0, 4, 0, 12, 4, 4, 4, 14},
         {0, 1, 0, 1, 1, 1, 17, 14},      {0, 16, 16, 18, 20, 24, 20, 18},
         {0, 12, 4, 4, 4, 4, 4, 14},      {0, 0, 0, 26, 21, 21, 21, 21},
         {0, 0, 0, 22, 25, 17, 17, 17},   {0, 0, 0, 14, 17, 17, 17, 14},
         {0, 22, 25, 17, 25, 22, 16, 16}, {0, 13, 19, 17, 19, 13, 1, 1},
         {0, 0, 0, 22, 25, 16, 16, 16},   {0, 0, 0, 15, 16, 14, 1, 30},
         {0, 4, 4, 31, 4, 4, 5, 2},       {0, 0, 0, 17, 17, 17, 19, 13},
         {0, 0, 0, 17, 17, 17, 10, 4},    {0, 0, 0, 17, 17, 21, 21, 10},
         {0, 0, 0, 17, 10, 4, 10, 17},    {0, 17, 17, 17, 15, 1, 17, 14},
         {0, 0, 0, 31, 2, 4, 8, 31},      {0, 2, 4, 4, 8, 4, 4, 2},
         {0, 4, 4, 4, 0, 4, 4, 4},        {0, 8, 4, 4, 2, 4, 4, 8},
         {0, 8, 21, 2, 0, 0, 0, 0},       {0, 10, 21, 10, 21, 10, 21, 10}},
};

// ============================================================================
// TRS-80 Graphics Character Constants
// ============================================================================

constexpr uint8_t TERM_GRAPHICS_HEIGHT = 3;         // scanlines in a graphics character pattern
constexpr uint8_t TERM_GRAPHICS_HEIGHT_REPEAT = 4;  // each scanline is repeated to fill the height
constexpr uint8_t TERM_GRAPHICS_START_BIT = 2;      // bit shift applied when rendering graphics
constexpr uint8_t TERM_COLS = MirrorView::COLUMNS;  // the Model I's screen, in characters
constexpr uint8_t TERM_ROWS = MirrorView::ROWS;

// Minimum time between two loads of the Model I's video memory. Each load is
// a bus takeover.
constexpr uint16_t TERM_RELOAD_INTERVAL_MS = 500;

// ============================================================================
// TRS-80 Graphics Character Data
// ============================================================================

// The block graphics: codes 128-191, and 192-255, which show the same 64
// shapes (the code is taken modulo 64). A cell is two blocks wide and three
// high. Bit 0 of the code is the top left block, bit 1 the top right, and so
// on down to bit 5, the bottom right.
//
// One byte per row of blocks: bits 5-3 are the three pixels of the left
// block, bits 2-0 those of the right. Each row is drawn four pixels high.
static const unsigned char PROGMEM TERM_GRAPHICS[][TERM_GRAPHICS_HEIGHT] = {
    {0, 0, 0},   {56, 0, 0},   {7, 0, 0},   {63, 0, 0},

    {0, 56, 0},  {56, 56, 0},  {7, 56, 0},  {63, 56, 0},

    {0, 7, 0},   {56, 7, 0},   {7, 7, 0},   {63, 7, 0},

    {0, 63, 0},  {56, 63, 0},  {7, 63, 0},  {63, 63, 0},

    {0, 0, 56},  {56, 0, 56},  {7, 0, 56},  {63, 0, 56},

    {0, 56, 56}, {56, 56, 56}, {7, 56, 56}, {63, 56, 56},

    {0, 7, 56},  {56, 7, 56},  {7, 7, 56},  {63, 7, 56},

    {0, 63, 56}, {56, 63, 56}, {7, 63, 56}, {63, 63, 56},

    {0, 0, 7},   {56, 0, 7},   {7, 0, 7},   {63, 0, 7},

    {0, 56, 7},  {56, 56, 7},  {7, 56, 7},  {63, 56, 7},

    {0, 7, 7},   {56, 7, 7},   {7, 7, 7},   {63, 7, 7},

    {0, 63, 7},  {56, 63, 7},  {7, 63, 7},  {63, 63, 7},

    {0, 0, 63},  {56, 0, 63},  {7, 0, 63},  {63, 0, 63},

    {0, 56, 63}, {56, 56, 63}, {7, 56, 63}, {63, 56, 63},

    {0, 7, 63},  {56, 7, 63},  {7, 7, 63},  {63, 7, 63},

    {0, 63, 63}, {56, 63, 63}, {7, 63, 63}, {63, 63, 63},
};

// ============================================================================
// M1TerminalScreen Implementation
// ============================================================================

M1Terminal::M1Terminal() : ContentScreen() {
  // Initialize rendering state
  _currentUpdateIndex = 0;      // Start at first character position
  _xCoordinate = 0;             // Cursor at column 0
  _yCoordinate = 0;             // Cursor at row 0
  _fontIndex = 0;               // Use default font
  _horizontalScrollOffset = 0;  // Start with no horizontal scroll
  _verticalScrollOffset = 0;    // Start with no vertical scroll

  // Both 1KB buffers were left uninitialised, so the first render diffed
  // against whatever the heap happened to contain.
  memset(_bufferedVidMem, 0, sizeof(_bufferedVidMem));
  memset(_writtenVidMem, 0, sizeof(_writtenVidMem));

  // Initialize display state
  _model1Loaded = false;  // Model1 content not yet loaded
  _busRefused = false;
  // One interval in the past, so that the first load is not delayed.
  _model1VideoLoadTime = millis() - TERM_RELOAD_INTERVAL_MS;
  _redrawIndex = NO_REDRAW;
  _unflushed = false;

  // Set initial content area (uninitialized)
  _contentLeft = 0;
  _contentTop = 0;
  _contentWidth = 0;
  _contentHeight = 0;

  // Configure ContentScreen interface
  setTitleF(F("Screen Mirror"));

  _held = false;
  _wide = false;
  _lastReadWide = false;
  _titleStale = false;
  _loadCount = 0;
  _setFooter();
}

bool M1Terminal::_showsAll() const {
  return MirrorView::showsAll((uint16_t)(_getContentWidth() - 2 * TERMINAL_PADDING),
                              (uint16_t)(_getContentHeight() - 2 * TERMINAL_PADDING));
}

// The footer says what the buttons do in this layout, at this place.
//
// Where the display shows all of the Model I's screen there is nothing to
// move, and LEFT and UP switch the font. Where it shows a part, the four
// direction buttons - "DIR" - move the view. LEFT at the left edge and UP at
// the top edge have nowhere to go there and switch the font instead: the
// hint names the one that does so now, and goes when neither does.
//
// SELECT holds the picture, or follows the Model I again.
void M1Terminal::_setFooter() {
  const __FlashStringHelper* hints[4];
  uint8_t count = 0;
  hints[count++] = Hint::back();
  if (_showsAll()) {
    hints[count++] = F("LT/UP:Font");
  } else {
    hints[count++] = F("DIR:Move");
    if (_horizontalScrollOffset == 0) {
      hints[count++] = F("LT:Font");
    } else if (_verticalScrollOffset == 0) {
      hints[count++] = F("UP:Font");
    }
  }
  hints[count++] = _held ? F("SEL:Live") : F("SEL:Hold");
  setButtonItemsF(hints, count);
  _shownFooter = _footerNow();
}

uint8_t M1Terminal::_footerNow() const {
  return (uint8_t)((_held ? 1 : 0) | (_horizontalScrollOffset == 0 ? 2 : 0) |
                   (_verticalScrollOffset == 0 ? 4 : 0));
}

// Below the characters and right of them, in the padding: a track that
// stands for the 64 columns or the 16 rows, and on it a bar for the ones
// that are shown. Where all are shown there is no bar.
void M1Terminal::_drawBars() {
  if (!isActive() || _contentWidth == 0) {
    return;
  }
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const uint16_t trackColor = M1Shield.convertColor(MIRROR_BAR_TRACK);
  const uint16_t barColor = M1Shield.convertColor(TERMINAL_COLOR_FG);

  const uint8_t columns = MirrorView::visibleColumns(_contentWidth);
  if (columns < TERM_COLS) {
    const MirrorView::Bar bar =
        MirrorView::bar(_contentWidth, TERM_COLS, columns, _horizontalScrollOffset);
    const int16_t y = (int16_t)(_contentTop + _contentHeight + 1);
    gfx.fillRect(_contentLeft, y, _contentWidth, 2, trackColor);
    gfx.fillRect(_contentLeft + bar.start, y, bar.length, 2, barColor);
  }

  const uint8_t rows = MirrorView::visibleRows(_contentHeight);
  if (rows < TERM_ROWS) {
    const MirrorView::Bar bar =
        MirrorView::bar(_contentHeight, TERM_ROWS, rows, _verticalScrollOffset);
    const int16_t x = (int16_t)(_contentLeft + _contentWidth + 1);
    gfx.fillRect(x, _contentTop, 2, _contentHeight, trackColor);
    gfx.fillRect(x, _contentTop + bar.start, 2, bar.length, barColor);
  }
  _unflushed = true;
}

void M1Terminal::_toggleHold() {
  _held = !_held;
  _titleStale = true;
  if (!_held) {
    // Live again: read at the top of the next sweep, not an interval later.
    _model1VideoLoadTime = millis() - TERM_RELOAD_INTERVAL_MS;
  }
  Globals.logger.infoF(_held ? F("Video: mirror held, the bus is left alone")
                             : F("Video: mirror live"));
}

uint8_t M1Terminal::_getPixelLine(uint8_t charIndex, uint8_t graphicIndex, uint8_t charY,
                                  uint8_t graphicY) {
  if (charIndex < 128) {
    // ASCII character: use font bitmap data
    if (charY < TERM_CHAR_HEIGHT) {
      // Read character scanline from PROGMEM and apply bit shift
      return pgm_read_byte(&(TERM_CHARACTERS[_fontIndex][charIndex][charY])) << TERM_CHAR_START_BIT;
    } else {
      // Beyond character height: return blank scanline
      return 0;
    }
  } else {
    // Graphics character: use graphics pattern data
    return pgm_read_byte(&(TERM_GRAPHICS[graphicIndex][graphicY])) << TERM_GRAPHICS_START_BIT;
  }
}

void M1Terminal::_updateXY(int16_t terminalX, int16_t terminalY, uint8_t currentCharIndex,
                           uint8_t previousCharIndex) {
  // Get display reference and begin batch update
  Adafruit_GFX& gfx = M1Shield.getGFX();
  gfx.startWrite();

  // Calculate graphics character indices (0-63 range)
  uint8_t currentGraphicIndex = currentCharIndex % 64;
  uint8_t previousGraphicIndex = previousCharIndex % 64;

  // Render all scanlines for this character position
  // Graphics: 3 base lines x 4 repetitions = 12 total lines
  for (int16_t graphicY = 0, charY = 0; graphicY < TERM_GRAPHICS_HEIGHT; graphicY++) {
    for (int16_t i = 0; i < TERM_GRAPHICS_HEIGHT_REPEAT; i++, charY++) {
      // Extract pixel patterns for current and previous characters
      uint8_t currentPixelLine =
          _getPixelLine(currentCharIndex, currentGraphicIndex, charY, graphicY);
      // 255 used to be treated as a "no previous data" sentinel here, but
      // 0xFF is a legitimate TRS-80 graphics character (all cells set), so a
      // cell that genuinely held 0xFF diffed against a blank line and left
      // stale pixels behind. No caller ever passed it as a sentinel, and
      // forced redraws already go through _redrawIndex in _updatePixelLine().
      uint8_t previousPixelLine =
          _getPixelLine(previousCharIndex, previousGraphicIndex, charY, graphicY);

      // Update this scanline with differential rendering
      _updatePixelLine(gfx, currentPixelLine, previousPixelLine, terminalX, terminalY, charY);
    }
  }

  // Complete batch update
  gfx.endWrite();
}

void M1Terminal::_updatePixelLine(Adafruit_GFX& gfx, uint8_t currentPixelLine,
                                  uint8_t previousPixelLine, int16_t terminalX, int16_t terminalY,
                                  uint16_t y) {
  // Calculate absolute screen coordinates
  int16_t xCoord = _contentLeft + terminalX;
  int16_t yCoord = _contentTop + terminalY + y;

  uint16_t fgColor = M1Shield.convertColor(TERMINAL_COLOR_FG);
  uint16_t bgColor = M1Shield.convertColor(TERMINAL_COLOR_BG);

  // Vertical bounds are the same for every pixel in this scanline, so test
  // once rather than six times. Note `<`, not `<=`: for a content area of
  // height H the valid rows are 0..H-1.
  const int16_t rowY = terminalY + (int16_t)y;
  if (rowY < 0 || rowY >= (int16_t)_contentHeight) {
    return;
  }

  // With 32 characters to the line a pixel of the shape is two pixels wide.
  const int16_t scale = _wide ? 2 : 1;

  // Process all 6 pixels in this scanline
  for (int16_t x = 0; x < TERM_CHAR_WIDTH; x++) {
    // Extract current and previous pixel states (MSB = leftmost)
    bool hasPixel = (currentPixelLine & 0x80);
    bool wasPixel = (previousPixelLine & 0x80);

    // Update pixel only if it changed or during forced redraw
    if (_redrawIndex != NO_REDRAW || (hasPixel != wasPixel)) {
      for (int16_t s = 0; s < scale; s++) {
        // Signed comparison, so a character scrolled partly off the left
        // edge still draws the columns that ARE visible. The old guard
        // required terminalX >= 0 for the whole character, which dropped
        // left-clipped characters entirely even though _updateNext()
        // deliberately passes them in (it admits a cell that is partly out).
        const int16_t colX = terminalX + x * scale + s;
        if (colX >= 0 && colX < (int16_t)_contentWidth) {
          gfx.writePixel(xCoord + x * scale + s, yCoord, hasPixel ? fgColor : bgColor);
        }
      }
    }

    // Shift every iteration, including clipped pixels: these used to sit
    // inside the bounds check, so a clipped column consumed no bit and the
    // remaining columns rendered the wrong ones.
    currentPixelLine <<= 1;
    previousPixelLine <<= 1;
  }
}

bool M1Terminal::_updateNext() {
  if (!isActive())
    return false;

  bool drawn = false;

  // Check if character needs updating (changed or during redraw)
  if (_redrawIndex != NO_REDRAW ||
      _bufferedVidMem[_currentUpdateIndex] != _writtenVidMem[_currentUpdateIndex]) {
    // Convert character grid coordinates to pixel coordinates
    int16_t terminalX =
        (_xCoordinate - _horizontalScrollOffset) * TERM_CHAR_WIDTH;  // Apply horizontal scroll
    int16_t terminalY =
        (_yCoordinate - _verticalScrollOffset) * TERM_CHAR_FULL_HEIGHT;  // Apply vertical scroll

    // Only render if character is within the visible viewport, and one of
    // those the Model I shows: with 32 to the line, the even columns. Such a
    // cell is twice as wide and begins where its column begins, so the place
    // is the same in both modes.
    if (MirrorView::isShown(_xCoordinate, _wide) &&
        terminalX >= -(int16_t)MirrorView::cellWidth(_wide) && terminalX < (int16_t)_contentWidth &&
        terminalY >= -TERM_CHAR_FULL_HEIGHT && terminalY < (int16_t)_contentHeight) {
      _updateXY(terminalX, terminalY, _bufferedVidMem[_currentUpdateIndex],
                _writtenVidMem[_currentUpdateIndex]);
      drawn = true;
    }

    // Update shadow buffer to reflect rendered state
    _writtenVidMem[_currentUpdateIndex] = _bufferedVidMem[_currentUpdateIndex];
  }

  // Advance to next character position
  _currentUpdateIndex++;

  // Handle end-of-row wraparound
  _xCoordinate++;
  if (_xCoordinate >= TERM_COLS) {
    _xCoordinate = 0;  // Reset to left column
    _yCoordinate++;    // Move to next row
  }

  // Handle end-of-screen wraparound
  if (_yCoordinate >= TERM_ROWS) {
    _yCoordinate = 0;         // Reset to top row
    _currentUpdateIndex = 0;  // Reset to first character
  }

  // Check if full redraw cycle is complete
  if (_currentUpdateIndex == _redrawIndex) {
    _redrawIndex = NO_REDRAW;
  }
  return drawn;
}

// Every pixel is written from here until the sweep is back at this position.
void M1Terminal::_redraw() {
  _redrawIndex = _currentUpdateIndex;
}

void M1Terminal::_scrollHorizontal(bool right) {
  const uint8_t visible = MirrorView::visibleColumns(_contentWidth);
  const uint8_t step = MirrorView::columnStep(visible);
  _horizontalScrollOffset = right ? MirrorView::stepForward(_horizontalScrollOffset, step,
                                                            MirrorView::maxColumnOffset(visible))
                                  : MirrorView::stepBack(_horizontalScrollOffset, step);
  _redraw();  // the view has moved: draw all of it
  _drawBars();
}

void M1Terminal::_scrollVertical(bool down) {
  const uint8_t visible = MirrorView::visibleRows(_contentHeight);
  const uint8_t step = MirrorView::rowStep(visible);
  _verticalScrollOffset =
      down ? MirrorView::stepForward(_verticalScrollOffset, step, MirrorView::maxRowOffset(visible))
           : MirrorView::stepBack(_verticalScrollOffset, step);
  _redraw();
  _drawBars();
}

void M1Terminal::_nextFont() {
  _fontIndex = (_fontIndex + 1) % TERM_CHAR_FONTS;
  _redraw();  // Schedule full redraw with new font
}

// One takeover covers the whole read. The bytes are read one at a time on
// purpose: the library's block read runs the same per-byte loop, but into a
// buffer it allocates, which would be a 1 KB malloc, a copy and a free on
// every load.
void M1Terminal::_loadFromModel1() {
  // Stamped on every attempt, so that a refused takeover is retried at the
  // reload interval and not on every pass of the loop.
  _model1VideoLoadTime = millis();

  // While a refusal lasts, do not ask again: each refusal is a log line, and
  // one per run of them is enough.
  if (_busRefused && Model1.hasActiveTestSignal()) {
    return;
  }

  BusScope bus;
  if (!bus.acquire(F("screen mirror"))) {
    if (!_busRefused && !isSmallDisplay()) {
      notifyF(busRefusedText());
    }
    _busRefused = true;
    return;
  }
  _busRefused = false;

  for (uint16_t i = 0; i < sizeof(_bufferedVidMem); i++) {
    _bufferedVidMem[i] = Model1.readMemory(MemoryMap::VIDEO_RAM_START + i);
  }
  // While the bus is taken anyway: 32 or 64 characters to the line.
  const bool wide = !Globals.cassette.is64CharacterMode();
  bus.release();
  _loadCount++;

  // The first reading is taken as it is. After that the mirror follows a
  // change of mode when two reads in a row have said so: the library reads
  // the port without settle time (docs/constraints.md, section 16), and one
  // odd reading would draw the whole screen twice.
  if (wide != _wide && (!_model1Loaded || wide == _lastReadWide)) {
    _wide = wide;
    _redraw();
    Globals.logger.infoF(F("Video: mirror draws %u characters to the line"),
                         (unsigned int)(_wide ? 32 : 64));
  }
  _lastReadWide = wide;

  _model1Loaded = true;
}

void M1Terminal::loop() {
  ContentScreen::loop();  // a notification times out there

  // Process incremental character rendering when terminal is active
  if (!isActive())
    return;

  // The footer follows the place of the view and the hold; the title says
  // when the picture is held. Neither is drawn by being set.
  if (_footerNow() != _shownFooter) {
    _setFooter();
    _drawFooter();
    _unflushed = true;
  }
  if (_titleStale) {
    setTitleF(_held ? F("Mirror: Hold") : F("Screen Mirror"));
    _drawHeader();
    _titleStale = false;
    _unflushed = true;
  }

  // Load at once when the screen opens, then at the top of a display sweep.
  // Either way the last attempt has to be TERM_RELOAD_INTERVAL_MS old:
  // every load is a bus takeover, and the interval is what limits their rate.
  // While the picture is held, nothing is loaded.
  if (!_held && (!_model1Loaded || _currentUpdateIndex == 0) &&
      Timing::elapsed(millis(), _model1VideoLoadTime, TERM_RELOAD_INTERVAL_MS)) {
    _loadFromModel1();

    // The first load is also when the content area is measured. The full
    // draw that follows clears it; the characters come with the next passes.
    if (_contentHeight == 0 || _contentWidth == 0) {
      _contentLeft = _getContentLeft() + TERMINAL_PADDING;
      _contentTop = _getContentTop() + TERMINAL_PADDING;
      _contentWidth = _getContentWidth() - TERMINAL_PADDING - TERMINAL_PADDING;
      _contentHeight = _getContentHeight() - TERMINAL_PADDING - TERMINAL_PADDING;

      refresh();
      return;
    }
  }

  // One character per pass.
  if (_updateNext()) {
    _unflushed = true;
  }

  // A buffered display (the OLED panels) shows nothing until it is sent its
  // whole frame, which takes far longer than drawing a character. Once per
  // sweep, and only when the sweep drew something: sent after every
  // character, a sweep took 1,024 frames.
  if (_currentUpdateIndex == 0 && _unflushed) {
    M1Shield.display();
    _unflushed = false;
  }
}

void M1Terminal::_drawContent() {
  if (!isActive())
    return;

  uint16_t top = _getContentTop();
  uint16_t left = _getContentLeft();
  uint16_t width = _getContentWidth();
  uint16_t height = _getContentHeight();

  Adafruit_GFX& gfx = M1Shield.getGFX();

  gfx.fillRect(left, top, width, height,
               M1Shield.convertColor(_model1Loaded ? TERMINAL_COLOR_BG : NO_DATA_COLOR_BG));

  if (_model1Loaded) {
    _redraw();  // loop() draws the characters
    _drawBars();
    return;
  }

  // Nothing has been read yet: say whether that is still to come or was
  // refused. Small text where the large would not fit.
  const __FlashStringHelper* text = _busRefused ? busRefusedText() : F("Reading VRAM...");
  const uint16_t length = strlen_P((PGM_P)text);
  const uint8_t size = (length * 12 <= width) ? 2 : 1;
  gfx.setTextColor(M1Shield.convertColor(NO_DATA_COLOR_FG));
  gfx.setTextSize(size);
  gfx.setCursor(MirrorView::centred(left, width, length * 6 * size),
                MirrorView::centred(top, height, 8 * size));
  gfx.print(text);
  gfx.setTextSize(1);
}

Screen* M1Terminal::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  // Only process input when terminal is active
  if (!isActive()) {
    return nullptr;
  }

  if (action & BUTTON_MENU) {  // Go back to the menu
    // How often this visit took the bus: what a crash of the mirrored
    // machine is to be read with (docs/constraints.md, section 1).
    Globals.logger.infoF(F("Video: mirror left, bus taken %lu times"), (unsigned long)_loadCount);
    return makeScreen<VideoMenu>();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side scrolls a step at a time
  }

  // Hold or live. Not before the first read: there is nothing to hold yet.
  if (action & BUTTON_SELECT) {
    if (_contentWidth != 0) {
      _toggleHold();
    }
    return nullptr;
  }

  // Font switching (Left + Right combination)
  if (((action & BUTTON_LEFT) && (action & BUTTON_RIGHT)) || action & BUTTON_JOYSTICK) {
    _nextFont();
    return nullptr;
  }

  if (action & RIGHT_ANY) {
    _scrollHorizontal(true);
    return nullptr;
  }

  // At the left and at the top edge there is nowhere to scroll to: there
  // these two buttons switch the font.
  if (action & LEFT_ANY) {
    if (_horizontalScrollOffset == 0) {
      _nextFont();
    } else {
      _scrollHorizontal(false);
    }
    return nullptr;
  }

  if (action & UP_ANY) {
    if (_verticalScrollOffset == 0) {
      _nextFont();
    } else {
      _scrollVertical(false);
    }
    return nullptr;
  }

  if (action & DOWN_ANY) {
    _scrollVertical(true);
    return nullptr;
  }

  // No screen navigation occurred
  return nullptr;
}
