#ifndef HARNESS_CONFIG_H
#define HARNESS_CONFIG_H

// Build options of the Test Harness.
//
// Change a default below, or leave this file alone and pass the option to the
// compiler - a value from the command line wins:
//
//   PlatformIO   build_flags = -DHARNESS_DISPLAY=HARNESS_DISPLAY_ST7789_320x240
//   arduino-cli  --build-property
//                "compiler.cpp.extra_flags=-DHARNESS_DISPLAY=HARNESS_DISPLAY_ST7789_320x240"
//
// The options are macros because the preprocessor has to see them. They all
// start with HARNESS_, which nothing else in the sketch does.

// ---------------------------------------------------------------------------
// Display: HARNESS_DISPLAY
// ---------------------------------------------------------------------------
//
// Exactly one of the values below. The shield connects a display to the SPI
// pins (50-52, chip select 9) or to I2C (20/21). A display with a parallel
// interface cannot be used: the port pins such a driver needs carry the
// Model I's address and data bus.
//
//   value                            panel                    driver header
//   HARNESS_DISPLAY_ST7789_320x240   ST7789, 320 x 240        Adafruit_ST7789.h
//   HARNESS_DISPLAY_ST7789_240x240   ST7789, 240 x 240        Adafruit_ST7789.h
//   HARNESS_DISPLAY_ST7789_320x170   ST7789, 320 x 170        Adafruit_ST7789.h
//   HARNESS_DISPLAY_ST7735           ST7735, 128 x 160        Adafruit_ST7735.h
//   HARNESS_DISPLAY_ST7796           ST7796, 480 x 320        Adafruit_ST7796S.h
//   HARNESS_DISPLAY_ILI9341          ILI9341, 320 x 240       Adafruit_ILI9341.h
//   HARNESS_DISPLAY_HX8357           HX8357, 320 x 480        Adafruit_HX8357.h
//   HARNESS_DISPLAY_SSD1306          SSD1306 OLED, 128 x 64   Adafruit_SSD1306.h
//   HARNESS_DISPLAY_SH1106           SH1106 OLED, 128 x 64    Adafruit_SH110X.h
//   HARNESS_DISPLAY_ILI9325          cannot be built, see the sketch
//
// The first five drivers come with the "Adafruit ST7735 and ST7789 Library"
// (1.11.0 or newer for the ST7796), which both build paths install. For any
// other panel, install the library that provides its driver header as well.
// The two OLED panels are monochrome.

#define HARNESS_DISPLAY_ST7789_320x240 1
#define HARNESS_DISPLAY_ST7789_240x240 2
#define HARNESS_DISPLAY_ST7789_320x170 3
#define HARNESS_DISPLAY_ST7735 4
#define HARNESS_DISPLAY_ST7796 5
#define HARNESS_DISPLAY_ILI9341 6
#define HARNESS_DISPLAY_HX8357 7
#define HARNESS_DISPLAY_SSD1306 8
#define HARNESS_DISPLAY_SH1106 9
#define HARNESS_DISPLAY_ILI9325 10

#ifndef HARNESS_DISPLAY
#define HARNESS_DISPLAY HARNESS_DISPLAY_ST7796
#endif

// ---------------------------------------------------------------------------
// Joystick: HARNESS_ENABLE_JOYSTICK
// ---------------------------------------------------------------------------
//
// 1 = menus and screens also react to the shield's joystick.
//
// The joystick is an optional module. Without one its two analog inputs
// float and are read as random movement, so this is off unless a joystick is
// fitted.

#ifndef HARNESS_ENABLE_JOYSTICK
#define HARNESS_ENABLE_JOYSTICK 0
#endif

// ---------------------------------------------------------------------------
// Boot logo: HARNESS_BOOT_LOGO_MS
// ---------------------------------------------------------------------------
//
// How long the logo is shown at power-on, in milliseconds. Any button ends it
// sooner.

#ifndef HARNESS_BOOT_LOGO_MS
#define HARNESS_BOOT_LOGO_MS 5000
#endif

// ---------------------------------------------------------------------------
// Debug log: HARNESS_DEBUG
// ---------------------------------------------------------------------------
//
// 1 = debug-level lines (LOG_DEBUG, see globals.h) are written to the serial
// log. 0 = they are not compiled in and cost neither flash nor time.

#ifndef HARNESS_DEBUG
#define HARNESS_DEBUG 0
#endif

// ---------------------------------------------------------------------------
// Build identifier: HARNESS_BUILD_ID
// ---------------------------------------------------------------------------
//
// A text that says which source the firmware was built from. The boot log
// and the About screen show it beside the version, so that a report can be
// matched to a commit.
//
// It has no default here, because nobody sets it by hand:
//   PlatformIO   scripts/build_id.py writes `git describe --always --dirty`
//                into a generated header that globals.cpp includes.
//   arduino-cli  pass -DHARNESS_BUILD_ID=\"...\" as above; the CI job does.
//   Arduino IDE  nothing sets it, and it reads "dev".

// ---------------------------------------------------------------------------
// Experimental features: HARNESS_EXPERIMENTAL
// ---------------------------------------------------------------------------
//
// 1 = features that are written but not yet proven on a known-good Model I
// can be selected. Their results are not to be trusted until they have been.
// Today that is the Cassette Test Suite, which records readings but does not
// judge them yet.

#ifndef HARNESS_EXPERIMENTAL
#define HARNESS_EXPERIMENTAL 0
#endif

#endif  // HARNESS_CONFIG_H
