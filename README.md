# TRS-80 Model I Test Harness

Firmware for an Arduino Mega 2560 with the RetroStack M1Shield that tests a TRS-80 Model I
through its expansion connector: it takes over the machine's bus and checks the bus lines,
the ROMs, the dynamic and video RAM, the keyboard and the video circuit, with the results on
the shield's display and on the serial port. From what the tests find it works out which
parts are cleared and which are suspect. It can also test an Expansion Interface, with a
Model I or on its own.

**Status: 1.8.0, in development.** Versions up to 1.0.x ran on the author's Model I. Nothing
since the 1.1.0 sweep has run on a machine: it has been checked by builds for every display,
by tests on the development computer and, since 1.2.0, on the simulated bench, against
models of the boards made from their schematics
([docs/simulated-bench.md](docs/simulated-bench.md)). That covers what is new since 1.1.0 -
the parts ledger and its swap of a suspect, what is on the cable, the Expansion Interface
checks, the board map. It has not been tried on every board revision or every display it can be built
for, and two of its tests are experimental and say so: the cassette tests on their screen,
the bus check's crosstalk check when it finds a pair. What changed and when is in
[CHANGELOG.md](CHANGELOG.md); what is unfinished is in [TODO.md](TODO.md). If you run it on
a machine, healthy or not, the
[field-run form](https://github.com/RetroStack/TRS-80-Model-I-Test-Harness/issues/new?template=field_run.yml)
takes what it found: that is the evidence the project lacks most.

## Read this before you connect it

- **Tests destroy what is in the Model I's memory**, and taking over the bus stops whatever
  program was running. Switch the Model I off and on again after testing.
- **Plug and unplug the cable only with the Model I switched off.**
- **The harness has power whenever its cable is on a Model I that is on.** Plug USB into the
  Mega before you switch the Model I on, and switch the Model I off before USB comes out. On
  a Rev A, D or E main board edge connector pin 39 is the +5 V rail, and it reaches the Mega's
  pin 17 with nothing in between: a Model I that is on feeds an unpowered harness through that
  pin's protection diode, which is not made for it. Flash new firmware with the Model I off or
  the cable unplugged. ([docs/constraints.md](docs/constraints.md), section 21)
- **Taking over the bus does not always work.** The Model I's `TEST*` line stops the CPU
  without waiting for it to finish what it is doing. A result that changes from one run to
  the next is a reason to run the test again, not yet a reason to change a chip. The RAM
  tests compare each takeover with the ROM and say INCONCLUSIVE when it does not hold.
- **The Signal Generator (Advanced menu) drives the Model I's bus lines directly.** It can
  set lines against a running machine. It asks before the combinations that are known to
  be harmful; it cannot know all of them.
- **A Rev A main board** keeps driving three of the lines the harness drives. The firmware
  shows a caution when that revision is selected.
- **An Expansion Interface has two bus connectors**: its **bus connector** (`J2`), where the
  Model I's cable goes, and its **outward connector** (`J3`), for devices behind it. The
  harness goes onto the bus connector, never onto the outward connector: there the interface
  drives the bus itself.

The rules behind these, and the rest of what the hardware does not forgive, are in
[docs/constraints.md](docs/constraints.md).

## What you need

- An Arduino Mega 2560 and the M1Shield, with one of the displays below.
- The cable from the shield to the 40-pin expansion connector of the Model I's main unit.
  Not the outward connector (`J3`) of an Expansion Interface: on a Rev D interface the bus
  cannot be taken from there ([docs/constraints.md](docs/constraints.md), section 23).
- For the cassette features, the Model I's cassette cable to the shield.
- A USB cable to the Mega. It powers the harness and carries the serial log (115200 baud).

| Display | Size | Build option |
| --- | --- | --- |
| ST7796 (default) | 480 x 320 | `HARNESS_DISPLAY_ST7796` |
| HX8357 | 320 x 480, upright | `HARNESS_DISPLAY_HX8357` |
| ILI9341 | 320 x 240 | `HARNESS_DISPLAY_ILI9341` |
| ST7789 | 320 x 240, 240 x 240, 320 x 170 | `HARNESS_DISPLAY_ST7789_320x240`, `..._240x240`, `..._320x170` |
| ST7735 | 160 x 128 | `HARNESS_DISPLAY_ST7735` |
| SSD1306, SH1106 (monochrome) | 128 x 64 | `HARNESS_DISPLAY_SSD1306`, `HARNESS_DISPLAY_SH1106` |

Every one of these is compiled on each change. That shows that an option builds, not what
it looks like on glass: the screens take their sizes from the width and height the display
reports. The ST7735 is turned to landscape and reported as 160 x 128.

## Installing

### A release file

Each release has one `.hex` file per display, named
`M1TestHarness-v<version>-<display>.hex` - `M1TestHarness-v1.8.0-ST7796.hex`, say - where
`<display>` is the build option of the table above without `HARNESS_DISPLAY_`; none has been
published yet. A 128x64 OLED module of 0.96 in is usually an SSD1306, one of 1.3 in an
SH1106. The `.elf` file beside each is for maintainers (the simulated bench, decoding an
address); write the `.hex` to the Mega, with the Model I switched off or the cable
unplugged. A file for another colour display does not show an error: the screen stays white
or garbled, and the serial log's `Boot: display` line names the display it is for.

The image drives the Model I's bus, so check a file before you write it: in the folder you
downloaded it to, `sha256sum --ignore-missing -c SHA256SUMS` (the release's list of
checksums) has to say `OK` for it, and the GitHub CLI's `gh attestation verify <file> --repo
RetroStack/TRS-80-Model-I-Test-Harness --signer-workflow
RetroStack/TRS-80-Model-I-Test-Harness/.github/workflows/release.yml` shows that this
repository's release workflow built it. The release notes give the command with the tag.

avrdude writes the file. It comes with the board package "Arduino AVR Boards" of the Arduino
IDE (or `arduino-cli core install arduino:avr`) and is not on the PATH: it is in
`packages/arduino/tools/avrdude/<its version>/` of the Arduino data folder -
`~/Library/Arduino15` on macOS, `~/.arduino15` on Linux, `%LOCALAPPDATA%\Arduino15` on
Windows - and needs the configuration file beside it. In that folder:

```sh
bin/avrdude -C etc/avrdude.conf -p atmega2560 -c wiring -P <port> -b 115200 -D -U flash:w:<file>.hex:i
```

`<port>` is the Mega's serial port, which the IDE's Tools > Port names: `/dev/cu.usbmodem...`
on macOS, `/dev/ttyACM0` on Linux, `COM3` on Windows, for example; `<file>` the path of the
`.hex`. The release notes give the command for each system.

**Updating** is the same: write the new file over the old one. The settings and results the
harness keeps in the Mega's EEPROM stay; a version that stores them differently says
"Settings invalid." at its start, waits for a button and keeps its defaults
([user guide](docs/user-guide.md#start-up)). About shows the version that runs.

### Building with the Arduino IDE

1. Install the board package "Arduino AVR Boards" 1.8.8 and select "Arduino Mega or Mega
   2560".
2. Install with the Library Manager: Adafruit GFX Library 2.0.1, Adafruit BusIO 1.17.4,
   Adafruit ST7735 and ST7789 Library 1.12.0 and SD 1.3.0. Another display needs its own
   library as well; `M1TestHarness/config.h` lists them with their versions.
3. Put the [TRS-80 Model I Arduino Library](https://github.com/RetroStack/TRS-80-Model-I-Arduino-Library)
   into your Arduino `libraries` folder at its tag `2.2.1`, commit `7551221`: extract
   `https://github.com/RetroStack/TRS-80-Model-I-Arduino-Library/archive/refs/tags/2.2.1.zip`
   there, and remove any other copy of the library from that folder. The firmware is built
   and tested against that commit; the library's pin assignments have changed between commits.
4. Open `M1TestHarness/M1TestHarness.ino` and upload.

### Building with PlatformIO

```sh
pio run -e mega2560_ci -t upload   # the library is fetched at the pinned commit
pio run -e mega2560 -t upload      # the library is taken from ~/Documents/Arduino/libraries
```

`pio test -e native` runs the host tests, `sh scripts/check.sh` the project's rule checks.

### In Patchbay

`workbench/M1TestHarness.wbench` runs the firmware in Patchbay, a simulator, on a
Mega with the M1 Shield, the ST7789 320x240, the joystick and a 16K Model I. It builds from
the library checkout beside this repository, at whatever commit it is on;
[workbench/README.md](workbench/README.md) says where that has to be, how to build the
commit CI tests, and what Patchbay shows that a Model I would not.

### Build options

Every build has every feature. What is chosen is the display; `M1TestHarness/config.h` holds
it and the logo's time, each with its default. Change them there, or on the command line:

```sh
arduino-cli compile --fqbn arduino:avr:mega \
  --build-property "compiler.cpp.extra_flags=-DHARNESS_DISPLAY=HARNESS_DISPLAY_ILI9341" \
  M1TestHarness
```

| Option | Default | What it does |
| --- | --- | --- |
| `HARNESS_DISPLAY` | ST7796 | Which display the firmware drives |
| `HARNESS_BOOT_LOGO_MS` | 5000 | How long the logo is shown |

The shield's joystick, an optional module, is found at power-on and used where it is. The
board map is on the colour panels, not on the 128x64 ones. Before 1.7.0 there were options
for these: `HARNESS_EXPERIMENTAL` (the cassette tests and the crosstalk check),
`HARNESS_DEBUG` (the debug lines), `HARNESS_ENABLE_JOYSTICK` and `HARNESS_BOARD_MAP`. A
build that still sets one stops with an error that says what replaced it.

## Using it

Have the Model I switched on when the harness starts, and let it reach its prompt. After the
logo and a welcome screen the harness says what it finds on the cable - a Model I, one with
an Expansion Interface, an interface alone, nothing - then checks the bus - it asks you to
press RESET on the Model I - detects the DRAM size and the lower-case modification, and
opens the main menu. Each step moves on by itself or on a button; MENU on the welcome screen
goes straight to the menu. If the Model I was off, the bus check says so, and "Bus Check" in
the main menu runs it again.

MENU goes back; where it does something else the screen says so. A full page waits: any
button shows the rest, and does nothing else. In a menu UP and DOWN move and LEFT, RIGHT or
SELECT opens the row or changes its setting. On the other screens the bottom line says what
the buttons do there.

| Main menu | What is behind it |
| --- | --- |
| Board Rev | The main board's revision. It is set by hand; HW Detection says which revisions fit what it sees. A Japanese (TEC) board gets its own IC names |
| Target | What is on the cable: a Model I, one with an Expansion Interface, an interface alone, nothing. Proposed, and yours to change |
| Bus Check | Stuck data, address and control lines, lines that follow each other (experimental), the RESET button, the release of `TEST*` |
| HW Detection | DRAM size, lower-case modification, ROM set, character mode |
| Diagnosis | The parts ledger: which parts the tests so far have cleared, which are suspect, and the test to run next. On the colour panels the board map, every part coloured by its state, and its link to RetroStack's site as a QR code |
| DRAM | Memory size, viewer, the RAM test suite (19 passes of 12 algorithms) once or lap after lap, one algorithm on its own |
| ROM | Checksums and identification, viewer, a dump to the serial port |
| Cassette | The cassette tests (experimental), song player, motor relay |
| Video | A mirror of the Model I's screen, video RAM viewer and tests, character mode and generator, test screens |
| Keyboard | Every key, in the layout of the keyboard or of its matrix; the rows and columns no key was seen on, for the parts ledger |
| Advanced | An oscilloscope view of 36 bus lines, with the Signal Generator in its soft-key bar; the Signal Generator: fixed, counting and walking patterns, and a walk over every line |
| Exp Interface | The Expansion Interface's clock, its interrupt line, its RAM and an RS-232 card, with a Model I or without; with your consent its floppy controller, drive select, motor timer and printer port (EI Writes) |
| About | Version and build; RIGHT sends a report to the serial port |
| Shield Test | The harness's own buttons and LED |
| Help | A QR code to the user guide, and what the LED's colours mean |

A result is PASS, FAIL or INCONCLUSIVE. INCONCLUSIVE means the test could not tell either
way: it is not a pass. The LED says the same: blue
while a test works or the bus is held, yellow when you are asked to do something or a result
is inconclusive, green for pass, red for fail.

**The serial port is the record.** At 115200 baud every test writes its start and one
`RESULT` line, the RAM tests a line per pass and per IC with errors:

```text
[INFO] DRAM: START range=4000-7FFF tested=FF passes=19 board=Rev G soak=No
[ERR ] DRAM: March C- errors=12 first=4A31 exp=FF bits=08
[ERR ] DRAM: RESULT FAIL errors=12 first=4A31 exp=FF bits=08 failedPasses=1 ms=184220
```

## Reporting a problem

Connect a serial terminal (115200 baud) before the harness starts and keep it open: opening
the port normally restarts the Mega, and the results come back only once Diagnosis has
offered them and you pressed RIGHT (1.8.0). Then open About and
press RIGHT: the lines between `Report: BEGIN` and `Report: END` say what the unit is and
what its tests said. Without a computer, photograph the result screen before you leave it,
the main menu with its marks and Target, About, and Diagnosis page by page. The
[bug report form](https://github.com/RetroStack/TRS-80-Model-I-Test-Harness/issues/new/choose)
takes either - the report pasted, or the photos attached - and the log of the run: save it
to a file, as [Capturing the serial log](docs/user-guide.md#capturing-the-serial-log) says,
and attach it with the photos. It also asks what turned out to be faulty, if you found it. A
defect that can damage hardware goes through [SECURITY.md](SECURITY.md) instead.

## Documentation

| | |
| --- | --- |
| [docs/user-guide.md](docs/user-guide.md) | Every screen: what it does, what it does to the Model I, how to read its results |
| [docs/troubleshooting.md](docs/troubleshooting.md) | What you see, what it most likely means, what to do |
| [docs/constraints.md](docs/constraints.md) | What the hardware and the toolchain do not forgive. Binding for every change |
| [docs/reference/parts-coverage.md](docs/reference/parts-coverage.md) | Part by part: which faults the tests see, which they cannot, and which parts no test tells apart |
| [docs/simulated-bench.md](docs/simulated-bench.md) | The firmware image run against models of the boards: what that shows and what it cannot |
| [test/README.md](test/README.md) | The host tests, the board models and the fault dictionary: how to run them and what they cannot see |
| [docs/conventions.md](docs/conventions.md) | The wording of screens and log lines, the code conventions |
| [docs/README.md](docs/README.md) | The design documents: where the harness is going |
| [CONTRIBUTING.md](CONTRIBUTING.md) | The two build paths and what a change needs |
| [CHANGELOG.md](CHANGELOG.md), [TODO.md](TODO.md) | What changed; what is unfinished |

## Licence and support

The source is released under the [MIT License](LICENSE). The firmware images of a release
link the SD library, which is under the GPL-3.0, and are distributed under its terms;
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists everything they contain. The harness,
the shield and the library are RetroStack projects; you can support the work on
[Patreon](https://www.patreon.com/RetroStack).
