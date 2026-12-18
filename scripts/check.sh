#!/bin/sh
# Project rule checks. Run from anywhere: sh scripts/check.sh
#
# These are rules that no compiler enforces and that have each been broken
# before. CI runs this script; run it locally before committing.
#
# Each line says which rule it is about: "ok:   [3] ...", "skip: [7] ...",
# "FAIL: [4] ...". A rule that cannot run here - no clang-format of the
# reference version, no local library, no hardware reference - is skipped and
# counted, and the last line says how many were and which, as it says which
# failed. CHECK_REQUIRE names rules that must not be skipped in this run, by
# these words: "library" (6), "format" (7, 23), "boards" (10), "versions"
# (15), "boardmap" (22). CI sets CHECK_REQUIRE=format.
set -u

cd "$(dirname "$0")/.." || exit 2

rule=0
failures=0
failed=""
passes=0
skips=0
skipped=""
fail() { # a rule that fails twice is counted and named once
  echo "FAIL: [$rule] $1"
  case ", $failed, " in
    *", $rule, "*) ;;
    *)
      failures=$((failures + 1))
      failed="${failed:+$failed, }$rule"
      ;;
  esac
}
pass() {
  echo "ok:   [$rule] $1"
  passes=$((passes + 1))
}
skip() { # the rule's word for CHECK_REQUIRE, then why it is skipped
  case " ${CHECK_REQUIRE:-} " in
    *" $1 "*)
      fail "required in this run, but skipped: $2"
      return
      ;;
  esac
  echo "skip: [$rule] $2"
  skips=$((skips + 1))
  skipped="${skipped:+$skipped, }$rule"
}

# Tracked files, NUL-separated, so that a name with blanks or other unusual
# characters reaches the rule as it is: tracked <pathspec>...
tracked() {
  git -c core.quotePath=off ls-files -z -- "$@"
}

# The trees with sources in them: rules 1 and 7 cover the same ones. The
# pathspecs are git's to match in every folder of a tree, not the shell's: a
# rule passes them on under set -f, or the shell expands M1TestHarness/*.h to
# the files at the top of the tree and git never sees the folders below it.
source_trees="M1TestHarness src test scripts sim"
in_trees() { # pathspecs <pattern> in every source tree: in_trees '*.cpp'
  for tree in $source_trees; do
    printf '%s/%s\n' "$tree" "$1"
  done
}
# The firmware's sources, in every folder of M1TestHarness/: pathspecs, passed on
# under set -f as in_trees' are.
firmware_paths() {
  printf '%s\n' 'M1TestHarness/*.h' 'M1TestHarness/*.cpp' 'M1TestHarness/*.ino'
}

# What follows a finding: its lines, indented under it.
indent() {
  sed 's/^/        /'
}

# A rule that is a Python script: py_rule [-t <lines>] <pass> <fail> <script> [<argument>...]
# runs it with python3 -B. It passes when the script ends with status 0; otherwise the
# rule fails, and what the script printed - its last <lines> with -t, a test's report -
# follows, indented.
py_rule() {
  py_lines=""
  if [ "$1" = "-t" ]; then
    py_lines="$2"
    shift 2
  fi
  py_pass="$1"
  py_fail="$2"
  shift 2
  if py_output="$(python3 -B "$@" 2>&1)"; then
    pass "$py_pass"
  else
    fail "$py_fail"
    if [ -n "$py_lines" ]; then
      echo "$py_output" | tail -n "$py_lines" | indent
    else
      echo "$py_output" | indent
    fi
  fi
}

# 1. Sources and documents are ASCII only.
#    The displays' fonts and the serial log are ASCII; a pasted dash or quote
#    renders as garbage on the device, and the documents quote both.
rule=1
set -f
# shellcheck disable=SC2046 # one pathspec a line, none with a blank
non_ascii="$(tracked $(in_trees '*') '*.md' |
  xargs -0 sh -c 'for file; do
    LC_ALL=C grep -n "[^[:print:][:space:]]" "$file" 2>/dev/null | head -n 3 | sed "s|^|$file:|"
  done' sh)"
set +f
if [ -n "$non_ascii" ]; then
  fail "non-ASCII characters in tracked sources and documents:"
  echo "$non_ascii" | indent
else
  pass "sources and documents are ASCII only"
fi

# 2. Line endings are LF.
#    .gitattributes normalises new files; this catches a file committed with
#    CRLF before that, or with the attribute overridden.
rule=2
crlf="$(git ls-files --eol | awk '$1 ~ /crlf|mixed/ { print $NF }')"
if [ -n "$crlf" ]; then
  fail "tracked files with CRLF line endings (run: git add --renormalize <file>):"
  echo "$crlf" | indent
else
  pass "tracked files use LF line endings"
fi

# 3. Every screen .cpp is registered for the Arduino IDE build, and only those.
#    The IDE compiles the sketch as one translation unit and only sees the
#    screens/ sources that arduino_ide_includes.h pulls in. A missing entry
#    builds with PlatformIO and fails to link in the IDE. Sources next to the
#    .ino are compiled by the IDE on their own and must NOT be listed, or
#    they are defined twice.
rule=3
includes="M1TestHarness/arduino_ide_includes.h"
registered="$(sed -n 's|^#include "\./\(.*\.cpp\)".*|\1|p' "$includes" | sort)"
on_disk="$(git ls-files 'M1TestHarness/screens/*.cpp' | sed 's|^M1TestHarness/||' | sort)"
missing="$(printf '%s\n' "$on_disk" | grep -vxF -e "$registered" 2>/dev/null)"
if [ -z "$registered" ]; then missing="$on_disk"; fi
stale="$(printf '%s\n' "$registered" | grep -vxF -e "$on_disk" 2>/dev/null)"
if [ -n "$missing" ]; then
  fail "screen sources not listed in $includes (Arduino IDE build would not link):"
  echo "$missing" | indent
