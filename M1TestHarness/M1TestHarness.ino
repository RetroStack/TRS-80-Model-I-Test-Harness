#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

// Define compilation environment for Arduino IDE
#ifndef PLATFORMIO_COMPILATION
#define ARDUINO_IDE_COMPILATION
#endif

#include "./BusScope.h"
#include "./Buttons.h"
#include "./ScreenFactory.h"
#include "./StatusLed.h"
#include "./Texts.h"
#include "./config.h"
#include "./globals.h"
#include "./screens/WelcomeConsole.h"

// Arduino IDE helper - include all source files
#include "./arduino_ide_includes.h"

// The display, chosen with HARNESS_DISPLAY in config.h.
#if HARNESS_DISPLAY == HARNESS_DISPLAY_ST7789_320x240
#include <Display_ST7789_320x240.h>
Display_ST7789_320x240 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7789_240x240
#include <Display_ST7789_240x240.h>
Display_ST7789_240x240 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7789_320x170
#include <Display_ST7789_320x170.h>
Display_ST7789_320x170 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7735
#include <Display_ST7735.h>
Display_ST7735 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7796
#include <Display_ST7796.h>
Display_ST7796 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ILI9341
#include <Display_ILI9341.h>
Display_ILI9341 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_HX8357
#include <Display_HX8357.h>
Display_HX8357 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_SSD1306
#include <Display_SSD1306.h>
Display_SSD1306 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_SH1106
#include <Display_SH1106.h>
Display_SH1106 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ILI9325
// The library's Display_ILI9325.h needs <Adafruit_ILI9325.h>, which no library
// provides. The ILI9325 drivers that do exist use an 8-bit parallel interface
// on the port pins that carry the Model I's bus, so they cannot be used here.
#error "HARNESS_DISPLAY_ILI9325 cannot be built: no usable driver exists. See config.h."
#else
#error "HARNESS_DISPLAY has no known value. See the list in config.h."
#endif

// Compact logo (64x64, 16-color palette + RLE) in PROGMEM
#include "./logo.h"

void setup() {
  Serial.begin(115200);
  Globals.begin();  // loggers first, so that everything below can report

  // Who is speaking, before anything else writes to the log: a captured log
  // starts with what a support request has to say about the firmware.
  Globals.logger.infoF(F("Boot: %S %S"), Text::productName(), GlobalsClass::VERSION);
  Globals.logger.infoF(F("Boot: build %S (%S), library %u.%u.%u"), GlobalsClass::BUILD_ID,
#ifdef PLATFORMIO_COMPILATION
                       F("PlatformIO"),
#else
                       F("Arduino"),
#endif
                       Model1.getVersionMajor(), Model1.getVersionMinor(),
                       Model1.getVersionRevision());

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
  Globals.logger.infoF(F("Boot: DRAM refresh OCR2A=%u"), (unsigned int)OCR2A);

  if (!M1Shield.begin(displayProvider)) {
    // The display could not be started: its driver found no room for its
    // buffer, or it is not the display this firmware was built for. Nothing
    // can be drawn - drawing would go through a display that does not exist.
    // The log says so, the LED shows it, and no screen is opened; loop() runs
    // without one.
    Globals.logger.errF(F("Boot: display %s did not start. Was the firmware built for the "
                          "display that is fitted? See HARNESS_DISPLAY in config.h."),
                        displayProvider.name());
    StatusLed::show(TestOutcome::FAIL);
    return;
  }
  Globals.logger.infoF(F("Boot: display %s, %ux%u"), displayProvider.name(),
                       M1Shield.getScreenWidth(), M1Shield.getScreenHeight());

#if HARNESS_ENABLE_JOYSTICK
  M1Shield.activateJoystick();  // only with a joystick fitted, see config.h
#endif

  // The logo, for HARNESS_BOOT_LOGO_MS or until a button is pressed.
  drawLogo(displayProvider.getGFX(), displayProvider.width(), displayProvider.height());
  for (const unsigned long shownAt = millis(); millis() - shownAt < HARNESS_BOOT_LOGO_MS;) {
    if (anyButtonWasPressed()) {
      break;
    }
    delay(10);
  }

  Globals.logger.infoF(F("Boot: free RAM %u bytes"), freeRamBytes());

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
