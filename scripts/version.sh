#!/bin/sh
# Prints the firmware version, and fails when the places that state it differ.
#
#   sh scripts/version.sh            # 1.3.0
#   sh scripts/version.sh v1.3.0     # also checks a release tag against it
#
# The version is the string in M1TestHarness/globals.cpp, which the firmware
# shows. The heading of the top entry of CHANGELOG.md, the status line of
# README.md and the line of docs/user-guide.md that says which firmware it
# describes state it too. A release is cut from a tag "v<version>"; the
# release workflow passes the tag here.
set -u

cd "$(dirname "$0")/.." || exit 2

firmware="$(sed -n 's/^const char GlobalsClass::VERSION\[\] PROGMEM = "\([0-9][0-9.]*\)";.*/\1/p' \
  M1TestHarness/globals.cpp | head -n 1)"
changelog="$(sed -n 's/^## \([0-9][0-9.]*\) - .*/\1/p' CHANGELOG.md | head -n 1)"
readme="$(sed -n 's/^\*\*Status: \([0-9][0-9.]*[0-9]\).*/\1/p' README.md | head -n 1)"
guide="$(sed -n 's/^This describes firmware \([0-9][0-9.]*[0-9]\)\.$/\1/p' docs/user-guide.md | head -n 1)"

if [ -z "$firmware" ]; then
  echo "version.sh: no VERSION in M1TestHarness/globals.cpp" >&2
  exit 1
fi
if [ "$firmware" != "$changelog" ]; then
  echo "version.sh: globals.cpp says $firmware, the top entry of CHANGELOG.md says ${changelog:-nothing}" >&2
  exit 1
fi
if [ "$firmware" != "$readme" ]; then
  echo "version.sh: globals.cpp says $firmware, the status line of README.md says ${readme:-nothing}" >&2
  exit 1
fi
if [ "$firmware" != "$guide" ]; then
  echo "version.sh: globals.cpp says $firmware, docs/user-guide.md says it describes ${guide:-nothing}" >&2
  exit 1
fi
if [ "$#" -ge 1 ] && [ "$1" != "v$firmware" ]; then
  echo "version.sh: the tag is $1, the firmware is v$firmware" >&2
  exit 1
fi
echo "$firmware"
