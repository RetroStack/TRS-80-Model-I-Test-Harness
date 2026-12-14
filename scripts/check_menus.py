#!/usr/bin/env python3
"""The menu table of the simulated bench against the firmware's menus.

sim/scenarios/menus.txt lists, for each menu a scenario can select a row of
by its label, where the firmware writes its rows and the rows in order. This
reads each source and compares: a row added, moved or renamed in the firmware
has to be made in the table too, or scenarios select the wrong row.

A source is an array of labels: its initializer is read in order. A label is a string
literal, F("...") or ScreenName::<name>(), whose text is read from Texts.cpp - an F() string,
or the ledger's name of a test area (LedgerLog.h, in the order of TestArea).

It also adds each row of the main menu that shows a value to the longest value it can
show: label and value together fit the 16 characters a 240-pixel panel shows beside the
selection mark (docs/conventions.md, 2.3), but for the rows named there as cut.

And it holds the menu table of docs/conventions.md, section 2.3 - binding, and written by
hand - to menus.txt: each menu the conventions list has the rows menus.txt has, in its
order, with "(setting)" and "(settings)" left out.

Run: python3 scripts/check_menus.py   (scripts/check.sh does)
Exit status 0 when every menu agrees and every row fits, 1 with the differences.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(ROOT, "sim", "scenarios", "menus.txt")
CONVENTIONS = os.path.join(ROOT, "docs", "conventions.md")
NAMES_SECTION = "### 2.3 Names of screens"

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


def read_conventions(path):
    """[(menu, [rows])] from the table of conventions 2.3, or None where the section has
    no table of menus."""
    with open(path, encoding="ascii") as file:
        text = file.read()
    start = text.find(NAMES_SECTION)
    if start < 0:
        return None
    end = text.find("\n### ", start + len(NAMES_SECTION))
    menus = []
    for line in text[start:end if end >= 0 else len(text)].splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if not line.startswith("|") or len(cells) != 2 or cells[0] in ("Menu", "---"):
            continue
        rows = [re.sub(r"\s*\(settings?\)$", "", row.strip()) for row in cells[1].split(",")]
        menus.append((cells[0], rows))
    return menus or None


def conventions_problems(menus):
    """Where the conventions' table differs from menus.txt's `menus`."""
    table = read_conventions(CONVENTIONS)
    if table is None:
        return ["docs/conventions.md: no table of menus in section 2.3"]
    rows_of = {menu["title"]: menu["rows"] for menu in menus}
    problems = []
    for title, rows in table:
        if title not in rows_of:
            problems.append("conventions 2.3: menu %s is not in sim/scenarios/menus.txt" % title)
        elif rows != rows_of[title]:
            problems.append("conventions 2.3: menu %s has %s, sim/scenarios/menus.txt has %s"
                            % (title, rows, rows_of[title]))
    return problems


def source(path):
    with open(os.path.join(ROOT, path), encoding="ascii") as file:
        return file.read()


def initializer(text, name):
    """The text of the initializer of array `name`, or None: what is between its
    braces, or, for a list of texts each ended by its 0 (FlashList.h), its
    literals."""
    match = re.search(r"\b%s\s*\[[^\]]*\](?:\s*\[[^\]]*\])*[^=;{]*=\s*(\{)?" % re.escape(name),
                      text)
    if not match:
        return None
    if match.group(1):
        return text[match.end():text.index("};", match.end())]
    literals = re.match(r'(?:\s*"(?:[^"\\]|\\.)*")+', text[match.end():])
    return literals.group(0) if literals else None


def texts_of(body):
    """The literals of an initializer, each without the \\0 that ends it in a
    list."""
    return [literal[:-2] if literal.endswith("\\0") else literal
            for literal in re.findall(r'"((?:[^"\\]|\\.)*)"', body)]


def screen_names():
    """{function: text} for ScreenName in Texts.cpp."""
    texts = source("M1TestHarness/Texts.cpp")
    block = texts[texts.index("namespace ScreenName {"):texts.index("}  // namespace ScreenName")]
    areas_enum = re.search(r"enum class TestArea : uint8_t \{([^}]*)\}",
                           source("M1TestHarness/test_types.h")).group(1)
    areas = [area.strip() for area in areas_enum.split(",") if area.strip()]
    log = source("M1TestHarness/LedgerLog.h")
    ledger = texts_of(initializer(log[log.index("areaNameOf"):], "NAMES"))
    names = {}
    for function, body in re.findall(r"\* (\w+)\(\) \{\s*return ([^;]*);", block):
        literal = re.fullmatch(r'F\("([^"]*)"\)', body)
        area = re.fullmatch(r"Ledger::areaName\(TestArea::(\w+)\)", body)
        if literal:
            names[function] = literal.group(1)
        elif area:
            names[function] = ledger[areas.index(area.group(1))]
    return names


SCREEN_NAMES = None


def strings_of_array(text, name):
    """The labels of the initializer of array `name`, in order."""
    global SCREEN_NAMES
    body = initializer(text, name)
    if body is None:
        return None
    labels = []
    for literal, function in re.findall(r'"((?:[^"\\]|\\.)*)"|ScreenName::(\w+)\(\)', body):
        if function:
            if SCREEN_NAMES is None:
                SCREEN_NAMES = screen_names()
            labels.append(SCREEN_NAMES.get(function, "ScreenName::%s()?" % function))
        else:
            labels.append(literal[:-2] if literal.endswith("\\0") else literal)
    return labels


def row_widths():
    """The main menu's rows whose label and longest value exceed ROW_COLUMNS."""
    menu = source("M1TestHarness/screens/MainMenu.cpp")
    values = {
        "Board Rev": strings_of_array(source("M1TestHarness/globals.cpp"), "BOARD_REVISION_NAMES"),
        "Target": strings_of_array(menu, "TARGET_ROW_NAMES"),
        "Bus Check": MARKS,
        "HW Detection": MARKS + AGAIN,
        "DRAM": MARKS,
        "ROM": MARKS,
        "Cassette": MARKS,
        "Video": MARKS,
        "Keyboard": MARKS + AGAIN,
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
    menus = read_table(TABLE)
    problems += conventions_problems(menus)
    for menu in menus:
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
