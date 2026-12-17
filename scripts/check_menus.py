#!/usr/bin/env python3
"""The menu table of the simulated bench against the firmware's menus.

sim/scenarios/menus.txt lists, for each menu a scenario can select a row of
by its label, where the firmware writes its rows and the rows in order. This
reads each source and compares: a row added, moved or renamed in the firmware
has to be made in the table too, or scenarios select the wrong row.

A source is an array of labels: its initializer is read in order. A label is a string
literal, F("...") or ScreenName::<name>(), whose text is read from Texts.cpp - an F() string,
or the ledger's name of a test area (LedgerLog.h, in the order of TestArea).

It also adds each row of a menu that shows a value to the longest value it can show:
label and value together fit the 16 characters a 240-pixel panel shows beside the
selection mark (docs/conventions.md, 2.3), but for the rows named there as cut (CUT). The
values are read from the firmware too: a test's mark (OUTCOME_MARKS in Texts.cpp), "Again?"
(the F() text of Text::again()), "No bus", On/Off, Yes/No, the board revisions and the
targets; which row shows which is ROW_VALUES's, as each menu's _getMenuItemConfigValueF()
says. Signal Gen's rows and values - its settings, their options, and what a row shows
where it cannot be set - and the Song Player's songs are read from their sources, and so
is each cell of the oscilloscope's bar, the setting's short name and its value in the 11
characters of conventions 2.4.

And it holds the menu table of docs/conventions.md, section 2.3 - binding, and written by
hand - to menus.txt: each menu the conventions list has the rows menus.txt has, in its
order, with "(setting)" and "(settings)" left out.

And every title to the 13 characters a 240-pixel panel shows (conventions 2.3): each
screen's name (ScreenName), and each F() text a setTitleF() or cueInTitle() call of the
firmware sets - in the call, or returned by a function it names, or by one that function
returns, wherever it is defined. A title put together at run time, with setTitle(), is its
code's to size.

And every footer to the limits of conventions 2.4, read the same way from each
setButtonItemsF(), showHints() and showOneHint() call: at most four hints; with four a hint
is at most 8 characters, with three 10, with two 13. A footer written whole - an array with
its initializer - is held to the limit of its count; one filled at run time
(NAME[count++] = ...) to its array's size, and each hint to 13, since which hints stand
together is chosen at run time. Either may hold a fifth, of at most 8 characters as the
other four, where the count it is shown with goes through Notices::hintsShown(), which shows
a fifth only where the panel has the room and is host-tested (test/test_notices).

menus.txt is read as the bench reads it (sim/bench.cpp, readMenus()): a word, then blanks or
tabs, then the rest; "opens" is followed by first, revision or kept <name>, one blank between,
and anything else is refused by both, as is a line before the first menu.

Run: python3 scripts/check_menus.py   (scripts/check.sh does)
Exit status 0 when every menu agrees and every row fits, 1 with the differences: for two
lists of a menu that differ, the first row in which they do; for a file that cannot be read
or no longer has what is read from it, which one and why.
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_log  # noqa: E402  its C reader: comments, literals, calls

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(ROOT, "sim", "scenarios", "menus.txt")
CONVENTIONS = os.path.join(ROOT, "docs", "conventions.md")
NAMES_SECTION = "### 2.3 Names of screens"
# Where a menu stands when it opens, as readMenus() in sim/bench.cpp takes it.
OPENS = re.compile(r"first|revision|kept [^ \t]+")

ROW_COLUMNS = 16
# The rows conventions 2.3 name as cut on a 240-pixel panel, by menu; "*" for every row of
# the menu whose label and value do not fit.
CUT = {
    "Main Menu": {"Exp Interface", "HW Detection"},
    "ROM": {"ROM Detection"},
    "Cassette": {"Cass. Tests", "Motor Relay"},
    "Video": {"Screen Mirror"},
    "Test Screens": {"All Characters", "All 1st Char"},
    "DRAM Single": {"*"}, "VRAM Single": {"*"}, "EI Single": {"*"},
    "Song Player": {"*"},
    "Signal Gen": {"Addr"},
}
# What the rows of a menu in menus.txt show beside their labels, as its
# _getMenuItemConfigValueF() and _getMenuItemConfigValue() return them: a kind several
# menus share (shared_values()), or the menu's own text. A row not named shows none; "*"
# names every row of its menu. The main menu's are row_widths()'s, Signal Gen's and the
# Song Player's value_problems()'s.
ROW_VALUES = {
    "Board Rev": {"*": ["<", "fits"], "Unknown": ["<"], "Rev A": ["<", "again", "fits"]},
    "DRAM": {"DRAM Size": ["not set", "48KB*"], "DRAM Tests": ["mark", "again"]},
    "ROM": {"ROM Detection": ["mark"], "ROM Dump": ["again"]},
    "Cassette": {"Cass. Tests": ["mark", "again"], "Motor Relay": ["on/off", "no bus"]},
    "Video": {"Screen Mirror": ["again"], "VRAM Tests": ["mark", "again"],
              "Char Mode": ["64", "32", "?", "no bus"],
              "Char Gen": ["A", "B", "Not set", "no bus"], "Lowercase Mod": ["yes/no"]},
    "Test Screens": {"*": ["<", "no bus"], "Looks right": ["<"], "Looks wrong": ["<"]},
    "Exp Interface": {"EI Check": ["mark"], "EI Writes": ["mark"], "EI RAM": ["mark", "again"]},
    "Advanced": {"Signal Gen": ["no bus", "LOW"]},
    "DRAM Single": {"*": ["again"]},
    "VRAM Single": {"*": ["again"]},
    "EI Single": {"*": ["again"]},
}
# The characters a title has on a 240-pixel panel (conventions 2.3).
TITLE_MOST = 13
# The longest hint of a footer of 2, 3, 4 and - through hintsShown() - 5 hints, and the most
# hints (conventions 2.4).
HINT_LIMITS = {2: 13, 3: 10, 4: 8, 5: 8}
HINTS_MOST = 4
# What shows a fifth hint only where it fits (M1TestHarness/Notices.h).
FIFTH_HINT = re.compile(r"\bhintsShown\s*\(")


def read_table(path):
    """[(title, source, name, [rows])] from menus.txt."""
    where = shown(path)
    menus = []
    current = None
    with open(path, encoding="ascii") as table:
        for number, raw in enumerate(table, 1):
            line = raw.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            word, rest = (line.split(None, 1) + [""])[:2]
            rest = rest.strip()
            if word == "menu":
                current = {"title": rest, "from": None, "rows": [], "line": number}
                menus.append(current)
            elif current is None:
                raise ValueError("%s:%d: a row before the first menu" % (where, number))
            elif word == "from":
                parts = rest.split()
                if len(parts) != 2:
                    raise ValueError("%s:%d: from <file> <array>" % (where, number))
                current["from"] = parts
            elif word == "opens":
                if not OPENS.fullmatch(rest):
                    raise ValueError("%s:%d: opens first, revision or kept <name>, not '%s'"
                                     % (where, number, rest))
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
            problems.append(first_difference(title, "conventions 2.3", rows,
                                             "sim/scenarios/menus.txt", rows_of[title]))
    return problems


def first_difference(title, first, first_rows, second, second_rows):
    """The first row in which two lists of a menu's rows differ, in words."""
    for number in range(max(len(first_rows), len(second_rows))):
        a = first_rows[number] if number < len(first_rows) else None
        b = second_rows[number] if number < len(second_rows) else None
        if a != b:
            return "menu %s, row %d: %s has %s, %s has %s" % (
                title, number + 1, first, quoted(a), second, quoted(b))
    return None


