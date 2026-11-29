#!/usr/bin/env python3
"""The menu table of the simulated bench against the firmware's menus.

sim/scenarios/menus.txt lists, for each menu a scenario can select a row of
by its label, where the firmware writes its rows and the rows in order. This
reads each source and compares: a row added, moved or renamed in the firmware
has to be made in the table too, or scenarios select the wrong row.

A source is an array of labels - its initializer is read in order - or a
function that returns a label for each value of an enum with `case`
(getBoardRevisionString): the rows then follow the order of the enum.

Run: python3 scripts/check_menus.py   (scripts/check.sh does)
Exit status 0 when every menu agrees, 1 with the differences.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(ROOT, "sim", "scenarios", "menus.txt")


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


def strings_of_switch(text, name):
    """The labels a function returns for each value of an enum, in enum order."""
    match = re.search(r"\b%s\s*\([^)]*\)\s*(?:const\s*)?\{" % re.escape(name), text)
    if not match:
        return None
    depth = 1
    position = match.end()
    while depth and position < len(text):
        depth += {"{": 1, "}": -1}.get(text[position], 0)
        position += 1
    body = text[match.end():position]
    labels = {}
    pending = []
    enum_name = None
    for token in re.finditer(r'case\s+(\w+)::(\w+)\s*:|return\s+F\("([^"]*)"\)', body):
        if token.group(1):
            enum_name = token.group(1)
            pending.append(token.group(2))
        else:
            for value in pending:
                labels[value] = token.group(3)
            pending = []
    if enum_name is None:
        return None
    for folder, _, files in os.walk(os.path.join(ROOT, "M1TestHarness")):
        for file_name in files:
            if not file_name.endswith(".h"):
                continue
            with open(os.path.join(folder, file_name), encoding="ascii") as header:
                source = header.read()
            enum = re.search(r"enum class %s\b[^{]*\{([^}]*)\}" % enum_name, source)
            if enum:
                values = re.findall(r"^\s*(\w+)", enum.group(1), re.M)
                return [labels.get(value, "?" + value) for value in values]
    return None


def main():
    problems = []
    for menu in read_table(TABLE):
        if menu["from"] is None:
            problems.append("menu %s: no from line" % menu["title"])
            continue
        source, name = menu["from"]
        with open(os.path.join(ROOT, source), encoding="ascii") as file:
            text = file.read()
        rows = strings_of_array(text, name)
        if rows is None:
            rows = strings_of_switch(text, name)
        if rows is None:
            problems.append("menu %s: no array or function %s in %s" % (menu["title"], name, source))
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
