/*
 * TRS-80 Model I Test Harness - PlatformIO entry point
 *
 * The application is the Arduino sketch in the M1TestHarness folder, so that
 * the Arduino IDE can open it. PlatformIO builds this file, which includes
 * the sketch.
 *
 * PLATFORMIO_COMPILATION tells the sketch not to pull the screen sources in
 * through arduino_ide_includes.h: PlatformIO compiles each of them on its
 * own (build_src_filter in platformio.ini), and they would be defined twice.
 */
#define PLATFORMIO_COMPILATION
#include "../M1TestHarness/M1TestHarness.ino"
