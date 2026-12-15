// Arduino IDE helper file to ensure all screen .cpp files are compiled.
//
// The Arduino IDE compiles the sketch folder but not its subfolders, so every
// .cpp under screens/ is pulled into the sketch's translation unit here.
// PlatformIO does not use this file: the build_src_filter in platformio.ini
// compiles those sources one by one.
//
// Rule: every new .cpp under screens/ must be added below. A .cpp next to the
// .ino (such as globals.cpp) must NOT be added: the IDE already compiles it on
// its own, and listing it here would define everything in it twice.
// scripts/check.sh verifies both.

#ifndef ARDUINO_IDE_INCLUDES_H
#define ARDUINO_IDE_INCLUDES_H

#ifdef ARDUINO_IDE_COMPILATION

// The boot chain and the main menu
#include "./screens/BusCheckConsole.cpp"
#include "./screens/HardwareDetectionConsole.cpp"
#include "./screens/MainMenu.cpp"
#include "./screens/WelcomeConsole.cpp"

// About
#include "./screens/about/AboutConsole.cpp"

// Advanced
#include "./screens/advanced/AdvancedMenu.cpp"
#include "./screens/advanced/AdvancedSignalController.cpp"
#include "./screens/advanced/SignalGeneratorMenu.cpp"
#include "./screens/advanced/SignalOscilloscope.cpp"

// Board Rev
#include "./screens/board/BoardRevisionMenu.cpp"

// Cassette
#include "./screens/cassette/CassetteMenu.cpp"
#include "./screens/cassette/CassetteSongData.cpp"
#include "./screens/cassette/CassetteSongPlayerMenu.cpp"
#include "./screens/cassette/CassetteTestSuiteConsole.cpp"

// Shared by the screens of several menus
#include "./screens/common/MemoryViewerConsole.cpp"
#include "./screens/common/QrDraw.cpp"
#include "./screens/common/RAMTestSuiteConsole.cpp"
#include "./screens/common/RamSingleTestMenu.cpp"

// Diagnosis
#include "./screens/diagnosis/BoardMapView.cpp"
#include "./screens/diagnosis/DiagnosisConsole.cpp"

// DRAM
#include "./screens/dram/DRAMMenu.cpp"
#include "./screens/dram/DRAMSuite.cpp"

// Exp Interface
#include "./screens/expansion/EiCheckConsole.cpp"
#include "./screens/expansion/EiRamSuite.cpp"
#include "./screens/expansion/ExpansionMenu.cpp"

// Keyboard
#include "./screens/keyboard/KeyboardTester.cpp"

// ROM
#include "./screens/rom/ROMDetectionConsole.cpp"
#include "./screens/rom/ROMDumpConsole.cpp"
#include "./screens/rom/ROMMenu.cpp"

// Shield Test
#include "./screens/shield/ShieldTestConsole.cpp"

// Target
#include "./screens/target/TargetConsole.cpp"

// Video
#include "./screens/video/ScreenMirror.cpp"
#include "./screens/video/VRAMSuite.cpp"
#include "./screens/video/VideoMenu.cpp"
#include "./screens/video/VideoTestScreensMenu.cpp"

#endif  // ARDUINO_IDE_COMPILATION

#endif  // ARDUINO_IDE_INCLUDES_H
