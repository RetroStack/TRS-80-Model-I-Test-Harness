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
  built against one pinned commit of it (`platformio.ini`).

## Set-up

PlatformIO and clang-format at the versions CI pins, with the hash of every file
(`.github/requirements-ci.txt`), in a virtual environment of their own:

```sh
python3 -m venv .venv && .venv/bin/pip install --require-hashes -r .github/requirements-ci.txt
. .venv/bin/activate            # pio and clang-format first on the PATH
```

## Two build paths

The same sources are built in two ways, and both have to work:

- **Arduino IDE**: one translation unit. Every `.cpp` under `M1TestHarness/screens/` is
  included from `M1TestHarness/arduino_ide_includes.h`. A new screen source has to be added
  there.
- **PlatformIO**: every file on its own, with warnings as errors. A missing `#include` can
  pass the Arduino build and fail this one.

```sh
pio run -e mega2560_ci          # PlatformIO, against the pinned library
pio test -e native              # host tests
pio test -e native_asan         # the same with the address and undefined-behaviour sanitizers
sh scripts/check.sh             # the project rules, each explained in the script
FIRMWARE_HEX=.pio/build/mega2560_ci/firmware.hex sh sim/run.sh short   # the simulated bench
FIRMWARE_HEX=.pio/build/mega2560_ci/firmware.hex sh sim/selftest.sh    # (docs/simulated-bench.md)
pio check -e mega2560_ci        # cppcheck, as the weekly job reports it
```

The bench runs the image `FIRMWARE_HEX` names: the one just built. Without it, it takes
PlatformIO's newest, and its first line says which.

## What CI runs

Each check, the command that runs it here, and what it needs. A rule of `check.sh` that
cannot run here says `skip:` with the reason: it did not run, and says nothing either way.
`CHECK_REQUIRE` names the rules that must not be skipped in a run, by these words: `library`
(6), `format` (7, 23), `boards` (10), `versions` (15) and `boardmap` (22). CI requires the
formatting rule (`CHECK_REQUIRE=format`), so there a skip of it fails. The last line counts
the rules that passed, were skipped and failed, and names the last two:
`38 ok, 2 skipped (10, 22), 1 failed (17).`

