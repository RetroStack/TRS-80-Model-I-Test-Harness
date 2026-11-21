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

#ifdef ARDUINO_IDE_COMPILATION

// Include all screen implementation files - main level
#include "./screens/BoardRevisionMenu.cpp"
#include "./screens/DiagnosticConsole.cpp"
#include "./screens/HardwareDetectionConsole.cpp"
#include "./screens/MainMenu.cpp"
#include "./screens/RAMTestSuiteConsole.cpp"
#include "./screens/WelcomeConsole.cpp"

// About screens
#include "./screens/about/AboutConsole.cpp"

// Advanced screens
#include "./screens/advanced/AdvancedMenu.cpp"
#include "./screens/advanced/AdvancedSignalController.cpp"
#include "./screens/advanced/SignalGenerator.cpp"
#include "./screens/advanced/SignalOscilloscope.cpp"

// Cassette screens
#include "./screens/cassette/CassetteMenu.cpp"
#include "./screens/cassette/CassetteSongData.cpp"
#include "./screens/cassette/CassetteSongPlayerMenu.cpp"
#include "./screens/cassette/CassetteTestSuiteConsole.cpp"

// DRAM screens
#include "./screens/dram/DRAMContentViewerConsole.cpp"
#include "./screens/dram/DRAMMenu.cpp"
#include "./screens/dram/DRAMTestSuiteConsole.cpp"

// Keyboard screens
#include "./screens/keyboard/KeyboardTester.cpp"

// ROM screens
#include "./screens/rom/ROMContentViewerConsole.cpp"
#include "./screens/rom/ROMDetectionConsole.cpp"
#include "./screens/rom/ROMMenu.cpp"

// Video screens
#include "./screens/video/M1Terminal.cpp"
#include "./screens/video/VRAMContentViewerConsole.cpp"
#include "./screens/video/VRAMTestSuiteConsole.cpp"
#include "./screens/video/VideoMenu.cpp"
#include "./screens/video/test_screens/VideoTestScreensMenu.cpp"

#endif  // ARDUINO_IDE_COMPILATION
