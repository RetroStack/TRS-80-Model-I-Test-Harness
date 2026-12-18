# The Patchbay bench

`M1TestHarness.wbench` opens the harness in Patchbay (Arduino Workbench 0.3.0 and newer, as
it was called before 1.0.0), a simulator that runs the firmware image in simavr with the M1
Shield and an emulated Model I: a Mega with the shield, the ST7789 320x240 display on `J4`,
the joystick on `J6`, an SD card module on `J3`, and a 16K Model I, revision E, on the edge
connector (`J1`) and the cassette cable (`J2`).

It is a way to look at the screens and walk the menus without the hardware. It is not the
simulated bench of [docs/simulated-bench.md](../docs/simulated-bench.md), which judges the
firmware against the board models; see what it cannot show, below.

## Where things have to be

The bench builds `../M1TestHarness` with the TRS-80 Model I library checkout at
`../../../Arduino_M1_Library`, seen from this folder:

```text
<folder>/Arduino_M1_Library                        the library's git checkout
<folder>/Test_Harness/TRS-80-Model-I-Test-Harness  this repository
```

Elsewhere, change `libraries` in `[firmware]` and in `[workspace]` to where the checkout is.
A library the bench names that is not there is left out, and arduino-cli then takes the copy
in your Arduino `libraries` folder, which may be another commit. The display, BusIO and SD
libraries come from that folder as for the Arduino IDE build ([README.md](../README.md),
"Building with the Arduino IDE"). The Model I needs its ROM images: Patchbay's Settings,
Folders, Model I ROMs.

Patchbay builds whatever commit the library's checkout is on and does not say which: it
passes neither id, so the boot log reads
`Boot: build dev (Arduino), library <version> unknown`, and a version can be shared by two
commits. CI builds and tests against the commit `platformio.ini` pins, `7551221` (2.2.1,
[README.md](../README.md)), and the library's pin map has changed between commits. From
this folder, the first line says which commit Patchbay builds; the second puts the pinned
commit in a worktree beside the checkout, which `libraries` can then name, for the build CI
tested:

```sh
git -C ../../../Arduino_M1_Library rev-parse --short HEAD
git -C ../../../Arduino_M1_Library worktree add ../Arduino_M1_Library-7551221 7551221
```

## Opening it

Name this repository's folder in Patchbay's Settings, on its Examples page, and its Welcome
window offers the bench under Examples; or **Open...** this file there, or:

```sh
patchbay gui --bench workbench/M1TestHarness.wbench
```

The window builds the sketch into `workbench/.build`, which git ignores, and loads it.

## The build

The bench builds for the ST7789 320x240, with the joystick fitted; the firmware finds it at
power-on, as it would on a shield:

```text
compiler.cpp.extra_flags=-DHARNESS_DISPLAY=HARNESS_DISPLAY_ST7789_320x240
```

That is not the default display (`M1TestHarness/config.h`: the ST7796), but it is one a
release publishes an image for. The window passes these properties to arduino-cli. **An agent's `pb_build` does not**: it passes only the `props` of its own call,
so give it the same line there:

```json
{"tool": "pb_build", "props": ["compiler.cpp.extra_flags=-DHARNESS_DISPLAY=HARNESS_DISPLAY_ST7789_320x240"]}
```

## What Patchbay shows that a Model I would not

- **Bus Check ends FAIL.** With `TEST*` held, Patchbay's Model I reads the data lines,
  several address lines and the six strobes as stuck high, and Target hears nothing move on
  `RAS*` and `RD*`. That was recorded with firmware 1.3.0 (3 December 2026), on the library
  checkout of that day and on library 1.4.0 alike. It is how
  Patchbay models the bus under `TEST*`, not a fault of the harness or of the library: the
  simulated bench and a real machine are the reference for the bus checks. Any button after
  the result leads to the main menu.
- The menus, the screens, the joystick, About and its report, and the oscilloscope can be
  walked.

And one thing a Model I does as well: Patchbay reports all 128 DRAM rows of the Model I
going 2 ms without a refresh during the Bus Check. The bus check holds `TEST*` without
refresh on purpose, and the Model I's memory decays then on a real machine too
([constraints.md](../docs/constraints.md), section 5).

## The card

`card/` is the SD card's folder. The harness does not use the card. Only `README.TXT` is
kept in git; whatever else lands there is ignored, a Finder `.DS_Store` included.

## Saving

The file is in the form Patchbay writes, so a Save in the window changes nothing until
something on the bench is changed. A Save does not keep comments: what would be a comment
is here.
