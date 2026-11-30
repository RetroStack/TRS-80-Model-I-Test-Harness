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
  RAM says how much in its message. `scripts/size_report.sh <avr-size> <new.elf> <old.elf>`
  says which symbols grew; a new polymorphic class costs its table of virtual functions,
  about 54 B, and a `switch` that only maps values becomes a table in RAM.
- An entry in [CHANGELOG.md](CHANGELOG.md) for anything a user of the firmware can notice.
- A change to a source of the fault dictionary - the `SOURCES` listed in
  `scripts/diagnosis/gen_dictionary.py`, a comment included - means computing the tables again:
  about an hour, with the hardware reference and clang-format 19.1.7 (`test/README.md`).
- A new or changed test of the Model I says in its pull request what it was tried on: the
  board revision, with or without an Expansion Interface, or "not tried on hardware".

## Updating a pin

Every tool and library is pinned to an exact version, and each pin is written in more than
one place. Change them together; `scripts/check.sh` fails where they differ.

| Pin | Where | Then |
| --- | --- | --- |
| The TRS-80 Model I library's commit | `M1_LIBRARY_REF` in `.github/workflows/build.yml` and `release.yml`, `[env:mega2560_ci]` in `platformio.ini`, `test/support/boardsim/SimBus.h` (rules 5, 9) | Keep your local checkout on it. The pin map may have moved: the build refuses wrong masks (`static_assert`s against `sim/PinMap.h`); run the whole bench, the refresh check with it |
| Arduino AVR core, the libraries, arduino-cli | `.github/actions/arduino-setup/action.yml`; the libraries also in `platformio.ini`, the display drivers in `M1TestHarness/config.h`, both in `README.md` (rules 15, 21) | Both build paths, the nine displays, the short bench set on both images |
| PlatformIO, and the Python packages it needs | `.github/requirements-ci.in`, compiled with their hashes into `requirements-ci.txt` by the command at its top (uv) (rule 21) | Both PlatformIO jobs |
| simavr | `SIMAVR_COMMIT` in `sim/build_simavr.sh` | The whole bench and its self-test |
| clang-format | `scripts/check.sh` (rule 7) and `.github/requirements-ci.in`, compiled as above (rule 21) | `scripts/check.sh`; a new version can format differently |
| The actions | by commit SHA in the workflows and in `.github/actions/arduino-setup/` | Dependabot proposes updates monthly; read what changed before merging |

## Releases

The version is in `M1TestHarness/globals.cpp` and heads the top entry of `CHANGELOG.md`;
`scripts/check.sh` fails when the two differ. Pushing the tag `v<version>` - on `main` - runs
the build workflow, builds the firmware for every display option, runs the bench on the ST7796
image and publishes a GitHub release: the `.hex` files, `SHA256SUMS`, the notices, a source
archive and the provenance of each file (`gh attestation verify <file> --repo <owner>/<repo>`).
Publishing waits for the `release` environment, whose protection rules are set in the
repository's settings.

Before the first tag, run the release workflow by hand (Actions, Release, Run workflow): a dry
run does everything but publish and keeps the files as the artefact `release-files`.

## Licence

By contributing you agree that your contribution is released under the
[MIT License](LICENSE) of this project.