elif [ -n "$stale" ]; then
  fail "$includes lists files that are not screen sources in the repository:"
  echo "$stale" | indent
else
  pass "all $(printf '%s\n' "$on_disk" | grep -c .) screen sources are registered for the Arduino IDE build"
fi

# 4. No machine-specific paths in tracked files: a home folder on macOS,
#    Linux or Windows, written with either slash.
rule=4
home_paths="$(git grep -n -I -i -E '/Users/[^/ ]+/|/home/[^/ ]+/|/root/|[a-z]:[\\/]+Users' \
  -- . ':!scripts/check.sh' 2>/dev/null)"
if [ -n "$home_paths" ]; then
  fail "machine-specific home paths in tracked files:"
  echo "$home_paths" | head -n 10 | indent
  more=$(($(printf '%s\n' "$home_paths" | wc -l) - 10))
  if [ "$more" -gt 0 ]; then
    echo "        ... and $more more"
  fi
else
  pass "no machine-specific home paths in tracked files"
fi

# 5. Both build paths build the same commit of the TRS-80 Model I library:
#    the one platformio.ini pins for PlatformIO, which the workflows' Arduino
#    set-up reads there (rule 9). The library's pin map has changed between
#    commits with the same version number, so the two paths must not drift
#    apart. The board models' bus cycles (test/support/boardsim/SimBus.h) and
#    the panels' content areas the layout tests use (test/support/Panels.h)
#    are retyped from that commit and name it: a new pin fails here until
#    both have been checked against it.
rule=5
pio_ref="$(sed -n 's|.*TRS-80-Model-I-Arduino-Library\.git#\([0-9a-f]\{40\}\).*|\1|p' platformio.ini | head -n 1)"
sim_ref="$(grep -o '[0-9a-f]\{40\}' test/support/boardsim/SimBus.h | head -n 1)"
panels_ref="$(grep -o '[0-9a-f]\{40\}' test/support/Panels.h | head -n 1)"
if [ -z "$pio_ref" ]; then
  fail "could not find the pinned library commit in platformio.ini"
elif [ "$sim_ref" != "$pio_ref" ]; then
  fail "the board models' bus cycles (SimBus.h) are from library commit ${sim_ref:-none}, platformio.ini pins $pio_ref: check them against it and compute the dictionaries again"
elif [ "$panels_ref" != "$pio_ref" ]; then
  fail "the panels' areas (test/support/Panels.h) are from library commit ${panels_ref:-none}, platformio.ini pins $pio_ref: check them against its UITheme.h, RenderTarget.h and ContentScreen.cpp"
else
  pass "both build paths build library commit $(printf '%s' "$pio_ref" | cut -c1-7), platformio.ini's, and the board models and panels name it"
fi

# 6. Local builds compile the library from the Arduino libraries folder (the
#    folder [env:mega2560] reads). If it is there, it must be a git checkout
#    of the pinned commit with nothing changed in its sources; otherwise the
#    local image is not the one CI builds. Skipped where there is none.
rule=6
arduino_libraries="$HOME/Documents/Arduino/libraries"
local_lib="$arduino_libraries/TRS-80-Model-I-Arduino-Library"
if [ ! -d "$local_lib" ]; then
  skip library "no local library checkout to compare with the pin"
elif ! git -C "$local_lib" rev-parse HEAD >/dev/null 2>&1; then
  fail "the local library is not a git checkout, so its commit cannot be told: $local_lib"
else
  local_ref="$(git -C "$local_lib" rev-parse HEAD)"
  local_changes="$(git -C "$local_lib" status --porcelain --untracked-files=no -- src library.properties)"
  if [ "$local_ref" != "$pio_ref" ]; then
    fail "local library checkout is on $(printf '%s' "$local_ref" | cut -c1-7), the firmware is pinned to $(printf '%s' "$pio_ref" | cut -c1-7): $local_lib"
  elif [ -n "$local_changes" ]; then
    fail "local library checkout has changes in its sources: $local_lib"
    echo "$local_changes" | indent
  else
    pass "local library checkout is on the pinned commit, unchanged"
  fi
fi

# 7. Sources are formatted as .clang-format says.
#    Versions of clang-format differ in a few constructs, so one version is
#    the reference: the one CI installs. With another version, or none, the
#    check is skipped here and CI is the judge.
#      pip install clang-format==19.1.7
#    CI installs it from .github/requirements-ci.txt, and the generators format
#    with the one .github/requirements-ci.in pins (scripts/clang_format_tool.py);
#    rule 21 holds those files, and every version a script under scripts/ or
#    a document writes, to the version written here. Whether it is here is
#    asked once: rules 10, 22 and 23 run the generators, which format what
#    they write with it.
rule=7
clang_format_version="19.1.7"
clang_format="${CLANG_FORMAT:-clang-format}"
clang_format_ok=""
if "$clang_format" --version 2>/dev/null | grep -q "version $clang_format_version"; then
  clang_format_ok=yes
fi
if [ -n "$clang_format_ok" ]; then
  set -f
  # shellcheck disable=SC2046 # one pathspec a line, none with a blank
  unformatted="$(tracked $(in_trees '*.h') $(in_trees '*.cpp') $(in_trees '*.ino') |
    CF="$clang_format" xargs -0 sh -c 'for file; do
      "$CF" --dry-run --Werror "$file" >/dev/null 2>&1 || echo "$file"
    done' sh)"
  set +f
  if [ -n "$unformatted" ]; then
    fail "not formatted (run: clang-format -i <file>):"
    echo "$unformatted" | indent
  else
    pass "sources are formatted"
  fi
