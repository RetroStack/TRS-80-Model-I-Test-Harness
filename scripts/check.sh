#!/bin/sh
# Project rule checks. Run from anywhere: sh scripts/check.sh
#
# These are rules that no compiler enforces and that have each been broken
# before. CI runs this script; run it locally before committing.
set -u

cd "$(dirname "$0")/.." || exit 2

failures=0
fail() {
  echo "FAIL: $1"
  failures=$((failures + 1))
}
pass() {
  echo "ok:   $1"
}

# 1. Sources are ASCII only.
#    The displays' fonts and the serial log are ASCII; a pasted dash or quote
#    renders as garbage on the device.
non_ascii="$(git ls-files 'M1TestHarness/*' 'src/*' 'test/*' 'scripts/*' 'sim/*' |
  while IFS= read -r file; do
    if LC_ALL=C grep -n '[^[:print:][:space:]]' "$file" >/dev/null 2>&1; then
      LC_ALL=C grep -n '[^[:print:][:space:]]' "$file" | head -n 3 | sed "s|^|$file:|"
    fi
  done)"
if [ -n "$non_ascii" ]; then
  fail "non-ASCII characters in source files:"
  echo "$non_ascii" | sed 's/^/        /'
else
  pass "source files are ASCII only"
fi

# 2. Line endings are LF.
#    .gitattributes normalises new files; this catches a file committed with
#    CRLF before that, or with the attribute overridden.
crlf="$(git ls-files --eol | awk '$1 ~ /crlf|mixed/ { print $NF }')"
if [ -n "$crlf" ]; then
  fail "tracked files with CRLF line endings (run: git add --renormalize <file>):"
  echo "$crlf" | sed 's/^/        /'
else
  pass "tracked files use LF line endings"
fi

# 3. Every screen .cpp is registered for the Arduino IDE build, and only those.
#    The IDE compiles the sketch as one translation unit and only sees the
#    screens/ sources that arduino_ide_includes.h pulls in. A missing entry
#    builds with PlatformIO and fails to link in the IDE. Sources next to the
#    .ino are compiled by the IDE on their own and must NOT be listed, or
#    they are defined twice.
includes="M1TestHarness/arduino_ide_includes.h"
registered="$(sed -n 's|^#include "\./\(.*\.cpp\)".*|\1|p' "$includes" | sort)"
on_disk="$(git ls-files 'M1TestHarness/screens/*.cpp' | sed 's|^M1TestHarness/||' | sort)"
missing="$(printf '%s\n' "$on_disk" | grep -vxF -e "$registered" 2>/dev/null)"
if [ -z "$registered" ]; then missing="$on_disk"; fi
stale="$(printf '%s\n' "$registered" | grep -vxF -e "$on_disk" 2>/dev/null)"
if [ -n "$missing" ]; then
  fail "screen sources not listed in $includes (Arduino IDE build would not link):"
  echo "$missing" | sed 's/^/        /'
elif [ -n "$stale" ]; then
  fail "$includes lists files that are not screen sources in the repository:"
  echo "$stale" | sed 's/^/        /'
else
  pass "all $(printf '%s\n' "$on_disk" | grep -c .) screen sources are registered for the Arduino IDE build"
fi

# 4. No machine-specific paths in tracked files.
home_paths="$(git grep -n -I -E '/Users/[A-Za-z]|/home/[a-z]|[A-Z]:\\\\Users' -- . ':!scripts/check.sh' 2>/dev/null)"
if [ -n "$home_paths" ]; then
  fail "machine-specific home paths in tracked files:"
  echo "$home_paths" | head -n 10 | sed 's/^/        /'
else
  pass "no machine-specific home paths in tracked files"
fi

# 5. Both build paths pin the same commit of the TRS-80 Model I library.
#    The library's pin map has changed between commits with the same version
#    number, so the two paths must not drift apart.
pio_ref="$(sed -n 's|.*TRS-80-Model-I-Arduino-Library\.git#\([0-9a-f]\{40\}\).*|\1|p' platformio.ini | head -n 1)"
ci_ref="$(sed -n 's|^ *M1_LIBRARY_REF: *\([0-9a-f]\{40\}\).*|\1|p' .github/workflows/build.yml | head -n 1)"
if [ -z "$pio_ref" ] || [ -z "$ci_ref" ]; then
  fail "could not find the pinned library commit in platformio.ini and .github/workflows/build.yml"