def quoted(row):
    return "no row" if row is None else '"%s"' % row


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
    begin, end = "namespace ScreenName {", "}  // namespace ScreenName"
    if begin not in texts or end not in texts:
        raise ValueError("M1TestHarness/Texts.cpp: no '%s' ... '%s' to read the names from"
                         % (begin, end))
    block = texts[texts.index(begin):texts.index(end)]
    areas_enum = re.search(r"enum class TestArea : uint8_t \{([^}]*)\}",
                           source("M1TestHarness/test_types.h"))
    if not areas_enum:
        raise ValueError("M1TestHarness/test_types.h: no enum class TestArea : uint8_t")
    areas = [area.strip() for area in areas_enum.group(1).split(",") if area.strip()]
    log = source("M1TestHarness/LedgerLog.h")
    at = log.find("areaNameOf")
    names_body = initializer(log[at:], "NAMES") if at >= 0 else None
    if names_body is None:
        raise ValueError("M1TestHarness/LedgerLog.h: no NAMES in areaNameOf()")
    ledger = texts_of(names_body)
    names = {}
    for function, body in re.findall(r"\* (\w+)\(\) \{\s*return ([^;]*);", block):
        literal = re.fullmatch(r'F\("([^"]*)"\)', body)
        area = re.fullmatch(r"Ledger::areaName\(TestArea::(\w+)\)", body)
        if literal:
            names[function] = literal.group(1)
        elif area:
            if area.group(1) not in areas or areas.index(area.group(1)) >= len(ledger):
                raise ValueError("M1TestHarness/Texts.cpp: ScreenName::%s() names TestArea::%s, "
                                 "which the ledger's NAMES do not have" % (function, area.group(1)))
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