else
  skip format "clang-format $clang_format_version not found or not that version; formatting is checked in CI"
fi

# 8. The firmware's version, the top entry of the changelog, the status line of
#    README.md and the version the user guide describes are the same. A release
#    is cut from that version (.github/workflows/release.yml).
rule=8
if version="$(sh scripts/version.sh 2>&1)"; then
  pass "firmware, changelog, README and user guide agree on version $version"
else
  fail "$version"
fi

# 9. The workflows build the library at platformio.ini's commit and write no
#    commit of their own: .github/actions/arduino-setup reads the pin from
#    platformio.ini, and no line of a workflow or an action names a commit
#    but a uses: line's. A commit written into one of them again would be a
#    second pin, which rule 5 does not compare.
rule=9
setup_action=.github/actions/arduino-setup/action.yml
own_commits="$(grep -nE '[0-9a-f]{40}' .github/workflows/*.yml .github/actions/*/action.yml |
  grep -vE '^[^:]+:[0-9]+:[[:space:]]*(-[[:space:]]+)?uses:' || true)"
if ! grep -F 'TRS-80-Model-I-Arduino-Library\.git#' "$setup_action" | grep -qF platformio.ini; then
  fail "$setup_action does not read the library's commit from platformio.ini"
elif [ -n "$own_commits" ]; then
  fail "commits written in the workflows or the actions outside a uses: line (the library's is platformio.ini's, which $setup_action reads):"
  echo "$own_commits" | indent
else
  pass "the workflows build the library at platformio.ini's commit and write none of their own"
fi

# 10. The board models are what the generator writes from the netlists.
#     They are generated from RetroStack's hardware reference (TRS80_M1_Info),
#     which is not part of this repository: with TRS80_M1_INFO pointing at a
#     checkout of it the committed files are compared with what the generator
#     writes now; without it, or without the reference clang-format, skipped.
rule=10
if [ -z "${TRS80_M1_INFO:-}" ]; then
  skip boards "board models not compared with the netlists (set TRS80_M1_INFO)"
elif [ -z "$clang_format_ok" ]; then
  skip boards "board models not compared with the netlists (needs clang-format $clang_format_version)"
elif stale="$(CLANG_FORMAT="$clang_format" python3 -B scripts/boardsim/gen_board.py --full-check 2>&1)"; then
  pass "the board models match the reference's netlists"
else
  fail "$stale"
fi

# 11. The fault dictionary is not older than what it is computed from.
#     The tables in M1TestHarness/dictionaries and docs/reference/parts-coverage.md
#     carry a hash of their sources: the probes, the board models, the tool
#     that runs them. Computing them again is `gen_dictionary.py --full-check`,
#     about an hour on all cores (test/README.md); this only compares hashes.
#     The hash is of their bytes, so a comment changed in one of them fails
#     here as well: the failure names the sources changed since the commit
#     that last wrote the tables, where the history has it (a clone of depth
#     1, as CI's, has none), and says what writing them again costs.
rule=11
if stale="$(python3 -B scripts/diagnosis/gen_dictionary.py --check 2>&1)"; then
  pass "the fault dictionary is as new as its sources"