elif [ "$pio_ref" != "$ci_ref" ]; then
  fail "library pin differs: platformio.ini has $pio_ref, build.yml has $ci_ref"
else
  pass "both build paths pin library commit $(printf '%s' "$pio_ref" | cut -c1-7)"
fi

# 6. Local builds compile the library from the Arduino libraries folder. If a
#    checkout exists there, it must be on the pinned commit; otherwise the
#    local image is not the one CI builds. Skipped where there is no checkout.
local_lib="${M1_LIBRARY_DIR:-$HOME/Documents/Arduino/libraries/TRS-80-Model-I-Arduino-Library}"
if [ -n "$pio_ref" ] && git -C "$local_lib" rev-parse HEAD >/dev/null 2>&1; then
  local_ref="$(git -C "$local_lib" rev-parse HEAD)"
  if [ "$local_ref" != "$pio_ref" ]; then
    fail "local library checkout is on $(printf '%s' "$local_ref" | cut -c1-7), the firmware is pinned to $(printf '%s' "$pio_ref" | cut -c1-7): $local_lib"
  else
    pass "local library checkout is on the pinned commit"
  fi
else
  echo "skip: no local library checkout to compare with the pin"
fi

# 7. Sources are formatted as .clang-format says.
#    Versions of clang-format differ in a few constructs, so one version is
#    the reference: the one CI installs. With another version, or none, the
#    check is skipped here and CI is the judge.
#      pip install clang-format==19.1.7
clang_format_version="19.1.7"
clang_format="${CLANG_FORMAT:-clang-format}"
if "$clang_format" --version 2>/dev/null | grep -q "version $clang_format_version"; then
  unformatted="$(git ls-files 'M1TestHarness/*.h' 'M1TestHarness/*.cpp' 'M1TestHarness/*.ino' \
    'test/*.h' 'test/*.cpp' 'sim/*.h' 'sim/*.cpp' |
    while IFS= read -r file; do
      "$clang_format" --dry-run --Werror "$file" >/dev/null 2>&1 || echo "$file"
    done)"
  if [ -n "$unformatted" ]; then
    fail "not formatted (run: clang-format -i <file>):"
    echo "$unformatted" | sed 's/^/        /'
  else
    pass "sources are formatted"
  fi
else
  echo "skip: clang-format $clang_format_version not found; formatting is checked in CI"
fi

# 8. The firmware's version and the top entry of the changelog are the same.
#    A release is cut from that version (.github/workflows/release.yml).
if version="$(sh scripts/version.sh 2>&1)"; then
  pass "firmware and changelog agree on version $version"
else
  fail "$version"
fi

# 9. The release workflow builds against the same library commit as the rest.
release_ref="$(sed -n 's|^ *M1_LIBRARY_REF: *\([0-9a-f]\{40\}\).*|\1|p' .github/workflows/release.yml | head -n 1)"
if [ "$release_ref" != "$pio_ref" ]; then
  fail "library pin differs: platformio.ini has $pio_ref, release.yml has ${release_ref:-none}"
else
  pass "the release workflow pins the same library commit"
fi

# 10. The board models are what the generator writes from the netlists.
#     They are generated from RetroStack's hardware reference (TRS80_M1_Info),
#     which is not part of this repository: with TRS80_M1_INFO pointing at a
#     checkout of it the committed files are compared with what the generator
#     writes now; without it, or without the reference clang-format, skipped.
if [ -n "${TRS80_M1_INFO:-}" ] && "$clang_format" --version 2>/dev/null |
  grep -q "version $clang_format_version"; then
  if stale="$(CLANG_FORMAT="$clang_format" python3 scripts/boardsim/gen_board.py --check 2>&1)"; then
    pass "the board models match the reference's netlists"
  else
    fail "$stale"
  fi
else
  echo "skip: board models not compared with the netlists (set TRS80_M1_INFO)"
fi

# 11. The fault dictionary is not older than what it is computed from.
#     The tables in M1TestHarness/dictionaries and docs/reference/parts-coverage.md
#     carry a hash of their sources: the probes, the board models, the tool
#     that runs them. Computing them again takes a few minutes of processor
#     time and is `gen_dictionary.py --full-check`; this only compares hashes.
if stale="$(python3 scripts/diagnosis/gen_dictionary.py --check 2>&1)"; then
  pass "the fault dictionary is as new as its sources"
else
  fail "$stale"
fi

