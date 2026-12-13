#!/bin/sh
# The simulated bench's own test: what it must refuse.
#
#   sh sim/selftest.sh
#
# Every scenario in sim/selftest/ is malformed on purpose, and names on a line
# "# must fail: <text>" what the bench has to say about it. Each has to fail
# with that text. Each runs with the HARNESS_DISPLAY a line "# display:
# <display>" names, or none. Then an image cut short has to be refused
# before any scenario runs, and -T without a folder it can write. The
# firmware image is the one sim/run.sh takes, named as it names it, with its
# warning when a source is newer (sh sim/run.sh --hex): a colour panel's, as
# CI runs it.
set -u

cd "$(dirname "$0")/.."
sh sim/run.sh --build || exit 2
hex="$(sh sim/run.sh --hex)" || exit 2

failures=0
for scenario in sim/selftest/*.scn; do
  want="$(sed -n 's/^# must fail: //p' "$scenario")"
  display="$(sed -n 's/^# display: //p' "$scenario")"
  output="$(HARNESS_DISPLAY="$display" sim/build/bench "$hex" "$scenario" 2>&1)"
  status=$?
  if [ -z "$want" ]; then
    echo "FAIL  $scenario says nowhere what it must fail with"
    failures=$((failures + 1))
  elif [ "$status" -ne 1 ] || ! printf '%s\n' "$output" | grep -qF -- "$want"; then
    echo "FAIL  $scenario: wanted exit status 1 and \"$want\""
    printf '%s\n' "$output" | sed 's/^/      /'
    failures=$((failures + 1))
  else
    echo "ok    $scenario"
  fi
done

# What the bench's command line has to refuse: refused <what> <status> <text>
# <command>... - the command has to end with that status and say that text.
refused() {
  what="$1"
  want_status="$2"
  want="$3"
  shift 3
  output="$(HARNESS_DISPLAY="" "$@" 2>&1)"
  status=$?
  if [ "$status" -ne "$want_status" ] || ! printf '%s\n' "$output" | grep -qF -- "$want"; then
    echo "FAIL  $what: wanted exit status $want_status and \"$want\""
    printf '%s\n' "$output" | sed 's/^/      /'
    failures=$((failures + 1))
  else
    echo "ok    $what is refused"
  fi
}

# An image cut short: half of its lines, no end-of-file record.
cut=sim/build/selftest-cut.hex
lines="$(wc -l <"$hex")"
head -n "$((lines / 2))" "$hex" >"$cut"
refused "an image cut short" 2 "no end-of-file record" sim/build/bench "$cut" sim/selftest/empty.scn

# -T, the trace of every line: without its folder, a folder that is a file,
# and a trace that cannot be written (a folder where it would go).
refused "-T without a folder" 2 "-T wants the folder to write the traces to" \
  sim/build/bench "$hex" sim/selftest/empty.scn -T
refused "-T on a file" 2 "$cut is not a folder and cannot be made one" \
  sim/build/bench "$hex" sim/selftest/empty.scn -T "$cut"
mkdir -p sim/build/selftest-traces/target-twice.trace
refused "a trace that cannot be written" 1 \
  "cannot write sim/build/selftest-traces/target-twice.trace" \
  sim/build/bench "$hex" sim/selftest/target-twice.scn -T sim/build/selftest-traces

if [ "$failures" -ne 0 ]; then
  echo "$failures of the bench's own checks failed"
  exit 1
fi
echo "The bench refuses all it should."
