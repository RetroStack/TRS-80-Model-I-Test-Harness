#!/usr/bin/env python3
"""The menu table of the simulated bench against the firmware's menus.

sim/scenarios/menus.txt lists, for each menu a scenario can select a row of
by its label, where the firmware writes its rows and the rows in order. This
reads each source and compares: a row added, moved or renamed in the firmware
has to be made in the table too, or scenarios select the wrong row.

A source is an array of labels: its initializer is read in order.

It also adds each row of the main menu that shows a value to the longest value it can
show: label and value together fit the 16 characters a 240-pixel panel shows beside the
selection mark (docs/conventions.md, 2.3), but for the rows named there as cut.

Run: python3 scripts/check_menus.py   (scripts/check.sh does)
Exit status 0 when every menu agrees and every row fits, 1 with the differences.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(ROOT, "sim", "scenarios", "menus.txt")

ROW_COLUMNS = 16
MARKS = ["PASS", "FAIL", "INC."]  # Globals.getLastOutcomeMark()
AGAIN = ["Again?"]  # HeldLineGate::value()
# Rows the conventions name as cut on a 240-pixel panel.
CUT = {"Exp Interface", "HW Detection"}


def read_table(path):
    """[(title, source, name, [rows])] from menus.txt."""
    menus = []
    current = None
    with open(path, encoding="ascii") as table:
        for number, raw in enumerate(table, 1):
            line = raw.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            word, _, rest = line.partition(" ")
            rest = rest.strip()
            if word == "menu":
                current = {"title": rest, "from": None, "rows": [], "line": number}
                menus.append(current)
            elif current is None:
                raise ValueError("%s:%d: a row before the first menu" % (path, number))
            elif word == "from":
                parts = rest.split()
                if len(parts) != 2:
                    raise ValueError("%s:%d: from <file> <array>" % (path, number))
                current["from"] = parts
            elif word == "opens":
                pass
            else:
                current["rows"].append(line.strip())
    return menus


def strings_of_array(text, name):
    """The string literals of the initializer of array `name`, in order."""
    match = re.search(r"\b%s\s*\[[^\]]*\](?:\s*\[[^\]]*\])*[^=;{]*=\s*\{" % re.escape(name), text)
    if not match:
        return None
    end = text.index("};", match.end())
    return re.findall(r'"((?:[^"\\]|\\.)*)"', text[match.end():end])


def row_widths():
    """The main menu's rows whose label and longest value exceed ROW_COLUMNS."""
    def source(path):
        with open(os.path.join(ROOT, path), encoding="ascii") as file:
            return file.read()

    menu = source("M1TestHarness/screens/MainMenu.cpp")
    values = {
        "Board Rev": strings_of_array(source("M1TestHarness/globals.cpp"), "BOARD_REVISION_NAMES"),
        "Target": strings_of_array(menu, "TARGET_ROW_NAMES"),
        "Bus Check": MARKS,
        "HW Detection": MARKS + AGAIN,
        "DRAM": MARKS,
        "ROM": MARKS,
        "Video": MARKS,
        "Keyboard": AGAIN,
        "Exp Interface": MARKS,
    }
    labels = strings_of_array(menu, "menuItems") or []
    problems = []
    for label, shown in sorted(values.items()):
        if label not in labels:
            problems.append("main menu: no row %s" % label)
        elif not shown:
            problems.append("main menu: no values found for %s" % label)
        else:
            longest = max(shown, key=len)
            if len(label) + len(longest) > ROW_COLUMNS and label not in CUT:
                problems.append("main menu: %s and %s are %d characters, more than %d"
                                % (label, longest, len(label) + len(longest), ROW_COLUMNS))
    return problems


def main():
    problems = row_widths()
    for menu in read_table(TABLE):
        if menu["from"] is None:
            problems.append("menu %s: no from line" % menu["title"])
            continue
        source, name = menu["from"]
        with open(os.path.join(ROOT, source), encoding="ascii") as file:
            text = file.read()
        rows = strings_of_array(text, name)
        if rows is None:
            problems.append("menu %s: no array %s in %s" % (menu["title"], name, source))
        elif rows != menu["rows"]:
            problems.append(
                "menu %s: sim/scenarios/menus.txt has %s, %s has %s"
                % (menu["title"], menu["rows"], source, rows)
            )
    for problem in problems:
        print(problem)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