| Check | Here | Needs | Variable |
| --- | --- | --- | --- |
| Project rules | `sh scripts/check.sh` | clang-format 19.1.7 for rules 7, 10, 22 and 23; a checkout of the hardware reference for rule 10 and the KiCad projects for rule 22 ([below](#checkouts-outside-this-repository)); the local Arduino libraries folder for rules 6 and 15 | `CLANG_FORMAT`, `TRS80_M1_INFO`, `TRS80_KICAD`, `CHECK_REQUIRE` |
| PlatformIO build, the packages it resolved, budgets and size report | `pio run -e mega2560_ci`, `pio pkg list -e mega2560_ci`, then `sh scripts/size_check.sh <avr-size> <elf>` and `sh scripts/size_report.sh <avr-size> <elf>` | - | - |
| Host tests, plain and with sanitizers | `pio test -e native`, `pio test -e native_asan` | - | - |
| Arduino IDE build of the nine displays, each with no warning in the sketch's files; the release's images are built the same way | `arduino-cli compile --fqbn arduino:avr:mega M1TestHarness`, the display chosen in `config.h`; CI's command, with its warnings and ids, is `scripts/arduino_compile.sh`. The displays are those `config.h` can build: rule 21 holds build.yml's matrix, release.yml's loop and its notes' table of files, and README's table to them | arduino-cli with the core and libraries of `.github/actions/arduino-setup` | - |
| Simulated bench, short set, on both images; its own test | `FIRMWARE_HEX=<image> sh sim/run.sh short`, `sh sim/selftest.sh` | simavr, which `sim/run.sh` builds the first time; a Level II ROM for two scenarios, skipped without it | `FIRMWARE_HEX`, `TRS80_M1_ROM` |
| Simulated bench, the oled set, on the SSD1306 and SH1106 images of the Arduino IDE build | `HARNESS_DISPLAY=<display> FIRMWARE_HEX=<image> sh sim/run.sh oled`, the ELF beside the image | as the bench | `HARNESS_DISPLAY`, `FIRMWARE_HEX` |
| Weekly: the long set, cppcheck as a report, and the host tests on macOS, built with clang | `FIRMWARE_HEX=.pio/build/mega2560_ci/firmware.hex sh sim/run.sh long`, `pio check -e mega2560_ci`, `pio test -e native` | as the bench | `FIRMWARE_HEX` |
| Weekly: the generated files against their sources - rules 10 and 22 with the reference and the KiCad boards, and the fault tables computed again | `CHECK_REQUIRE="format boards boardmap" sh scripts/check.sh`, `python3 -B scripts/diagnosis/gen_dictionary.py --full-check` | the hardware reference at the commit `docs/README.md` names and the KiCad boards at those `M1TestHarness/BoardMaps.h` names (public; the job clones them); clang-format 19.1.7; about an hour on 16 threads, some hours on CI's 4 | `TRS80_M1_INFO`, `TRS80_KICAD`, `CHECK_REQUIRE` |

### The rules of check.sh

Each rule is explained where it stands in `scripts/check.sh`; in short:

| Rule | What it holds |
| --- | --- |
| 1, 2 | Sources and documents are ASCII, with LF line endings |
| 3 | Every screen source is in `arduino_ide_includes.h`, and nothing else is |
| 4 | No home folder of a machine in a tracked file |
| 5 | Both build paths build the library commit `platformio.ini` pins, and the board models and panels name it |
| 6 | The library in the local Arduino libraries folder, if there is one, is a clean checkout of that commit |
| 7 | Sources are formatted by clang-format 19.1.7 |
| 8 | The firmware, the changelog, README and the user guide state one version |
| 9 | The workflows build the library at `platformio.ini`'s commit and write none of their own |
| 10 | The board models are what `gen_board.py` writes from the reference's netlists |
| 11 | The fault tables are as new as their sources |
| 12 | Edge connector pin 39 is only read, in `EdgePin39.h` |
| 13 | The Python tools pass their own tests |
| 14 | Refresh, raw bus holds and the relay's pins only where `docs/constraints.md` allows them |
| 15 | The other libraries in the local Arduino libraries folder are the versions CI installs |
| 16 | Every host test is listed in its program's `main()` |
| 17 | The bench's table of menus has the firmware's rows; rows, the oscilloscope bar's cells, titles and footers fit their limits |
| 18 | The console changes pages only through `setAutoClearPaging()` and `Paging::newPage()` |
| 19 | Generated files match `scripts/generated.sha256` |
| 20 | Log lines follow conventions 3.1 to 3.3; scenarios expect verdicts with their level and only lines the firmware can write |
| 21 | Every pin and every list of displays agrees wherever it is written |
| 22 | The board map is what `gen_board_map.py` writes from the KiCad boards |
| 23 | The packed texts are what `gen_texts.py` writes from the `TX()` texts |
| 24 | No identifier is named after a limits macro of C2x or POSIX |
| 25 | Every `ram used below` asks the figure `scripts/size_check.sh` budgets by, and every scenario says what it expects of the refresh |
| 26 | The firmware's texts use the words of conventions 2.1 and end no sentence in "!" |
| 27 | Under `screens/` a `#define` is a header's guard or is `#undef`'d in its file |
| 28 | Every header of the firmware is guarded by `<FILE_NAME>_H` |
| 29 | Ports A, C and F are written only where `M1TestHarness.ino` lets the bus go |
| 30 | `gen_dictionary.py`'s `SOURCES` are what the fault tables' tools include |
| 31 | The workflows pin every action to a commit, limit the token and paste no event text into a script |

### Checkouts outside this repository

Rules 10 and 22, and the generators of the board models and the board map, read RetroStack's
public repositories of the Model I's hardware, at the commits `docs/README.md` and
`M1TestHarness/BoardMaps.h` name (the weekly workflow clones the same). In a folder outside
this repository:

```sh
git clone --filter=blob:none https://github.com/RetroStack/TRS-80-Model-I-Info TRS80_M1_Info
git -C TRS80_M1_Info checkout -q bb8a80c
mkdir TRS80_Model_1
git clone --filter=blob:none https://github.com/RetroStack/TRS-80-Model-I-G-E1 TRS80_Model_1/M1_G
git -C TRS80_Model_1/M1_G checkout -q 9b7a6ad
git clone --filter=blob:none https://github.com/RetroStack/TRS-80-Model-I-Keyboard-ALPS TRS80_Model_1/Keyboard_ALPS
git -C TRS80_Model_1/Keyboard_ALPS checkout -q 7875a89
git clone --filter=blob:none https://github.com/RetroStack/TRS-80-Model-I-Expansion-Interface-Rev-D TRS80_Model_1/Expansion_Interface_D
git -C TRS80_Model_1/Expansion_Interface_D checkout -q 733c834
export TRS80_M1_INFO="$PWD/TRS80_M1_Info" TRS80_KICAD="$PWD/TRS80_Model_1"
```

The KiCad projects keep the folder names the generator looks for: `M1_G`, `Keyboard_ALPS`
and `Expansion_Interface_D` (some 420 MB together). With both variables set, `sh scripts/check.sh` runs rules 10
and 22 instead of skipping them. RetroStack's emulator, which `scripts/emu_facts.py` asks,
is <https://github.com/RetroStack/TRS-80-Model-I-Emulator> (`test/README.md`).

## Generated files

Never edit these: change their generator, or what they are computed from, and run it.
`scripts/check.sh` compares each with the sha256 in `scripts/generated.sha256` (rule 19),
the dictionaries with a hash of their sources (rule 11), and the packed texts with what
the generator writes now (rule 23). A file that differs is named with the generator to run
and every step after it.

| Files | Generator | Needs |
| --- | --- | --- |
| `test/support/boardsim/boards/Board*.h` | `python3 -B scripts/boardsim/gen_board.py` | `TRS80_M1_INFO` ([above](#checkouts-outside-this-repository)), clang-format |
| `M1TestHarness/dictionaries/Dictionary*.h`, `docs/reference/parts-coverage.md` | `python3 -B scripts/diagnosis/gen_dictionary.py` | clang-format; about an hour on all cores |
| `M1TestHarness/BoardMaps.h` | `python3 -B scripts/boardmap/gen_board_map.py` | `TRS80_KICAD` (the folder of RetroStack's KiCad projects of the Model I, [above](#checkouts-outside-this-repository)), clang-format; rule 22 |
| `test/test_qr_code/vectors.h` | `scripts/qr/make_vectors.py`, run with a Python that has qrcodegen 1.8.0 and qrcode 8.2 (its docstring) | clang-format |
| `M1TestHarness/PackedTexts.h`, `PackedTexts.cpp`, `test/test_packed_text/texts.h` | `python3 -B scripts/texts/gen_texts.py`, after adding, rewording or removing a `TX("...")` text | clang-format; rule 23 |
| `scripts/generated.sha256` | `python3 -B scripts/generated_manifest.py --write` | after any of the above but the packed texts |

## What a change needs

- Logic that can run on the development machine has a host test under `test/`, written
  before the fix. Tests check what the code is for, not that it runs.
- A change that must not change what the harness does keeps, on the scenarios its code runs
  in, every line of the cable and the serial log the same: `sh sim/run.sh -T <folder>` on the
  image before it and on the one after, then `python3 -B scripts/trace/compare.py --lines`
  and `python3 -B scripts/log_normalise.py` on the two folders (`docs/simulated-bench.md`,
  "Two images compared").
- Strings stay in flash (`F()`, `PROGMEM`); sources are ASCII. A text a console prints, or
  a log line or a buffer is formatted from (`formatText()`), is written `TX("...")` where
  the readers take one - `printText`, `printLine`, `printWrapped` and the others of
  `Texts.h` - and is stored packed, at about half its length and once however often it is
  written (`M1TestHarness/PackedText.h`). Run `scripts/texts/gen_texts.py` after adding or
  rewording one: until then it does not compile. An argument for `%S`, and a text the
  library reads itself - a title, a menu row, a footer - stay `F()`. Every text uses the
  words of `docs/conventions.md` section 2.1, and no sentence ends in "!":
  `scripts/check.sh` rule 26 (`scripts/check_texts.py`) names a text that does not, as
  rule 20 (`scripts/check_log.py`) names a log line against section 3.
- The 8 KB of SRAM are shared by static data, heap and stack. A commit that adds static
  RAM says how much in its message. `scripts/size_report.sh <avr-size> <new.elf> <old.elf>`
  says which symbols grew, and lists every one the start-up copies into RAM; a new
  polymorphic class costs its table of virtual functions, about 62 B for a screen, a
  `switch` that only maps values becomes a table in RAM, and so does a table of constants
  without `PROGMEM`.
- An entry in [CHANGELOG.md](CHANGELOG.md) for anything a user of the firmware can notice.
- A change to a source of the fault dictionary - the `SOURCES` listed in
  `scripts/diagnosis/gen_dictionary.py`, a comment included - means computing the tables again:
  about an hour on all cores, with clang-format 19.1.7 (`test/README.md`). A
  header that one of them comes to include joins the list: `scripts/check.sh` rule 30 names
  each file the dictionary's tools include and the list does not.
- A new or changed test of the Model I says in its pull request what it was tried on: the
  board revision, with or without an Expansion Interface, or "not tried on hardware".

## Updating a pin

Every tool and library is pinned to an exact version, and each pin is written in more than
one place. Change them together; `scripts/check.sh` fails where they differ.

| Pin | Where | Then |
| --- | --- | --- |
| The TRS-80 Model I library's commit | `[env:mega2560_ci]` in `platformio.ini`, where the workflows' Arduino set-up reads it (rule 9); `test/support/boardsim/SimBus.h`, `test/support/Panels.h` (rule 5); with the library's version in `THIRD_PARTY_NOTICES.md`, and its short form in `README.md` and `docs/README.md` (rule 21) | The commit has to be on the library's GitHub repository before a harness commit that pins it is pushed: CI and every build elsewhere fetch it from there. Keep your local checkout on it. The pin map may have moved: the build refuses wrong masks (`static_assert`s against `sim/PinMap.h`); run the whole bench, the refresh check with it. The chrome may have moved: compare `Panels.h` with the lines of the library it names, and run the host tests |
| Arduino AVR core, the libraries, arduino-cli | `.github/actions/arduino-setup/action.yml`; the libraries also in `platformio.ini`, the display drivers in `M1TestHarness/config.h`, both in `README.md`, the core in `README.md`, and all of them in `THIRD_PARTY_NOTICES.md` (rules 15, 21). PlatformIO's `framework-arduino-avr` in `platformio.ini` is the same core: its comment names the core's version (rule 21). The release asks arduino-cli for its version and the core's | Both build paths, the nine displays, the short bench set on both images |
| PlatformIO, and the Python packages it needs | `.github/requirements-ci.in`, compiled with their hashes into `requirements-ci.txt` by the command at its top (uv), for the Python version of `.github/actions/python-setup`, which installs them for every job (rule 21) | Both PlatformIO jobs |
| simavr | `SIMAVR_COMMIT` in `sim/build_simavr.sh`; its tag in the comment beside it and in `docs/simulated-bench.md` (rule 21). The version the simulator states comes from the checkout | The whole bench and its self-test |
| clang-format | `scripts/check.sh` (rule 7) and `.github/requirements-ci.in`, compiled as above; the generators `gen_board.py`, `gen_board_map.py`, `gen_texts.py`, `make_vectors.py` and `gen_dictionary.py` read the pin through `scripts/clang_format_tool.py`; the version `make_vectors.py`'s docstring and the documents name - this page, `docs/conventions.md`, `test/README.md`, `.github/copilot-instructions.md` (rule 21) | `scripts/check.sh`, and every generator's output written again: a new version can format differently, the fault tables too. Dependabot does not propose it (an `ignore` in `.github/dependabot.yml`): moving it is that decision, not an update |
| The actions | by commit SHA, with the version in a comment, in the workflows and in `.github/actions/` (rule 31, which also wants each workflow's `permissions:` block at the top, `persist-credentials: false` on every checkout, no `pull_request_target` or `workflow_run`, and no event text, branch name or input pasted into a `run:` script: through `env:`) | Dependabot proposes updates monthly, of the Python packages too, each version seven days after its release at the earliest (`cooldown` in `.github/dependabot.yml`); read what changed before merging |

## Releases

The version is in `M1TestHarness/globals.cpp`, and is stated by the top entry of
`CHANGELOG.md`, the status line of `README.md` and `docs/user-guide.md` too: `scripts/version.sh`
compares the four, `scripts/check.sh` fails when they differ (rule 8), and the release
workflow when the tag is another. Pushing the tag `v<version>` - on `main` - runs
the build workflow, builds the firmware for every display option, runs the bench on the ST7796
image and publishes a GitHub release: the `.hex` files and their `.elf` files, `SHA256SUMS`,
the notices and licence texts (`LICENSES/` holds the LGPL-2.1's), a source archive whose
`SOURCE.txt` builds the images - the workflow builds ST7796 from it, unpacked into an empty
folder, and compares the image with the one it publishes - and the provenance of the images,
the archive and `SHA256SUMS`, which anyone can check - for 1.8.0's ST7796 image, say:

```sh
gh attestation verify M1TestHarness-v1.8.0-ST7796.hex --repo RetroStack/TRS-80-Model-I-Test-Harness \
  --signer-workflow RetroStack/TRS-80-Model-I-Test-Harness/.github/workflows/release.yml \
  --source-ref refs/tags/v1.8.0
```

Publishing waits for the `release` environment's reviewer, then checks that the tag is still
on the commit that was built. Three settings of the repository protect a release; an admin
sets them before the first tag (TODO.md, "Repository set-up"):

- **The environment `release`** (Settings, Environments): a required reviewer, who approves
  each publishing, and "Deployment branches and tags" limited to the tags `v*.*.*`. An
  environment that does not exist is created on its first use, without either.
- **Rulesets on the tags `refs/tags/v*`** (Settings, Rules, Rulesets, target tags): one
  restricts creations, with the maintainer and admin roles allowed to bypass it; a second
  restricts updates and deletions, with no bypass - a bypass covers every rule of its
  ruleset, so moving or deleting a release tag needs its own.
- **Immutable releases** (Settings, General, Releases): once published, a release's files
  and its tag cannot be changed.

What they are set to, with the GitHub CLI:

```sh
repo=repos/RetroStack/TRS-80-Model-I-Test-Harness
gh api "$repo/environments/release" --jq '.protection_rules, .deployment_branch_policy'
gh api "$repo/environments/release/deployment-branch-policies" --jq '.branch_policies[] | {name, type}'
gh api "$repo/rulesets" --jq '.[] | select(.target == "tag") | {id, name, enforcement}'
gh api "$repo/rulesets/<id>" --jq '{conditions, rules: [.rules[].type], bypass_actors}'
gh api "$repo/immutable-releases"
```

Before the first tag, run the release workflow by hand (Actions, Release, Run workflow): a dry
run does everything but publish and keeps the files as the artefact `release-files`.

## Licence

By contributing you agree that your contribution is released under the
[MIT License](LICENSE) of this project.
