#!/bin/sh
# The simulated bench's own test: what it must refuse.
#
#   sh sim/selftest.sh
#
# Every scenario in sim/selftest/ is malformed on purpose, and names on a line
# "# must fail: <text>" what the bench has to say about it. Each has to fail
# with that text. Each runs with the HARNESS_DISPLAY a line "# display:
# <display>" names, or none. Then an image cut short has to be refused
# before any scenario runs. The firmware image is the one sim/run.sh takes,
# named as it names it, with its warning when a source is newer (sh
# sim/run.sh --hex): a colour panel's, as CI runs it.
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

# An image cut short: half of its lines, no end-of-file record.
cut=sim/build/selftest-cut.hex
lines="$(wc -l <"$hex")"
head -n "$((lines / 2))" "$hex" >"$cut"
output="$(HARNESS_DISPLAY="" sim/build/bench "$cut" sim/selftest/empty.scn 2>&1)"
status=$?
if [ "$status" -ne 2 ] || ! printf '%s\n' "$output" | grep -qF "no end-of-file record"; then
  echo "FAIL  an image cut short: wanted exit status 2 and \"no end-of-file record\""
  printf '%s\n' "$output" | sed 's/^/      /'
  failures=$((failures + 1))
else
  echo "ok    an image cut short is refused"
fi

if [ "$failures" -ne 0 ]; then
  echo "$failures of the bench's own checks failed"
  exit 1
fi
echo "The bench refuses all it should."
