#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

// Define compilation environment for Arduino IDE
#ifndef PLATFORMIO_COMPILATION
#define ARDUINO_IDE_COMPILATION
#endif

#include "./BusScope.h"
#include "./ScreenFactory.h"
#include "./StatusLed.h"
#include "./globals.h"
#include "./screens/WelcomeConsole.h"

// Arduino IDE helper - include all source files
#include "./arduino_ide_includes.h"

// First, tell the system which display you have

// For ST7789 240x320 displays (most common, landscape becomes 320x240)
// #include <Display_ST7789_320x240.h>
// Display_ST7789_320x240 displayProvider;

// For ST7789 240x240 square displays
// #include <Display_ST7789_240x240.h>
// Display_ST7789_240x240 displayProvider;

// For ST7789 320x170 wide displays (landscape)
// #include <Display_ST7789_320x170.h>
// Display_ST7789_320x170 displayProvider;

// For smaller ST7735 128x160 displays
// #include <Display_ST7735.h>
// Display_ST7735 displayProvider;

// For large ST7796 320x480 displays (landscape becomes 480x320)
 #include <Display_ST7796.h>
 Display_ST7796 displayProvider;

// For parallel ILI9325 240x320 displays (landscape becomes 320x240)
// #include <Display_ILI9325.h>
// Display_ILI9325 displayProvider;

// For ILI9341 240x320 displays (landscape becomes 320x240)
// #include <Display_ILI9341.h>
// Display_ILI9341 displayProvider;

// For large HX8357 320x480 displays
// #include <Display_HX8357.h>
// Display_HX8357 displayProvider;

// For monochrome SSD1306 OLED displays (128x64)
// #include <Display_SSD1306.h>
// Display_SSD1306 displayProvider;

// For monochrome SH1106 OLED displays (128x64)
// #include <Display_SH1106.h>
// Display_SH1106 displayProvider;

// Compact logo (64x64, 16-color palette + RLE) in PROGMEM
#include "./logo.h"

void setup() {
  Serial.begin(115200);
  Globals.begin();  // loggers first, so that everything below can report

  // Timer 2 drives DRAM refresh through ISR(TIMER2_COMPA_vect) below.
  // This was begin(-1) - "no refresh" - so the ISR was unreachable code and
  // every TEST-asserted operation ran on unrefreshed DRAM. The retention
  // test failed on healthy hardware as a result.
  Model1.begin(2);
  releaseSharedLines();  // INT* and WAIT* idle as inputs, see BusScope.h

  // Slow the refresh down. The library's default (CTC_TRIGGER = 89, prescaler
  // 1) gives a 90-cycle period against a ~71-cycle ISR - 79% of the CPU, so
  // everything interruptible runs 4.7x slower whenever TEST is asserted.
  //
  // DRAM needs 128 rows refreshed every 2ms. At OCR2A = 200 a full sweep
  // takes 128 * 201 * 62.5ns = 1.61ms, still inside spec, for 35% CPU.
  //
  // This is deliberately slower than the library's own target: its sizing
  // comment calls OCR2A = 124 (a 1.0ms sweep) the minimum needed. The margin
  // here is about 0.39ms (20%) against the 2ms DRAM figure, calculated, not
  // measured. Do not raise the value: about 249 is the 2.0ms limit.
  //
  // Must be set AFTER begin(2), which writes OCR2A = CTC_TRIGGER itself.
  OCR2A = 200;

  M1Shield.begin(displayProvider);

  // Optionally enable joystick input for menus
  // M1Shield.activateJoystick();

  Globals.logger.infoF(F("=== TRS-80 Model 1 Testharness ==="));

  // Show logo
  drawLogo(displayProvider.getGFX(), displayProvider.width(), displayProvider.height());
  delay(5000);  // the logo stays for five seconds

  // Start with the welcome console
  Screen* first = makeScreen<WelcomeConsole>();
  if (first == nullptr) {
    // Nothing can be shown. The failure is already on the serial port;
    // the LED is the only other way to say so.
    StatusLed::show(TestOutcome::FAIL);
    return;
  }
  M1Shield.setScreen(first);
}

// DRAM refresh. Armed and disarmed by Model1.activateTestSignal() /
// deactivateTestSignal(), so it runs only while the bus is held through
// those calls. Code that asserts TEST* with the raw Model1LowLevel call gets
// no refresh at all: the bus diagnostic, the signal generator, and the song
// player (which switches refresh off on purpose). See docs/constraints.md,
// section 5.
//
// WARNING: Timer 2 output-compare A is also Mega pin 10, the blue channel of
// the shield's RGB LED. M1Shield::setLEDColor(r, g, b) calls analogWrite() on
// that pin, and any value other than 0 or 255 writes OCR2A - silently
// reprogramming the refresh period set in setup(). Every call site currently
// uses the LEDColor enum overload, whose cases only ever pass 0 or 255, and
// analogWrite short-circuits those to digitalWrite without touching the
// timer. Do not introduce an intermediate-value call.
ISR(TIMER2_COMPA_vect) {
  Model1.nextUpdate();
}

void loop() {
  M1Shield.loop();
}
