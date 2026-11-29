# Contributing

Thank you for helping with the TRS-80 Model I Test Harness. This page is the short
version; the documents it points to are the rules.

## Before you change code

- **[docs/constraints.md](docs/constraints.md) is binding.** It lists what the hardware
  does not forgive: when DRAM is refreshed and when not, which addresses must never be
  written, which pins must never both be outputs. Read it first.
- **[docs/conventions.md](docs/conventions.md)** has the wording of screens and log lines,
  the footer hints, and the code conventions.
- The library, `TRS-80-Model-I-Arduino-Library`, is a separate repository. This firmware is
  built against one pinned commit of it (`platformio.ini`, `.github/workflows/build.yml`).

## Two build paths

The same sources are built in two ways, and both have to work:

- **Arduino IDE**: one translation unit. Every `.cpp` under `M1TestHarness/screens/` is
  included from `M1TestHarness/arduino_ide_includes.h`. A new screen source has to be added
  there.
- **PlatformIO**: every file on its own, with warnings as errors. A missing `#include` can
  pass the Arduino build and fail this one.

```sh
pio run -e mega2560_ci          # PlatformIO, against the pinned library
pio run -e mega2560_ci_options  # the same with every build option on
pio test -e native              # host tests
sh scripts/check.sh             # project rules: ASCII, line endings, registration, format
```

## What a change needs

- Logic that can run on the development machine has a host test under `test/`, written
  before the fix. Tests check what the code is for, not that it runs.
- Strings stay in flash (`F()`, `PROGMEM`); sources are ASCII.
- The 8 KB of SRAM are shared by static data, heap and stack. A commit that adds static
  RAM says how much in its message.
- An entry in [CHANGELOG.md](CHANGELOG.md) for anything a user of the firmware can notice.
- A change to a source of the fault dictionary - the `SOURCES` listed in
  `scripts/diagnosis/gen_dictionary.py`, a comment included - means computing the tables again:
  about an hour, with the hardware reference and clang-format 19.1.7 (`test/README.md`).
- A new or changed test of the Model I says in its pull request what it was tried on: the
  board revision, with or without an Expansion Interface, or "not tried on hardware".

## Releases

The version is in `M1TestHarness/globals.cpp` and heads the top entry of `CHANGELOG.md`;
`scripts/check.sh` fails when the two differ. Pushing the tag `v<version>` builds the
firmware for every display option and attaches the `.hex` files to a GitHub release.

## Licence

By contributing you agree that your contribution is released under the
[MIT License](LICENSE) of this project.