else
  fail "$stale"
  written="$(git log -1 --format=%h -- M1TestHarness/dictionaries/DictionaryValues.h 2>/dev/null)"
  sources="$(sed -n '/^SOURCES = \[/,/^\]/s/^ *"\([^"]*\)",\{0,1\}$/\1/p' \
    scripts/diagnosis/gen_dictionary.py)"
  changed=""
  if [ -n "$written" ] && [ -n "$sources" ]; then
    # shellcheck disable=SC2086 # one path a word, none with a blank
    changed="$(git diff --name-only "$written" -- $sources 2>/dev/null | tr '\n' ' ')"
  fi
  if [ -n "$changed" ]; then
    echo "        changed since $written, which wrote the tables last: ${changed% }"
  fi
  echo "        writing them again is python3 -B scripts/diagnosis/gen_dictionary.py, about an hour on all cores;"
  echo "        a change that is not meant to change the tables - a comment, a blank - can be undone instead"
fi

# 12. Edge connector pin 39 is only read.
#     It is +5 V on some main boards and ground on others (docs/constraints.md,
#     section 21): the Mega's pin on it, 17, must never be an output. One
#     header names the pin and reads it, with the pull-up on; nothing else in
#     the firmware names it, by its constant, by the library's
#     (PIN_DETECT_5V_NUMBER, port_config.h) or by its number.
rule=12
pin_header="M1TestHarness/EdgePin39.h"
pin_abuse="$(grep -nE 'OUTPUT|digitalWrite|analogWrite|DDRH|PORTH' "$pin_header" || true)"
set -f
# shellcheck disable=SC2046 # one pathspec a line, none with a blank
pin_elsewhere="$(git grep -nE 'EDGE_PIN_39|PIN_DETECT_5V|(pinMode|digitalWrite|digitalRead|analogWrite) *\( *17 *[,)]|DDRH *\|?=[^=]' \
  -- $(firmware_paths) ":!$pin_header" || true)"
set +f
if [ -n "$pin_abuse" ]; then
  fail "$pin_header drives edge connector pin 39, which is only to be read:"
  echo "$pin_abuse" | indent
elif [ -n "$pin_elsewhere" ]; then
  fail "edge connector pin 39 (Mega pin 17) is named outside $pin_header:"
  echo "$pin_elsewhere" | indent
else
  pass "edge connector pin 39 is only read, and only in $pin_header"
fi

# 13. The Python tools pass their own tests; a failure shows the last 20 lines
#     of the test's report.
#     The tools that compare traces: there is no analyser in CI and no capture
#     in this repository, so the tests make one from a recording, and the
#     comparison has to agree with it and to find each thing that is then
#     changed; and two runs of the bench, line for line
#     (scripts/trace/test_compare.py).
rule=13
py_rule -t 20 "the trace comparisons pass their tests" "scripts/trace/test_compare.py:" \
  scripts/trace/test_compare.py
#     Two logs of the bench compared with what an image changes masked
#     (scripts/test_log_normalise.py).
py_rule -t 20 "the log comparison passes its tests" "scripts/test_log_normalise.py:" \
  scripts/test_log_normalise.py
#     parts.py, which writes the generated boards, agrees with the headers that
#     read them (scripts/boardsim/test_parts.py).
py_rule -t 20 "parts.py agrees with the board model's headers" "scripts/boardsim/test_parts.py:" \
  scripts/boardsim/test_parts.py
#     build_id.py's header, through the C++ preprocessor with BuildId.h, gives
#     each id from the command line or the header on its own
#     (scripts/test_build_id.py).
py_rule -t 20 "the build ids are taken one by one" "scripts/test_build_id.py:" \
  scripts/test_build_id.py
#     check_log.py, rule 20, reads a log line's format in each form the
#     firmware writes one, and fails a planted line that breaks each of its
#     rules (scripts/test_check_log.py).
py_rule -t 20 "rule 20 reads every form of log call and fails each planted line" \
  "scripts/test_check_log.py:" scripts/test_check_log.py
#     check_texts.py, rule 26, reads the words of conventions 2.1 and fails a
#     planted text with each of them, but not one that holds it in another
#     word (scripts/test_check_texts.py).
py_rule -t 20 "rule 26 reads the table of words and fails each planted text" \
  "scripts/test_check_texts.py:" scripts/test_check_texts.py
#     check_menus.py, rule 17, holds each footer to the limits of conventions
#     2.4, written whole or filled at run time, and each row and cell to its
#     characters, and fails a planted footer, value, label or cell that breaks
#     them (scripts/test_check_menus.py).
py_rule -t 20 "rule 17 holds each footer, row and cell to its limits and fails each planted one" \
  "scripts/test_check_menus.py:" scripts/test_check_menus.py
#     check_preprocessor.py, rules 27 and 28, names a header's guard as
#     conventions 1.5 do, and fails a planted guard, #endif or screen macro
#     that breaks each rule (scripts/test_check_preprocessor.py).
py_rule -t 20 "rules 27 and 28 name each guard and fail each planted macro and guard" \
  "scripts/test_check_preprocessor.py:" scripts/test_check_preprocessor.py
#     dump2bin.py turns a dump of the log back into its bytes, refuses one
#     garbled or cut short in the capture, and names the data or address line
#     a known image points at (scripts/dump/test_dump2bin.py).
py_rule -t 20 "dump2bin.py turns dumps back into bytes and names what they differ by" \
  "scripts/dump/test_dump2bin.py:" scripts/dump/test_dump2bin.py
#     check_pins.py, rule 21, names a display left out of each of its lists,
#     and a version, a tag or a commit written otherwise, in the file it is
#     planted in (scripts/test_check_pins.py).
py_rule -t 20 "rule 21 names each display list and version planted out of step" \
  "scripts/test_check_pins.py:" scripts/test_check_pins.py
#     check_workflows.py, rule 31, passes a workflow and an action written as
#     the repository's are, and fails each snippet that breaks one of its
#     demands, at its line, and each break planted in the repository's own
#     files (scripts/test_check_workflows.py).
py_rule -t 20 "rule 31 passes the workflows as they are written and fails each planted break" \
  "scripts/test_check_workflows.py:" scripts/test_check_workflows.py

# 14. What changes the DRAM refresh, holds the bus without it, or shorts the
#     cassette relay's contacts appears only where docs/constraints.md allows
#     it. Model1.begin(2) resets the refresh period (section 4); Timer 2's
#     registers are the refresh (sections 2 and 3), assigned or set a bit at a
#     time; analogWrite, and a setLEDColor with more than one argument - three
#     channel values, or a colour and an intensity - write a timer's compare
#     register (section 3); a raw hold of TEST* - assertTestPin() - or the
#     refresh switched off holds the bus with no refresh and has to be listed
#     in section 5; CR1 and CR2 both outputs short the relay's contacts
#     (section 12). A new place for one of them is a change to its section
#     first, and to this list with it. TEST* is driven raw only inside
#     BusScope.h's assertTestPin() and releaseTestPin() (sections 5 and 22): a
#     writeTEST with LOW (0, false), a configWriteTEST with OUTPUT (1, true),
#     and ControlLines' drive, write or config of ControlLine::TEST anywhere
#     else would hold the bus without the list above seeing it.
rule=14
# Both read the firmware's sources by its pathspecs: run under set -f.
guarded() { # an extended regular expression, then the files allowed to have it
  pattern="$1"
  shift
  # shellcheck disable=SC2046 # one pathspec a line, none with a blank
  found="$(git grep -nE "$pattern" -- $(firmware_paths) |
    grep -vE '^[^:]+:[0-9]+:[[:space:]]*//' || true)"
  for allowed in "$@"; do
    found="$(printf '%s\n' "$found" | grep -v "^$allowed:" || true)"
  done
  if [ -n "$found" ]; then
    printf '%s\n' "$found"
  fi
}
# setLEDColor's calls with more than one argument, counted at the call's own
# depth - setLEDColor((uint8_t)r, g, b) has three - and across lines, in the
# form git grep prints. A // comment is not read.
led_arguments() {
  # shellcheck disable=SC2046 # one pathspec a line, none with a blank
  tracked $(firmware_paths) |
    xargs -0 awk '
      FNR == 1 { inside = 0 }
      {
        text = $0
        sub(/\/\/.*/, "", text)
        i = 1
        while (i <= length(text)) {
          if (!inside) {
            if (!match(substr(text, i), /setLEDColor[ \t]*\(/)) break
            inside = 1; depth = 1; commas = 0; where = FILENAME ":" FNR ":" $0
            i += RSTART + RLENGTH - 1
            continue
          }
          c = substr(text, i, 1)
          if (c == "(") depth++
          else if (c == "," && depth == 1) commas++
          else if (c == ")" && --depth == 0) {
            if (commas > 0) print where
            inside = 0
          }
          i++
        }
      }'
}
set -f
guarded_calls="$(
  guarded 'begin[[:space:]]*\([[:space:]]*2[[:space:]]*\)' M1TestHarness/M1TestHarness.ino
  guarded '(^|[^A-Za-z0-9_])(OCR2A|OCR2B|TCCR2A|TCCR2B|TIMSK2)[[:space:]]*[|&^]?=([^=]|$)' \
    M1TestHarness/M1TestHarness.ino
  guarded '(bitSet|bitClear|sbi|cbi)[[:space:]]*\([[:space:]]*(OCR2A|OCR2B|TCCR2A|TCCR2B|TIMSK2)[^A-Za-z0-9_]' \
    M1TestHarness/M1TestHarness.ino
  guarded 'analogWrite[[:space:]]*\('
  led_arguments
  guarded 'assertTestPin[[:space:]]*\(' M1TestHarness/BusScope.h \
    M1TestHarness/screens/BusCheckConsole.cpp \
    M1TestHarness/screens/advanced/AdvancedSignalController.cpp
  guarded 'writeTEST[[:space:]]*\(([^;]*[^A-Za-z0-9_])?(LOW|0|false)([^A-Za-z0-9_]|$)' \
    M1TestHarness/BusScope.h
  guarded 'configWriteTEST[[:space:]]*\(([^;]*[^A-Za-z0-9_])?(OUTPUT|1|true)([^A-Za-z0-9_]|$)' \
    M1TestHarness/BusScope.h
  guarded '(drive|write|config)[[:space:]]*\([[:space:]]*ControlLine::TEST([^A-Za-z0-9_]|$)'
  guarded 'deactivateMemoryRefresh[[:space:]]*\(' \
    M1TestHarness/screens/cassette/CassetteSongPlayerMenu.cpp
  guarded 'setCR[12]Mode[[:space:]]*\([[:space:]]*true' \
    M1TestHarness/screens/cassette/CassetteTestSuiteConsole.cpp
)"
set +f
if [ -n "$guarded_calls" ]; then
  fail "a call that touches the refresh, holds the bus raw or drives CR1/CR2 outside its allowed place:"
  printf '%s\n' "$guarded_calls" | indent
else
  pass "refresh, raw bus holds and the relay pins only where docs/constraints.md allows them"
fi

# 15. The other libraries in the local Arduino folder are the versions CI
#     installs. [env:mega2560] compiles them from there, so an older display
#     driver there makes a local image that is not the one CI tested. The
#     versions are those of .github/actions/arduino-setup/action.yml, which
#     both workflows use.
#     Skipped where there is no such folder.
rule=15
if [ ! -d "$arduino_libraries" ]; then
  skip versions "no local Arduino libraries folder to compare with the pinned versions"
else
  off_pin="$(sed -n 's/^ *"\([^"@]*\)@\([0-9][0-9.]*\)" *\\*$/\1|\2/p' .github/actions/arduino-setup/action.yml |
    while IFS='|' read -r name version; do
      for properties in "$arduino_libraries"/*/library.properties; do
        [ -f "$properties" ] || continue
        if [ "$(sed -n 's/^name=//p' "$properties" | tr -d '\r')" = "$name" ]; then
          have="$(sed -n 's/^version=//p' "$properties" | tr -d '\r')"
          if [ "$have" != "$version" ]; then
            echo "$name is $have here, CI installs $version: $(dirname "$properties")"
          fi
        fi
      done
    done)"
  if [ -n "$off_pin" ]; then
    fail "libraries in the local Arduino folder that are not the versions CI installs:"
    echo "$off_pin" | indent
  else
    pass "the local Arduino libraries are the versions CI installs"
  fi
fi

# 16. Every host test is run. A test function that is written and not
#     listed in its program's main() compiles and is never run: the two lists
#     of each test/test_*/test_main.cpp have to be the same.
rule=16
unregistered="$(for program in test/test_*/test_main.cpp; do
  defined="$(sed -n 's/^\(static \)\{0,1\}void \(test_[A-Za-z0-9_]*\)(.*/\2/p' "$program" | sort -u)"
  registered="$(sed -n 's/.*RUN_TEST(\(test_[A-Za-z0-9_]*\)).*/\1/p' "$program" | sort -u)"
  printf '%s\n' "$defined" | grep -vxF -e "${registered:-#}" | grep . | sed "s|^|$program: |"
done)"
if [ -n "$unregistered" ]; then
  fail "host tests that are written and never run (not in RUN_TEST):"
  echo "$unregistered" | indent
else
  pass "every host test is listed in its program's main()"
fi

# 17. The simulated bench's table of menus has the firmware's rows. Scenarios
#     select a row by its label (sim/scenarios/menus.txt); a row added, moved
#     or renamed in the firmware and not in the table selects the wrong one.
#     The menu table of docs/conventions.md, section 2.3, has the bench's rows.
#     And a row of every menu with its longest value fits a 240-pixel panel
#     but for the cuts conventions 2.3 name, a cell of the oscilloscope's bar
#     its 11 characters, and every title its 13: each screen's name
#     (ScreenName), and each text a setTitleF() call sets or a function it
#     names returns. And every footer keeps the limits of conventions 2.4: at
#     most four hints, of at most 8, 10 or 13 characters for four, three or
#     two, a fifth only through Notices::hintsShown()
#     (scripts/test_check_menus.py, rule 13).
rule=17
py_rule "the bench's menu table has the firmware's rows, and they, the bar's cells, the titles and the footers fit" \
  "the bench's menu table, the table of conventions 2.3, the rows' widths, the bar's cells, the titles or the footers:" \
  scripts/check_menus.py

# 18. The console changes pages in one spelling (M1TestHarness/Paging.h):
#     auto-clear only through setAutoClearPaging() (ConsoleStyle.h), a new
#     page only through Paging::newPage(), never a console's bare cls().
#     Up to library 1.4.0 the bare calls hung or waited after a page filled
#     exactly; one spelling keeps any such answer to the library in one place.
rule=18
set -f
# shellcheck disable=SC2046 # one pathspec a line, none with a blank
bare_auto_clear="$(git grep -nE 'setPagingMode *\( *PAGING_AUTO_CLEAR' -- $(firmware_paths) || true)"
# shellcheck disable=SC2046 # one pathspec a line, none with a blank
bare_cls="$(git grep -nE '^[[:space:]]*cls *\( *\) *;' -- $(firmware_paths) || true)"
set +f
if [ -n "$bare_auto_clear" ] || [ -n "$bare_cls" ]; then
  fail "a page changed without setAutoClearPaging() or Paging::newPage():"
  printf '%s\n%s\n' "$bare_auto_clear" "$bare_cls" | sed '/^$/d' | indent
else
  pass "pages change only through setAutoClearPaging() and Paging::newPage()"
fi

# 19. Generated files are what their generator wrote: the sha256 of each,
#     and of the generator files no other hash covers, is in
#     scripts/generated.sha256. Needs neither the reference nor clang-format,
#     so it runs in CI, where rule 10 cannot.
rule=19
py_rule "generated files match scripts/generated.sha256" \
  "generated files differ from scripts/generated.sha256:" scripts/generated_manifest.py

# 20. The serial log against conventions 3.1 to 3.3, and the scenarios
#     against the log: every line the firmware writes - its format written at
#     the call, chosen there, given to a name in the function or handed on by
#     a function of its own - starts with a tag of the table; RESULT is
#     followed by a verdict, at that verdict's level; the line is at most 100
#     characters with every value as short as it can be; no packed text is an
#     argument of printf. A scenario expects a verdict with its level, and it
#     expects, counts and refuses only what a format of the firmware can print
#     or a text composed at run time that the script names - a line reworded
#     no longer leaves the refusal of its old words passing for ever, nor the
#     expectation of them to the run of its scenario (scripts/check_log.py).
rule=20
py_rule "log lines follow conventions 3.1 to 3.3; scenarios pin verdict levels and name real lines" \
  "log lines or scenarios against conventions 3.1:" scripts/check_log.py

# 21. The versions of the core, arduino-cli and the libraries are written once
#     for CI, in .github/actions/arduino-setup/action.yml; platformio.ini,
#     config.h, README.md and THIRD_PARTY_NOTICES.md state them as well, for
#     the other build path, for whoever builds by hand and for a release's
#     notices, and have to agree, as a workflow that names them does. The
#     notices, README.md and docs/README.md name the library's commit, which
#     is platformio.ini's, and docs/simulated-bench.md simavr's tag, which is
#     sim/build_simavr.sh's. The Python packages are written once, in
#     .github/requirements-ci.txt, compiled for the Python version of
#     .github/actions/python-setup; no workflow installs a library, and no
#     workflow or action a package, any other way; clang-format's version,
#     in requirements-ci.in, in the scripts and in the documents, is rule
#     7's. The displays config.h can build are the ones build.yml compiles,
#     release.yml publishes and names in its notes and README.md lists, and
#     its 128x64 ones those size_check.sh gives a frame buffer
#     (scripts/check_pins.py; its tests are rule 13's).
rule=21
py_rule "the pins CI installs and the displays it builds agree wherever they are written" \
  "pins, installs or displays that differ from where they are written for CI:" \
  scripts/check_pins.py

# 22. The board map's places are what the generator writes from the KiCad
#     boards. RetroStack's KiCad projects of the Model I are not part of this
#     repository either: with TRS80_KICAD pointing at the folder that holds
#     them the committed BoardMaps.h is compared with what the generator
#     writes now; without it, or without the reference clang-format, skipped.
#     Rule 19 holds the file to its sha256 either way.
rule=22
if [ -z "${TRS80_KICAD:-}" ]; then
  skip boardmap "board map not compared with the KiCad boards (set TRS80_KICAD)"
elif [ -z "$clang_format_ok" ]; then
  skip boardmap "board map not compared with the KiCad boards (needs clang-format $clang_format_version)"
elif stale="$(CLANG_FORMAT="$clang_format" python3 -B scripts/boardmap/gen_board_map.py --full-check 2>&1)"; then
  pass "the board map matches the KiCad boards"
else
  fail "$stale"
fi

# 23. The packed texts are what the generator writes from the TX() texts of
#     the sources (M1TestHarness/PackedText.h): a text added or reworded
#     without running scripts/texts/gen_texts.py does not compile, and one
#     taken out is still stored. The generator formats what it writes, so it
#     needs the reference clang-format, as rule 7 does.
rule=23
if [ -z "$clang_format_ok" ]; then
  skip format "packed texts not compared (needs clang-format $clang_format_version)"
elif stale="$(CLANG_FORMAT="$clang_format" python3 -B scripts/texts/gen_texts.py --check 2>&1)"; then
  pass "the packed texts are what the sources give"
else
  fail "$stale"
fi

# 24. No identifier is named after a limits macro of C2x or POSIX. glibc's
#     <limits.h> and <stdint.h> define CHAR_WIDTH, INT_WIDTH, LONG_BIT and the
#     others where g++ sets _GNU_SOURCE, and a constant of that name then reads
#     "const uint8_t 8 = 6": the host tests stop compiling on Linux and in CI,
#     while the Mac's SDK and avr-libc define none of them (test/README.md).
#     Code only: a // comment may name them.
rule=24
limits_macros='(BOOL|[SU]?CHAR|U?SHRT|U?INT|U?LONG|U?LLONG|U?INT(8|16|32|64)|U?INT_(LEAST|FAST)(8|16|32|64)|U?INTPTR|U?INTMAX|PTRDIFF|SIG_ATOMIC|SIZE|WCHAR|WINT)_WIDTH|BITINT_MAXWIDTH|LONG_BIT|WORD_BIT'
set -f # the pathspecs are git's to match in every folder, not the shell's
# shellcheck disable=SC2046 # one pathspec a line, none with a blank
limits_named="$(git grep -nwE "$limits_macros" -- $(in_trees '*.h') $(in_trees '*.c') \
  $(in_trees '*.cpp') $(in_trees '*.ino') | sed 's|//.*||' | grep -wE "$limits_macros" || true)"
set +f
if [ -n "$limits_named" ]; then
  fail "names of limits macros, which glibc defines, used as identifiers:"
  echo "$limits_named" | indent
else
  pass "no identifier is named after a limits macro of C2x or POSIX"
fi

# 25. The heap-and-stack figures are one figure. scripts/size_check.sh
#     budgets static RAM by HEAP_STACK_MOST, which the simulated bench
#     measures with "ram used below" (sim/scenarios/short/ram-mirror-report.scn):
#     every such step asks HEAP_STACK_MOST, or COLOUR_FLOOR less
#     INTERRUPT_FRAME on the board map, which only the colour panels have,
#     and its figure for the OLED images ("oled") is HEAP_STACK_MOST and
#     OLED_FRAME_BUFFER together, the room the OLED budget leaves them. A
#     figure raised in a scenario and not in the budget would leave the OLED
#     images short of heap and stack, with nothing to say so. And every
#     scenario says what it expects of the DRAM refresh: a "refresh" step, or
#     a "# No refresh line:" comment that says why it has none
#     (docs/simulated-bench.md, "How a scenario closes").
rule=25
size_value() { # what scripts/size_check.sh sets a variable to: size_value HEAP_STACK_MOST
  sed -n "s/^$1=\([0-9][0-9]*\).*/\1/p" scripts/size_check.sh
}
heap_stack_most="$(size_value HEAP_STACK_MOST)"
oled_frame_buffer="$(size_value OLED_FRAME_BUFFER)"
interrupt_frame="$(size_value INTERRUPT_FRAME)"
colour_floor="$(size_value COLOUR_FLOOR)"
if [ -z "$heap_stack_most" ] || [ -z "$oled_frame_buffer" ] || [ -z "$interrupt_frame" ] ||
  [ -z "$colour_floor" ]; then
  fail "scripts/size_check.sh sets no number for HEAP_STACK_MOST, OLED_FRAME_BUFFER, INTERRUPT_FRAME or COLOUR_FLOOR"
else
  colour_most=$((colour_floor - interrupt_frame))
  oled_most=$((heap_stack_most + oled_frame_buffer))
  # words() of sim/bench.cpp: blanks or tabs between the words, '#' a comment.
  # ram-mirror-report.scn has to ask both figures: the budgets rest on it.
  ram_steps="$(awk -v most="$heap_stack_most" -v colour="$colour_most" -v oled="$oled_most" '
    { line = $0; sub(/#.*/, "", line); split(line, word, /[ \t]+/); first = (word[1] == "") ? 2 : 1 }
    word[first] == "ram" && word[first + 1] == "used" && word[first + 2] == "below" {
      figure = word[first + 3]
      asked = "ram used below " figure (word[first + 4] == "" ? "" : " " word[first + 4] " " word[first + 5])
      if ((figure != most && figure != colour) ||
        (word[first + 4] != "" && (word[first + 4] != "oled" || word[first + 5] != oled)))
        print FILENAME ":" FNR ": " asked
      if (FILENAME ~ /\/ram-mirror-report\.scn$/ && figure == most && word[first + 5] == oled) measured = 1
    }
    END { if (!measured) print "sim/scenarios/short/ram-mirror-report.scn: no ram used below " most " oled " oled }
  ' sim/scenarios/*/*.scn)"
  no_refresh="$(for scenario in sim/scenarios/*/*.scn; do
    grep -qE '^[[:space:]]*refresh[[:space:]]' "$scenario" ||
      grep -qE '^#[[:space:]]*No refresh line:' "$scenario" || echo "$scenario"
  done)"
  if [ -n "$ram_steps" ]; then
    fail "scenarios ask a heap-and-stack figure other than scripts/size_check.sh's HEAP_STACK_MOST ($heap_stack_most) or COLOUR_FLOOR - INTERRUPT_FRAME ($colour_most), or for an OLED other than HEAP_STACK_MOST + OLED_FRAME_BUFFER ($oled_most):"
    echo "$ram_steps" | indent
  fi
  if [ -n "$no_refresh" ]; then
    fail "scenarios with neither a refresh step nor a '# No refresh line:' comment:"
    echo "$no_refresh" | indent
  fi
  if [ -z "$ram_steps" ] && [ -z "$no_refresh" ]; then
    pass "every 'ram used below' is HEAP_STACK_MOST ($heap_stack_most) or the colour panels' $colour_most, and for an OLED $oled_most; every scenario says what it expects of the refresh"
  fi
fi

# 26. The firmware's texts against conventions 2.1 and 2.5, as rule 20 holds
#     its log lines to section 3: no string of M1TestHarness/ uses a word of
#     the table's "Not" column - "Model 1", "M1", "motherboard", "Hi-Z",
#     "Enabled", TEST without its "*" - matched whole and case-sensitively, so
#     that Model1 and M1Shield, the library's names, pass; and no sentence
#     ends in "!". "EI", key and button, and the three dots are left to the
#     reader, as are the generated files and #include paths; a text the rule
#     cannot tell from a wrong one is named with why (scripts/check_texts.py).
rule=26
py_rule "the firmware's texts use the words of conventions 2.1 and end no sentence in '!'" \
  "texts against the words of conventions 2.1 or the ending of 2.5:" scripts/check_texts.py

# 27. No constant is a macro in a screen's files (docs/constraints.md, section
#     11): the Arduino IDE compiles every source under M1TestHarness/screens/
#     as one translation unit, where a #define stays defined for every screen
#     after it. There a #define is a header's guard, or a macro that builds an
#     initialiser list and is #undef'd after it in its file
#     (scripts/check_preprocessor.py).
rule=27
py_rule "under screens/ every #define is a header's guard or #undef'd in its file" \
  "macros under M1TestHarness/screens/ that are neither a guard nor #undef'd in their file:" \
  scripts/check_preprocessor.py macros

# 28. Every header of the firmware is guarded as docs/conventions.md, section
#     1.5, says: #ifndef and #define of <FILE_NAME>_H first, "#endif  //
#     <FILE_NAME>_H" last; the file's name in upper case, "_" before each
#     word - a capital after a lower-case letter or a digit, or the last of
#     a run of capitals before a lower-case one: DRAMMenu.h is DRAM_MENU_H,
#     Rs232Check.h RS232_CHECK_H - and config.h's HARNESS_CONFIG_H
#     (scripts/check_preprocessor.py).
rule=28
py_rule "every header of the firmware is guarded by <FILE_NAME>_H" \
  "headers of the firmware not guarded as conventions 1.5 says:" \
  scripts/check_preprocessor.py guards

# 29. Ports A, C and F are the Model I's address and data buses, which the
#     library writes whole (docs/constraints.md, section 8): nothing else
#     may share them. Their direction, latch and pin registers - assigned,
#     set a bit at a time, or by bitSet() and the others - are written only
#     where M1TestHarness.ino lets the bus go, at a start and at _exit
#     (releaseBusPins()). Rule 14's guarded() reads the firmware's sources.
rule=29
set -f
bus_ports="$(
  guarded '(^|[^A-Za-z0-9_])(DDR|PORT|PIN)[ACF][[:space:]]*[|&^]?=([^=]|$)' \
    M1TestHarness/M1TestHarness.ino
  guarded '(bitSet|bitClear|bitWrite|sbi|cbi)[[:space:]]*\([[:space:]]*(DDR|PORT|PIN)[ACF][^A-Za-z0-9_]' \
    M1TestHarness/M1TestHarness.ino
)"
set +f
if [ -n "$bus_ports" ]; then
  fail "a write to port A, C or F, the address and data buses, outside M1TestHarness.ino:"
  printf '%s\n' "$bus_ports" | indent
else
  pass "ports A, C and F are written only where M1TestHarness.ino lets the bus go"
fi

# 30. The fault tables' hash covers everything they are computed from (rule
#     11): every file that the tools gen_dictionary.py builds, faults.cpp and
#     verify.cpp, include as the compiler finds them is in its SOURCES, and
#     every C++ file there is included. A header that a source comes to
#     include and the list does not name would change without rule 11
#     noticing. The tables themselves are not sources: verify.cpp reads
#     them. The comparison is made once more with a header taken out of the
#     list, and has to name it (scripts/diagnosis/check_sources.py).
rule=30
py_rule "gen_dictionary.py's SOURCES are what the fault tables' tools include" \
  "the fault tables' tools against gen_dictionary.py's SOURCES:" \
  scripts/diagnosis/check_sources.py

# 31. The workflows and the actions keep their hardening: every action they
#     use is pinned to a commit, with its version in a comment, or is this
#     repository's own; a workflow's token has the permissions its top-level
#     block names; no checkout leaves the token in .git/config; no workflow
#     runs on pull_request_target or workflow_run; and no run: script has
#     github.event, github.head_ref or inputs pasted into it - they reach a
#     script through env: (scripts/check_workflows.py; its tests are rule
#     13's). A tag, a missing block or a pasted title passes every other check
#     and the run itself.
rule=31
py_rule "the workflows pin every action to a commit, limit the token and paste nobody's text into a script" \
  "the workflows' and the actions' hardening:" scripts/check_workflows.py

summary="$passes ok, $skips skipped${skipped:+ ($skipped)}, $failures failed${failed:+ ($failed)}"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  echo "scripts/check.sh: $summary" >>"$GITHUB_STEP_SUMMARY"
fi
if [ "$failures" -gt 0 ]; then
  echo "$summary."
  exit 1
fi
echo "All checks passed: $summary."