# 12. Edge connector pin 39 is only read.
#     It is +5 V on some main boards and ground on others (docs/constraints.md,
#     section 21): the Mega's pin on it, 17, must never be an output. One
#     header names the pin and reads it, with the pull-up on; nothing else in
#     the firmware names it, by its constant or by its number.
pin_header="M1TestHarness/EdgePin39.h"
pin_abuse="$(grep -nE 'OUTPUT|digitalWrite|analogWrite|DDRH|PORTH' "$pin_header" || true)"
pin_elsewhere="$(git grep -nE 'EDGE_PIN_39|(pinMode|digitalWrite|digitalRead|analogWrite) *\( *17 *[,)]' \
  -- 'M1TestHarness/*.h' 'M1TestHarness/*.cpp' 'M1TestHarness/*.ino' ":!$pin_header" || true)"
if [ -n "$pin_abuse" ]; then
  fail "$pin_header drives edge connector pin 39, which is only to be read:"
  echo "$pin_abuse" | sed 's/^/        /'
elif [ -n "$pin_elsewhere" ]; then
  fail "edge connector pin 39 (Mega pin 17) is named outside $pin_header:"
  echo "$pin_elsewhere" | sed 's/^/        /'
else
  pass "edge connector pin 39 is only read, and only in $pin_header"
fi

# 13. The tool that compares a logic analyser's capture with the bench's
#     trace passes its own tests.
#     There is no analyser in CI and no capture in this repository: the tests
#     make one from a recording, and the comparison has to agree with it and
#     to find each thing that is then changed (scripts/trace/test_compare.py).
if trace_tests="$(python3 -B scripts/trace/test_compare.py 2>&1)"; then
  pass "the capture comparison passes its tests"
else
  fail "scripts/trace/test_compare.py:"
  echo "$trace_tests" | tail -n 20 | sed 's/^/        /'
fi

# 14. What changes the DRAM refresh, holds the bus without it, or shorts the
#     cassette relay's contacts appears only where docs/constraints.md allows
#     it. Model1.begin(2) resets the refresh period (section 4); Timer 2's
#     registers are the refresh (sections 2 and 3); analogWrite and a
#     setLEDColor with three values write a timer's compare register (section
#     3); a raw writeTEST(LOW), or the refresh switched off, holds the bus
#     with no refresh and has to be listed in section 5; CR1 and CR2 both
#     outputs short the relay's contacts (section 12). A new place for one of
#     them is a change to its section first, and to this list with it.
guarded() { # an extended regular expression, then the files allowed to have it
  pattern="$1"
  shift
  found="$(git grep -nE "$pattern" -- 'M1TestHarness/*.h' 'M1TestHarness/*.cpp' \
    'M1TestHarness/*.ino' | grep -vE '^[^:]+:[0-9]+:[[:space:]]*//' || true)"
  for allowed in "$@"; do
    found="$(printf '%s\n' "$found" | grep -v "^$allowed:" || true)"
  done
  if [ -n "$found" ]; then
    printf '%s\n' "$found"
  fi
}
guarded_calls="$(
  guarded 'begin\(2\)' M1TestHarness/M1TestHarness.ino
  guarded '(^|[^A-Za-z0-9_])(OCR2A|OCR2B|TCCR2A|TCCR2B|TIMSK2)[[:space:]]*[|&^]?=([^=]|$)' \
    M1TestHarness/M1TestHarness.ino
  guarded 'analogWrite[[:space:]]*\('
  guarded 'setLEDColor[[:space:]]*\([^,()]*,[^,()]*,'
  guarded 'writeTEST[[:space:]]*\([[:space:]]*LOW' M1TestHarness/screens/DiagnosticConsole.cpp \
    M1TestHarness/screens/advanced/AdvancedSignalController.cpp
  guarded 'deactivateMemoryRefresh[[:space:]]*\(' \
    M1TestHarness/screens/cassette/CassetteSongPlayerMenu.cpp
  guarded 'setCR[12]Mode[[:space:]]*\([[:space:]]*true' \
    M1TestHarness/screens/cassette/CassetteTestSuiteConsole.cpp
)"
if [ -n "$guarded_calls" ]; then
  fail "a call that touches the refresh, holds the bus raw or drives CR1/CR2 outside its allowed place:"
  printf '%s\n' "$guarded_calls" | sed 's/^/        /'
else
  pass "refresh, raw bus holds and the relay pins only where docs/constraints.md allows them"
fi

if [ "$failures" -gt 0 ]; then
  echo "$failures check(s) failed."
  exit 1
fi
echo "All checks passed."