def target_row_names(globals_text):
    """The Target row's values: the targets' names (TARGET_NAMES, by Target::Kind), with the
    short form GlobalsClass::getTargetString() gives the row in place of the one it stands
    for. None where a part of it is not found."""
    names = strings_of_array(globals_text, "TARGET_NAMES")
    short = re.search(r"if \(rowForm && target == Target::Kind::(\w+)\) \{\s*"
                      r'return F\("([^"]*)"\);', globals_text)
    kinds = re.search(r"enum class Kind : uint8_t \{([^}]*)\}", source("M1TestHarness/Target.h"))
    if names is None or short is None or kinds is None:
        return None
    order = [kind.strip() for kind in re.sub(r"//.*", "", kinds.group(1)).split(",")]
    order = [kind for kind in order if kind]
    if short.group(1) not in order or order.index(short.group(1)) >= len(names):
        return None
    names[order.index(short.group(1))] = short.group(2)
    return names


def marks_and_again(read=source):
    """A test's marks (Globals.getLastOutcomeMark(): OUTCOME_MARKS in Texts.cpp) and the
    text a row shows while it waits for a second press (HeldLineGate::value():
    Text::again()), as lists. ValueError where Texts.cpp has either no longer."""
    texts = read("M1TestHarness/Texts.cpp")
    marks = strings_of_array(texts, "OUTCOME_MARKS")
    if not marks:
        raise ValueError("M1TestHarness/Texts.cpp: no OUTCOME_MARKS to read the marks from")
    again = re.search(r'\bagain\(\)\s*\{\s*return F\("([^"]*)"\);', texts)
    if not again:
        raise ValueError('M1TestHarness/Texts.cpp: no again() { return F("..."); } to read '
                         'its text from')
    return marks, [again.group(1)]


def row_widths():
    """The main menu's rows whose label and longest value exceed ROW_COLUMNS."""
    menu = source("M1TestHarness/screens/MainMenu.cpp")
    globals_text = source("M1TestHarness/globals.cpp")
    marks, again = marks_and_again()
    values = {
        "Board Rev": strings_of_array(globals_text, "BOARD_REVISION_NAMES"),
        "TESTMod": strings_of_array(globals_text, "TEST_MOD_NAMES"),
        "Target": target_row_names(globals_text),
        "Bus Check": marks,
        "HW Detection": marks + again,
        "DRAM": marks,
        "ROM": marks,
        "Cassette": marks,
        "Video": marks,
        "Keyboard": marks + again,
        "Exp Interface": marks,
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
            if len(label) + len(longest) > ROW_COLUMNS and label not in CUT["Main Menu"]:
                problems.append("main menu: %s and %s are %d characters, more than %d"
                                % (label, longest, len(label) + len(longest), ROW_COLUMNS))
    return problems


def shared_values(read=source):
    """{kind: [texts]} of the values that several menus' rows show (ROW_VALUES)."""
    marks, again = marks_and_again(read)
    texts = {path: check_log.without_comments(read(path))
             for path in ("M1TestHarness/Texts.cpp", "M1TestHarness/BusRefusal.cpp")}
    found = {"mark": marks, "again": again,
             "no bus": returned_titles("busRefusedRowValue()", texts, set()),
             "on/off": returned_titles("Text::onOff(on)", texts, set()),
             "yes/no": returned_titles("Text::yesNo(yes)", texts, set())}
    for kind, values in sorted(found.items()):
        if not values:
            raise ValueError("no texts found for the rows' value %s" % kind)
    return found


SIGNALS = "M1TestHarness/screens/advanced/AdvancedSignalController.cpp"
SIGNAL_MENU = "M1TestHarness/screens/advanced/SignalGeneratorMenu.cpp"
SCOPE = "M1TestHarness/screens/advanced/SignalOscilloscope.cpp"
# The digits of a moving bus's value on its row, after its pattern and " 0x"
# (SignalGeneratorMenu::_getMenuItemConfigValue(): "Sweep1 0x0100", "Walk0 0xFE").
LIVE_DIGITS = {"ADDRESS": 4, "DATA": 2}


def enum_of(text, name, where):
    """The names of `enum class <name> : uint8_t` in `text`, in order."""
    found = re.search(r"enum class %s : uint8_t \{([^}]*)\}" % name, text)
    if not found:
        raise ValueError("%s: no enum class %s : uint8_t" % (where, name))
    body = re.sub(r"//[^\n]*", "", found.group(1))
    return [item.split("=")[0].strip() for item in body.split(",") if item.strip()]


def signal_settings(read=source):
    """Signal Gen's settings in the order of its rows, each (setting, label, its options,
    whether a choice of it can ask for a second press), and what a row shows in place of
    a value - all read from SignalRules.h, AdvancedSignalController.cpp,
    SignalGeneratorMenu.cpp, LineList.h and ControlLine.h."""
    rules = read("M1TestHarness/SignalRules.h")
    controller = check_log.without_comments(read(SIGNALS))
    texts = {SIGNALS: controller, SIGNAL_MENU: check_log.without_comments(read(SIGNAL_MENU)),
             "M1TestHarness/Texts.cpp": check_log.without_comments(read("M1TestHarness/Texts.cpp"))}
    settings = enum_of(rules, "GeneratorSetting", "M1TestHarness/SignalRules.h")
    names = texts_of(initializer(read("M1TestHarness/LineList.h"), "NAMES") or "")
    lines = [line for line in enum_of(read("M1TestHarness/ControlLine.h"), "ControlLine",
                                      "M1TestHarness/ControlLine.h") if line != "COUNT"]
    pins = re.findall(r"ControlLine::(\w+)", initializer(controller, "SIGGEN_CONTROL_LINES") or "")
    if len(names) != len(lines) or not pins or any(pin not in lines for pin in pins):
        raise ValueError("%s: no SIGGEN_CONTROL_LINES, or LineList.h's NAMES are not "
                         "ControlLine's" % SIGNALS)
    # The rows' labels: AdvancedSignalController::settingName().
    named = dict(re.findall(r"setting == SignalRules::GeneratorSetting::(\w+)\) \{\s*"
                            r"return F\(\"([^\"]*)\"\);", controller))
    test = re.search(r"return ControlLines::name\(ControlLine::(\w+)\);", controller)
    if test and "TEST" in settings:
        named["TEST"] = names[lines.index(test.group(1))]
    for setting, pin in zip(settings[len(settings) - len(pins):], pins):
        named.setdefault(setting, names[lines.index(pin)])
    # The options: AdvancedSignalController::optionName().
    patterns = (returned_titles("siggenPatternString(p, w)", texts, set())
                + (strings_of_array(controller, "SIGGEN_WALK_NAMES") or []))
    periods = strings_of_array(controller, "SIGGEN_COUNT_PERIOD_NAMES") or []
    option_name = function_bodies("AdvancedSignalController::optionName", texts)
    levels = re.search(r"if \(setting == SignalRules::GeneratorSetting::TEST\) \{(.*?)\n  \}",
                       option_name[0] if option_name else "", re.S)
    options = {"TEST": check_log.texts_in(levels.group(1)) if levels else [],
               "WALK_ALL": returned_titles("Text::onOff(on)", texts, set()),
               "ADDRESS": patterns, "DATA": patterns,
               "ADDRESS_STEP": periods, "DATA_STEP": periods}
    drives = returned_titles("siggenDriveString(d)", texts, set())
    # The settings a choice of which may ask first: SignalRules::choiceHazard().
    hazard = re.search(r"inline SignalHazard choiceHazard\((.*?)\n\}", rules, re.S)
    asks = set(re.findall(r"GeneratorSetting::(\w+)", hazard.group(1))) if hazard else set()
    found = [(setting, named.get(setting), options.get(setting, drives), setting in asks)
             for setting in settings]
    if not asks or any(label is None or not values or None in values
                       for _, label, values, _ in found):
        raise ValueError("%s: a Signal Gen setting without its name or its options" % SIGNALS)
    instead = returned_titles("SignalGeneratorMenu::_getMenuItemConfigValueF(i)", texts, set())
    return found, instead


def value_problems(menus, read=source):
    """The rows of the menus of menus.txt (`menus`), of Signal Gen and of the Song Player
    whose label and longest value exceed ROW_COLUMNS and are not in CUT; and the cells of
    the oscilloscope's bar that exceed its 11 characters."""
    shared = shared_values(read)
    rows = {menu["title"]: menu["rows"] for menu in menus}
    values = {}
    for title, of in ROW_VALUES.items():
        for label in rows.get(title, []):
            kinds = of.get(label, of.get("*", []))
            values[(title, label)] = [v for kind in kinds for v in shared.get(kind, [kind])]
    songs = re.findall(r'SONG_ENTRY\("([^"]*)"',
                       read("M1TestHarness/screens/cassette/CassetteSongData.cpp"))
    if not songs:
        raise ValueError("M1TestHarness/screens/cassette/CassetteSongData.cpp: no SONG_ENTRY")
    for song in songs:
        values[("Song Player", song)] = shared["again"] + shared["no bus"]
    settings, instead = signal_settings(read)
    names = texts_of(initializer(read("M1TestHarness/LineList.h"), "NAMES") or "")
    moving = (strings_of_array(check_log.without_comments(read(SIGNALS)), "SIGGEN_WALK_NAMES")
              or []) + ["Count"]
    for setting, label, options, asks in settings:
        shown = list(options) + (instead if setting != "TEST" else [])
        if setting in LIVE_DIGITS:
            shown.append(max(moving, key=len) + " 0x" + "0" * LIVE_DIGITS[setting])
        if setting == "WALK_ALL":
            shown.append(max(names, key=len))  # the line it asserts, "RD*"
        values[("Signal Gen", label)] = shown
    problems = []
    for (title, label), shown in sorted(values.items()):
        longest = max(shown, key=len) if shown else ""
        if not shown or len(label) + len(longest) <= ROW_COLUMNS:
            continue
        cut = CUT.get(title, set())
        if label not in cut and "*" not in cut:
            problems.append("menu %s: %s and %s are %d characters, more than %d"
                            % (title, label, longest, len(label) + len(longest), ROW_COLUMNS))
    # The bar's cells: SignalOscilloscope::_cellText(), "<name> <value>".
    scope = check_log.without_comments(read(SCOPE))
    short = dict(re.findall(r"setting == SignalRules::GeneratorSetting::(\w+)\) \{\s*"
                            r"name = F\(\"([^\"]*)\"\);", scope))
    chars = re.search(r"const uint8_t CELL_CHARS = (\d+);", read("M1TestHarness/ScopeBar.h"))
    if not short or not chars:
        raise ValueError("%s or ScopeBar.h: no short cell names or no CELL_CHARS" % SCOPE)
    room = int(chars.group(1)) - 1  # and a space before the next cell
    _, again = marks_and_again(read)
    for setting, label, options, asks in settings:
        cell = "%s %s" % (short.get(setting, label), max(options + (again if asks else []),
                                                          key=len))
        if len(cell) > room:
            problems.append('the oscilloscope\'s bar: the cell "%s" is %d characters, more '
                            'than %d' % (cell, len(cell), room))
    return problems


def function_bodies(name, texts):
    """The bodies of the functions called `name` ("_modeTitle", "Class::titleOf") defined in
    the sources `texts` ({path: text, comments blanked}), each from its opening brace. A
    function of a namespace is defined inside it: "Hint::back" is found as "back" there,
    and "Text::again" not as Hint's again()."""
    *owner, function = name.split("::")
    inside = owner[-1] if owner else None
    bodies = []
    for prefix, within in [("".join(re.escape(part) + "::" for part in owner), None),
                           (r"(?:\w+::)*", inside), (r"(?:\w+::)*", None)]:
        head = re.compile(r"(?<![\w.>:])%s%s\s*\(" % (prefix, re.escape(function)))
        for text in texts.values():
            for found in head.finditer(text):
                if within is not None and not in_namespace(text, found.start(), within):
                    continue
                parsed = check_log.arguments(text, found.end() - 1)
                brace = re.match(r"\s*(?:const\s*)?\{", text[parsed[1]:]) if parsed else None
                if brace:
                    bodies.append(text[parsed[1] + brace.end() - 1:])
        if bodies:
            break
    return bodies


def in_namespace(text, at, name):
    """Whether `at` lies inside a namespace `name` of `text`: after its opening brace and
    before the brace that closes it."""
    for opened in re.finditer(r"\bnamespace %s\s*\{" % re.escape(name), text[:at]):
        depth = 0
        for i, c in check_log.code_characters(text, opened.end() - 1):
            depth += {"{": 1, "}": -1}.get(c, 0)
            if depth == 0:
                if i > at:
                    return True
                break
    return False


def returned_titles(expression, texts, seen):
    """The F() texts `expression` can be: its own, and those the functions it calls return,
    found in `texts` - but a ScreenName, which screen_names() reads."""
    titles = [text for text in check_log.texts_in(expression) if text is not None]
    for name in re.findall(r"(?<![\w.>])((?:\w+::)*\w+)\s*\(", expression):
        if name in seen or name == "F" or name.startswith("ScreenName::"):
            continue
        seen.add(name)
        for body in function_bodies(name, texts):
            depth, end = 0, len(body)
            for i, c in check_log.code_characters(body, 0):
                depth += {"{": 1, "}": -1}.get(c, 0)
                if depth == 0:
                    end = i
                    break
            for found in re.finditer(r"\breturn\b", body[:end]):
                statement = body[found.end():check_log.statement_end(body, found.end())]
                titles += returned_titles(statement, texts, seen)
    return titles


def firmware_texts():
    """{path: text, comments blanked} of every source of the firmware."""
    return {shown(path): check_log.without_comments(check_log.read(shown(path)))
            for path in check_log.sources()}


def title_problems(texts):
    """Each screen's name and each title set with setTitleF(), or with cueInTitle() (its
    second argument) - a text in the call, or one a function it names returns - that is
    longer than TITLE_MOST."""
    problems = ['ScreenName::%s() is "%s", %d characters: a title has at most %d'
                % (function, name, len(name), TITLE_MOST)
                for function, name in sorted(screen_names().items()) if len(name) > TITLE_MOST]
    for path, text in sorted(texts.items()):
        for call in re.finditer(r"\b(setTitleF|cueInTitle)\s*\(", text):
            parsed = check_log.arguments(text, call.end() - 1)
            at = 1 if call.group(1) == "cueInTitle" else 0
            title_text = parsed[0][at][0] if parsed and len(parsed[0]) > at else ""
            for title in returned_titles(title_text, texts, set()):
                if len(title) > TITLE_MOST:
                    problems.append('%s:%d: the title "%s" is %d characters, at most %d'
                                    % (path, text.count("\n", 0, call.start()) + 1, title,
                                       len(title), TITLE_MOST))
    return problems


def footer_problems(texts):
    """Each footer of `texts` ({path: text, comments blanked}) that breaks the limits of
    conventions 2.4: too many hints, or a hint too long for their count."""
    problems = []
    known = {}  # the texts of each expression read so far: Hint::back() stands in many

    def hints_of(expression):
        if expression not in known:
            known[expression] = returned_titles(expression, texts, set())
        return known[expression]

    for path, text in sorted(texts.items()):
        for call in re.finditer(r"\b(setButtonItemsF|showHints|showOneHint)\s*\(", text):
            parsed = check_log.arguments(text, call.end() - 1)
            if not parsed:
                continue
            args = [argument for argument, _ in parsed[0]]
            line = text.count("\n", 0, call.start()) + 1
            where = "%s:%d" % (path, line)
            if call.group(1) == "showOneHint":
                for hint in hints_of(args[-1]):
                    if len(hint) > HINT_LIMITS[2]:
                        problems.append('%s: the hint "%s" is %d characters, at most %d'
                                        % (where, hint, len(hint), HINT_LIMITS[2]))
                continue
            array, count = (args[0], args[1]) if call.group(1) == "setButtonItemsF" else args[1:3]
            name = re.match(r"\w+", array)
            # ConsoleAccess.h's own showHints(), which passes its argument on.
            if not name or (name.group(0) == "hints" and path.endswith("ConsoleAccess.h")):
                continue
            name = name.group(0)
            start = check_log.function_start(text, call.start())
            region = text[start:call.start()]
            declared = list(re.finditer(r"\b%s\s*\[\s*(\d*)\s*\]\s*(=\s*\{)?" % name, region))
            if not declared:
                continue
            declared = declared[-1]
            size = int(declared.group(1)) if declared.group(1) else None
            hints = []
            if declared.group(2):
                inner = check_log.arguments(text, start + declared.end() - 1)
                hints = [hints_of(a) for a, _ in inner[0]] if inner else []
            assigned = [hints_of(region[m.end():check_log.statement_end(region, m.end())])
                        for m in re.finditer(r"\b%s\s*\[\s*\w+\s*\+\+\s*\]\s*=" % name,
                                             region)]
            if assigned:
                most = HINTS_MOST + 1 if FIFTH_HINT.search(count) else HINTS_MOST
                if (size or len(hints)) > most:
                    problems.append("%s: a footer of up to %d hints, at most %d"
                                    % (where, size or len(hints), most))
                limit, of = HINT_LIMITS[2], ""
            else:
                most = HINTS_MOST + 1 if FIFTH_HINT.search(count) else HINTS_MOST
                if len(hints) > most:
                    problems.append("%s: a footer of %d hints, at most %d"
                                    % (where, len(hints), most))
                    continue
                limit, of = HINT_LIMITS.get(len(hints), HINT_LIMITS[2]), " with %d" % len(hints)
            for each in hints + assigned:
                for hint in each:
                    if len(hint) > limit:
                        problems.append('%s: the hint "%s" is %d characters, at most %d%s'
                                        % (where, hint, len(hint), limit, of))
    return problems


def shown(path):
    """A path as a problem names it: from the repository's root where it is inside."""
    relative = os.path.relpath(path, ROOT)
    return path if relative.startswith("..") else relative


def unreadable(error):
    """An OSError in one line: the file, from the repository's root, and why."""
    name = shown(error.filename) if error.filename else "a file"
    return "cannot read %s: %s" % (name, error.strerror or error)


def problems_found():
    texts = firmware_texts()
    problems = row_widths() + title_problems(texts) + footer_problems(texts)
    menus = read_table(TABLE)
    problems += conventions_problems(menus) + value_problems(menus)
    for menu in menus:
        if menu["from"] is None:
            problems.append("menu %s: no from line" % menu["title"])
            continue
        path, name = menu["from"]
        try:
            text = source(path)
        except OSError as error:
            problems.append("menu %s: %s" % (menu["title"], unreadable(error)))
            continue
        rows = strings_of_array(text, name)
        if rows is None:
            problems.append("menu %s: no array %s in %s" % (menu["title"], name, path))
        elif rows != menu["rows"]:
            problems.append(first_difference(menu["title"], "sim/scenarios/menus.txt",
                                             menu["rows"], path, rows))
    return problems


def main():
    try:
        problems = problems_found()
    except OSError as error:
        problems = [unreadable(error)]
    except ValueError as error:
        problems = [str(error)]
    for problem in problems:
        print(problem)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
