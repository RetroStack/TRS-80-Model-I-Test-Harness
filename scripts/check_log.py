#!/usr/bin/env python3
"""The serial log against docs/conventions.md, section 3, and the scenarios against the log.

Every format the firmware writes a line from is found where it is handed to a log call -
logInfo, logWarn, logErr and logByOutcome, Globals.logger's infoF, warnF, errF and debugF,
LOG_DEBUG, the ledger's lines (LineWriter's _put in LedgerLog.h), the takeover's lines
(logPacked with its level in BusScope.cpp), and a function of the firmware's own that
passes the format it is given on to one of them (KeyboardTester's _logRow) - as the F(),
TX() or LEDGER_P() text there; each arm of a choice
(`cond ? F("a") : F("b")`); or the text a name is given in the same function
(`const __FlashStringHelper* format = F("...")`). Each one:

  - starts with a tag of the table in section 3.1 (a tag written as %S comes from a
    variable: the RAM suites' and viewers' DRAM, VRAM, EI RAM);
  - follows RESULT with a verdict - PASS, FAIL, INCONCLUSIVE, SKIPPED, ABORTED, or %S, a
    verdict word chosen at run time - except where section 3.1 names the exception;
  - writes a verdict that it names at the verdict's level (section 3.2): PASS at info,
    INCONCLUSIVE at warning, FAIL and SKIPPED at error, ABORTED at warning or error;
  - is at most 100 characters long with every value as short as it can be: a %S or %s
    empty, a number one digit, %04X four (section 3.3) - the ledger's evidence and map
    lines excepted (section 3.1);
  - has no packed text (TX()) among the arguments after it, which printf would print as
    its packed bytes: logInfo, logWarn, logErr and logByOutcome refuse one when they
    compile, Globals.logger's calls, logPacked and the snprintf family do not.

A format whose text cannot be found - a name given no F() or TX() text in its function, the
result of a call - is a finding too: write the text at the call, or in a name there.

And the scenarios against the log:

  - a scenario that expects a verdict says at which level it is written: "[ERR ] DRAM:
    RESULT FAIL", not "DRAM: RESULT FAIL";
  - a scenario expects (`expect`, `wait`), counts (`atmost`) or refuses (`refuse`, `never`)
    only a text that the firmware can write: a piece of what one of its format strings in
    M1TestHarness/ can print, with at least three of its characters taken from the format
    itself (a conversion stands for any value); or a level alone ("[ERR", every line
    written at it), or a level and then such a text ("[INFO] Bus: ..."); or a line of the
    library the bench follows the screens by (library_lines(), read from the bench), a
    screen opening naming a title the firmware has ("opening screen 'Bus Check'"), or the
    start of one of its lines where it takes or gives back the bus (LIBRARY_TAKEOVER).
    Reword a line or rename a screen, and the refusal of its old words fails here instead
    of passing for ever, and the expectation of them here instead of only in the run of its
    scenario. A text put together from several strings at run time is named in
    REFUSED_COMPOSED, or for an expectation in EXPECTED_COMPOSED, with where it comes from.

A step marked "oled", which the bench takes on the OLED images only, is held to the same.
A step's text is read as the bench reads it (sim/bench.cpp, words()): \" a quote, \\ a
backslash.

Exit status 1 with a line per finding. Run by scripts/check.sh, rule 20; its own tests are
scripts/test_check_log.py (rule 13).
"""

import functools
import glob
import os
import re
import sys

import c_source

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

VERDICTS = ("PASS", "FAIL", "INCONCLUSIVE", "SKIPPED", "ABORTED", "%S")
# A verdict written out, as a scenario expects one.
WRITTEN_VERDICT = re.compile(r"RESULT (%s)" % "|".join(
    re.escape(verdict) for verdict in VERDICTS if verdict != "%S"))
# The one RESULT without a verdict (conventions 3.1).
RESULT_WITHOUT_VERDICT = ("Target: RESULT proposed=",)
LEVELS = ("[INFO] ", "[WARN] ", "[ERR ] ")
# Every level a line of the library's loggers can start with (ILogger.cpp at the pin).
LEVEL_TAGS = ("[DBUG] ",) + LEVELS
# The level a verdict that a format names is written at (conventions 3.2): what
# logByOutcome() writes each outcome at; the bus not available, a range refused, a size
# not set - the harness could not do what was asked - at error; a run stopped by the
# operator at warning, one stopped by a fault (Bus Check at TEST*) at error.
VERDICT_LEVELS = {
    "PASS": {"INFO"},
    "INCONCLUSIVE": {"WARN"},
    "FAIL": {"ERR"},
    "SKIPPED": {"ERR"},
    "ABORTED": {"WARN", "ERR"},
}
# Conventions 3.3: at most 100 characters, and the two kinds of ledger line that are longer
# (3.1): the evidence a replay computes the ledger from, and a board's map link.
LONGEST_LINE = 100
LONGER_LINES = ("Ledger: evidence ", "Ledger: map ")
# What a scenario may refuse although no string of the firmware holds it whole: a text
# composed at run time, and where it comes from.
REFUSED_COMPOSED = {
    "Ledger: hardware detection,": 'globals.cpp "Ledger: %S, %u probes", with F("hardware detection")',
    "Ledger: Keyboard,": 'globals.cpp "Ledger: %S, %u probes", with F("Keyboard")',
}
# What a scenario may expect although no string of the firmware holds it whole: the start
# of a text composed at run time, as a pattern, and where it comes from.
EXPECTED_COMPOSED = {
    r"Ledger: [A-Z ]+: ": "LedgerLog.h: a state's heading from its list, then the parts in it",
    r"Ledger: map https://": "MapLink.h: the board map's link, written a character at a time",
    r"Ledger: bridged ": "LedgerLog.h bridgedLine(): the pairs of lines Bus Check found, by "
                         "their names (BridgedLines.h)",
    r"Cassette: [A-Z][a-z]+(?: [a-z-]+)* (?:PASS|FAIL|NO ANSWER)\b":
        'CassetteTestSuiteConsole.cpp "Cassette: %S %S: %s": a step\'s name and its word',
    r"[0-9A-F]{4}:(?: [0-9A-F]{2})+$": "MemoryViewer.h formatDumpLine(): a dump's line, its "
                                       "address and its bytes",
    r"opening screen 'Scope [0-9]+/": 'SignalOscilloscope.cpp "Scope %u/%u": the title of a '
                                      "page of the oscilloscope, in RAM",
}
# Lines the TRS-80 Model I library writes, which the bench follows the screens by, as the
# bench's sources name them: a screen opening ("M1Shield: loop(): opening screen 'Main
# Menu'") and a menu row activated ("MenuScreen[Main Menu]: actionTaken(): item 12 'About'
# activated", a debug line).
LIBRARY_LINES = (("sim/LogRules.h", "OPENING_SCREEN"), ("sim/bench.cpp", "MENU_SELECTION"))
# The library's lines where it takes the bus, as Model1.cpp writes them at the pin (2.2.1): a
# debug line before it asserts TEST*, and an [ERR ] line when TEST* does not read LOW 5 us
# later, both before the harness's "Bus: not taken"; and the debug line once it has given the
# bus back. A scenario may refuse a piece of one - the library never asked to take a bus that
# TEST* held LOW - or expect one, from its tag on.
LIBRARY_TAKEOVER = (
    "Model1: activateTestSignal(): taking the bus",
    "Model1: activateTestSignal(): TEST* does not read low after 5 us, so another device "
    "drives it high; TEST* released, bus not taken",
    "Model1: deactivateTestSignal(): bus released",
)
CONVERSION = re.compile(r"%[-0-9.]*l?[sSuUdxXc]")
# The calls that write a line: which argument is the format, and the level the line is
# written at - None where an argument chooses it (LEVEL_WORDS).
CALLS = {
    "infoF": (0, "INFO"),
    "warnF": (0, "WARN"),
    "errF": (0, "ERR"),
    "debugF": (0, "DBUG"),
    "LOG_DEBUG": (0, "DBUG"),
    "logInfo": (0, "INFO"),
    "logWarn": (0, "WARN"),
    "logErr": (0, "ERR"),
    "logByOutcome": (1, None),
}
# Calls that write a line in one file only: the ledger's LineWriter (MapLink.h has a _put
# of its own, for a character of a link), and the takeover's lines, which call logPacked()
# itself (Log.h and Log.cpp hand it formats they are given).
CALLS_IN = {
    "_put": ("M1TestHarness/LedgerLog.h", 1, None),
    "logPacked": ("M1TestHarness/BusScope.cpp", 1, None),
}
# The level a level argument names: the outcome of logByOutcome(), a Ledger::Level, the
# logger's own level that logPacked() takes.
LEVEL_WORDS = {
    "TestOutcome::PASS": "INFO",
    "TestOutcome::INCONCLUSIVE": "WARN",
    "TestOutcome::FAIL": "ERR",
    "Level::INFO": "INFO",
    "Level::WARN": "WARN",
    "Level::ERR": "ERR",
    "ILogger::LOGGER_LEVEL_INFO": "INFO",
    "ILogger::LOGGER_LEVEL_WARN": "WARN",
    "ILogger::LOGGER_LEVEL_ERROR": "ERR",
}
# A text in flash for a format: F(), a packed TX(), and the ledger's LEDGER_P() (PSTR()).
FORMAT_TEXT = re.compile(r"\b(?:F|TX|LEDGER_P|PSTR)\s*\(")
# A parameter or a declared name in place of an argument: the call is a declaration or a
# definition, not a call.
DECLARATION = re.compile(r"(?:const\s+)?[\w:]+(?:\s*[*&]+\s*|\s+)(?:const\s+)?\w+|\.\.\.|__VA_ARGS__")
# The type of a name that holds a format.
FORMAT_TYPE = r"(?:const\s+)?(?:__FlashStringHelper\s*\*|PackedText|char\s*\*)\s*(?:const\s+)?"
# Calls whose arguments after the format are read by printf: a packed text (TX()) there
# prints its packed bytes. logInfo(), logWarn(), logErr() and logByOutcome() refuse one
# when they compile; these are checked here, and logByOutcome() after its format too.
PRINTF_CALL = re.compile(r"\b(?:(?:info|warn|err|debug)F|v?sn?printf(?:_P)?|LOG_DEBUG|"
                         r"logByOutcome)\(")
# A step, also one marked "oled" (taken on the OLED images only, sim/bench.cpp).
STEP = re.compile(r'^(?:oled\s+)?(expect|wait|refuse|never|atmost)\s+"((?:[^"\\]|\\.)*)"')
# What a finding says a step does with its text.
STEP_DOES = {"expect": "expects", "wait": "waits for", "refuse": "refuses", "never": "refuses",
             "atmost": "counts"}


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


@functools.lru_cache(maxsize=None)
def library_lines():
    """The start of each line of LIBRARY_LINES, read from the bench's source: a screen
    opening first. ValueError where a source no longer has its constant."""
    found = []
    for path, name in LIBRARY_LINES:
        match = re.search(r'\bconst char\* const %s = "([^"\\]*)";' % name, read(path))
        if not match:
            raise ValueError('%s: no const char* const %s = "..."; to read the line from'
                             % (path, name))
        found.append(match.group(1))
    return tuple(found)


def table_tags():
    text = read("docs/conventions.md")
    start = text.index("### 3.1 Lines")
    end = text.index("### 3.2 Levels")
    tags = set()
    for line in text[start:end].splitlines():
        if line.startswith("| `"):
            first = line.split("|")[1]
            tags.update(re.findall(r"`([^`]+)`", first))
    return tags


def sources():
    paths = sorted(glob.glob(os.path.join(ROOT, "M1TestHarness", "**", "*.*"), recursive=True))
    return [p for p in paths if p.endswith((".h", ".cpp", ".ino"))]


def literals(text):
    """The string literals of a C++ source, as the compiler sees them: comments and
    character literals skipped, adjacent literals joined, and the ledger's LEDGER_FS
    between two of them (a text in flash) written as the conversion it is."""
    return [literal for _, literal in literal_spans(text)]


def literal_spans(text):
    """literals(), each with the place in `text` of the quote that opens it."""
    found = []
    current = None  # the literal being joined, or None
    start = 0  # where it opens
    for kind, begin, end in c_source.parts(text):
        if kind == c_source.STRING:
            if current is None:
                start = begin
            current = (current or "") + text[begin + 1:end - 1]
        elif kind == c_source.CODE:
            i = begin
            while i < end:
                if text[i].isspace():
                    i += 1
                elif current is not None and text.startswith("LEDGER_FS", i):
                    current += "%S"
                    i += len("LEDGER_FS")
                else:
                    if current is not None:
                        found.append((start, current))
                        current = None
                    i += 1
        # A comment or a character literal between two literals does not part them.
    if current is not None:
        found.append((start, current))
    return found


def without_comments(text):
    """The source with each comment blanked, its line breaks kept: the places of what is
    left are those in the file."""
    return "".join(re.sub(r"[^\n]", " ", text[begin:end]) if kind == c_source.COMMENT
                   else text[begin:end] for kind, begin, end in c_source.parts(text))


def code_characters(text, start):
    """(place, character) of the code from `start` on: what is not in a comment or a
    literal."""
    for kind, begin, end in c_source.parts(text, start):
        if kind == c_source.CODE:
            for i in range(begin, end):
                yield i, text[i]


def arguments(text, open_paren):
    """The arguments of the call whose parenthesis opens at `open_paren`, split at the
    commas between them, each with its place in `text`; and the place after the closing
    parenthesis. None where the call does not end."""
    depth, start, found = 0, open_paren + 1, []
    for i, c in code_characters(text, open_paren):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                found.append((text[start:i].strip(), start))
                return found, i + 1
        elif c == "," and depth == 1:
            found.append((text[start:i].strip(), start))
            start = i + 1
    return None


def call_text(text, open_paren):
    """The text of a call's arguments, from its opening parenthesis to the closing one,
    with its string literals blanked."""
    depth, out = 0, []
    for kind, begin, end in c_source.parts(text, open_paren):
        if kind in (c_source.STRING, c_source.CHAR):
            out.append(text[begin] + " " * (end - begin - 2) + text[end - 1])
            continue
        for i in range(begin, end):
            out.append(text[i])
            if kind != c_source.CODE:
                continue
            if text[i] == "(":
                depth += 1
            elif text[i] == ")":
                depth -= 1
                if depth == 0:
                    return "".join(out)
    return "".join(out)


def texts_in(expression):
    """The F(), TX() and LEDGER_P() texts of an expression, each as the compiler joins it;
    None for one that is not a text alone (a macro beside its literals)."""
    found = []
    for match in FORMAT_TEXT.finditer(expression):
        parsed = arguments(expression, match.end() - 1)
        inside = parsed[0][0][0] if parsed and len(parsed[0]) == 1 else ""
        pieces = literals(inside)
        found.append(pieces[0] if len(pieces) == 1 and inside.startswith('"') else None)
    return found


def levels_of(expression):
    """The levels a level argument can name, or None where it is chosen at run time."""
    words = re.findall(r"\b(?:TestOutcome|Level|ILogger)::\w+", expression)
    if not words or any(word not in LEVEL_WORDS for word in words):
        return None
    leftover = re.sub(r"\b(?:TestOutcome|Level|ILogger)::\w+|\?|:", "", expression)
    if re.search(r"\b(?:TestOutcome|Level|ILogger)\b", leftover):
        return None
    return {LEVEL_WORDS[word] for word in words}


def function_start(text, at):
    """Where the function holding `at` starts, as clang-format lays a file out: after the
    last brace that closes something at the start of a line."""
    found = text.rfind("\n}", 0, at)
    return 0 if found < 0 else found + 2


def named_texts(text, name, at):
    """The texts the name `name` is given before `at` in its function - from its last
    declaration on, every assignment - or None when it is given none there. And the
    function `name` is a parameter of, with the parameter's place, if it is one."""
    start = function_start(text, at)
    region = text[start:at]
    declared = None
    for match in re.finditer(FORMAT_TYPE + re.escape(name) + r"\s*=(?!=)", region):
        declared = match.start()
    texts = []
    found = False
    for match in re.finditer(r"\b" + re.escape(name) + r"\s*=(?!=)", region):
        if declared is not None and match.start() < declared:
            continue
        end = statement_end(region, match.end())
        found = True
        texts.extend(texts_in(region[match.end():end]) or [None])
    if found:
        return texts, None
    parameter = None
    for match in re.finditer(FORMAT_TYPE + re.escape(name) + r"\s*[,)]", region):
        parameter = match.start()
    if parameter is None:
        return None, None
    # The parenthesis the parameter list opens with, and the function's name before it.
    depth, i = 0, parameter
    while i > 0:
        i -= 1
        if region[i] == ")":
            depth += 1
        elif region[i] == "(":
            if depth == 0:
                break
            depth -= 1
    function = re.search(r"(\w+)\s*$", region[:i])
    parsed = arguments(region, i)
    if not function or not parsed:
        return None, None
    index = max(k for k, (_, place) in enumerate(parsed[0]) if place <= parameter)
    return None, (function.group(1), index)


def statement_end(text, at):
    """The place of the semicolon that ends the statement going on at `at`."""
    depth = 0
    for i, c in code_characters(text, at):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == ";" and depth <= 0:
            return i
    return len(text)


def shortest(fmt):
    """The length of the shortest line a format can write: each conversion as short as its
    value can be written - %S and %s empty, a number one digit, or its width."""
    text = fmt.replace('\\"', '"').replace("\\\\", "\\").replace("%%", "%")
    length = 0
    at = 0
    for conversion in CONVERSION.finditer(text):
        length += conversion.start() - at
        width = re.match(r"%-?0?(\d*)", conversion.group(0)).group(1)
        least = 0 if conversion.group(0)[-1] in "sS" else 1
        length += max(least, int(width) if width else least)
        at = conversion.end()
    return length + len(text) - at


def log_calls(files):
    """Every log call in `files` (a path and its text each): its place ("file:line"), the
    name called, the texts its format can be, the levels it is written at (None: chosen
    at run time) and the arguments after the format. And the findings of the calls whose
    format cannot be read."""
    calls = dict((name, (index, level, None)) for name, (index, level) in CALLS.items())
    calls.update((name, (index, level, where)) for name, (where, index, level) in
                 CALLS_IN.items())
    found, findings, wrappers = [], [], {}
    pending = set(calls)
    while pending:
        pattern = re.compile(r"\b(%s)\s*\(" % "|".join(sorted(pending)))
        pending = set()
        for rel, text in sorted(files.items()):
            code = without_comments(text)
            for match in pattern.finditer(code):
                name = match.group(1)
                index, level, where = calls[name]
                if where is not None and where != rel:
                    continue
                if re.match(r"\s*#\s*define\b", code[code.rfind("\n", 0, match.start()) + 1:]):
                    continue
                parsed = arguments(code, match.end() - 1)
                line = code.count("\n", 0, match.start()) + 1
                spot = "%s:%d" % (rel, line)
                if parsed is None or len(parsed[0]) <= index:
                    findings.append("%s: %s() without its format" % (spot, name))
                    continue
                args = [arg for arg, _ in parsed[0]]
                fmt, place = parsed[0][index]
                if DECLARATION.fullmatch(fmt):
                    continue  # a declaration or definition of the call, not a call
                levels = {level} if level else levels_of(args[0])
                texts = texts_in(fmt)
                if not texts and re.fullmatch(r"\w+", fmt):
                    texts, forwarded = named_texts(code, fmt, place)
                    if forwarded is not None:
                        function, at = forwarded
                        if function not in calls:
                            # A function that hands its format on: its calls are log calls.
                            wrappers[function] = (at, levels)
                            calls[function] = (at, None, None)
                            pending.add(function)
                        continue
                if not texts or None in texts:
                    findings.append("%s: %s(): the format %s has no text here to check: write "
                                    "it in F() or TX() at the call, or in a name it is given "
                                    "in the function" % (spot, name, " ".join(fmt.split())))
                    continue
                if name in wrappers:
                    levels = wrappers[name][1]
                found.append((spot, name, texts, levels, args[index + 1:]))
    return found, findings


def format_findings(spot, fmt, levels, tags):
    """What a format breaks, written at `levels` (None: chosen at run time)."""
    findings = []
    if fmt == "%s":
        return findings  # a line formatted already, checked at its formats
    if not fmt.startswith("%S: "):
        head = re.match(r"([A-Z][A-Za-z0-9]*(?: RAM| Writes)?): ", fmt)
        if not head:
            return ['%s: "%s" starts with no tag' % (spot, fmt)]
        if head.group(1) not in tags:
            findings.append("%s: tag %s is not in conventions 3.1" % (spot, head.group(1)))
    at = fmt.find("RESULT ")
    if at >= 0 and not fmt.startswith(RESULT_WITHOUT_VERDICT):
        after = fmt[at + len("RESULT "):]
        verdict = next((word for word in VERDICTS if after.startswith(word)), None)
        if verdict is None:
            findings.append('%s: "%s": RESULT without a verdict' % (spot, fmt))
        elif verdict in VERDICT_LEVELS:
            wanted = VERDICT_LEVELS[verdict]
            if levels is None:
                findings.append('%s: "%s": a verdict written out, at a level chosen at run '
                                'time; write it at %s' % (spot, fmt, " or ".join(sorted(wanted))))
            elif not levels <= wanted:
                findings.append('%s: "%s": %s written at %s, not at %s (conventions 3.2)' % (
                    spot, fmt, verdict, " or ".join(sorted(levels - wanted)),
                    " or ".join(sorted(wanted))))
    if not fmt.startswith(LONGER_LINES) and shortest(fmt) > LONGEST_LINE:
        findings.append('%s: "%s": %d characters at the shortest, over %d (conventions 3.3)' % (
            spot, fmt, shortest(fmt), LONGEST_LINE))
    return findings


def source_findings(files, tags):
    """The findings of the log calls in `files` (a path and its text each), and the number
    of formats they were found with."""
    calls, findings = log_calls(files)
    checked = 0
    for spot, name, texts, levels, rest in calls:
        for fmt in texts:
            checked += 1
            findings.extend(format_findings(spot, fmt, levels, tags))
        if name in ("logByOutcome", "logPacked") and any("TX(" in arg for arg in rest):
            findings.append("%s: a packed text (TX) among the arguments of %s: it prints its "
                            "packed bytes; F() it" % (spot, name))
    for rel, text in sorted(files.items()):
        code = without_comments(text)
        for match in PRINTF_CALL.finditer(code):
            if match.group(0) == "logByOutcome(":
                continue  # its format is TX() or F(): checked after it, above
            if "TX(" in call_text(code, match.end() - 1):
                line = code.count("\n", 0, match.start()) + 1
                findings.append("%s:%d: a packed text (TX) among the arguments of %s: it prints "
                                "its packed bytes; F() it" % (rel, line, match.group(0)[:-1]))
    return sorted(set(findings), key=findings.index), checked


def tokens_of(fmt):
    """A format as characters, and None for a conversion: any value."""
    tokens = []
    at = 0
    for conversion in CONVERSION.finditer(fmt):
        tokens.extend(fmt[at:conversion.start()].replace('\\"', '"'))
        tokens.append(None)
        at = conversion.end()
    tokens.extend(fmt[at:].replace('\\"', '"'))
    return tokens


def printable_by(tokens, text, skip=0):
    """Whether `text` is a piece of what the format can print, three of its characters at
    least matched by the format's own - not counting its first `skip`, the tag."""
    goal = len(text)
    for start in range(len(tokens)):
        if tokens[start] is not None and tokens[start] != text[0]:
            continue
        stack = [(start, 0, 0)]
        seen = set()
        while stack:
            k, i, literal = stack.pop()
            if i == goal:
                if literal >= 3:
                    return True
                continue
            if k == len(tokens) or (k, i, min(literal, 3)) in seen:
                continue
            seen.add((k, i, min(literal, 3)))
            token = tokens[k]
            if token is None:
                for end in range(i, goal + 1):
                    stack.append((k + 1, end, literal))
            elif token == text[i]:
                stack.append((k + 1, i + 1, literal + (1 if i >= skip else 0)))
    return False


def printable(text, formats):
    """A text the firmware can write (see the module's description). After a tag the words
    have to come from a format, not from the value of a conversion - or be the words of a
    string of their own, handed to one: "Ledger: not explained"."""
    tag = re.match(r"[A-Z][A-Za-z0-9]*(?: RAM| Writes)?: ", text)
    skip = tag.end() if tag else 0
    if any(printable_by(tokens, text, skip) for tokens in formats):
        return True
    rest = text[skip:]
    return bool(tag) and len(rest) >= 3 and any(printable_by(tokens, rest) for tokens in formats)


def text_problem(text, formats, strings, expected=False):
    """Why a scenario cannot refuse `text` (see the module's description), or None; or
    expect it, with `expected`. `strings` are the firmware's string literals, whole: a
    screen's title is one."""
    level = next((tag for tag in LEVEL_TAGS if text.startswith(tag)), None)
    if level:
        rest = text[len(level):]
        return text_problem(rest, formats, strings, expected) if rest else None
    if text.startswith("["):
        if len(text) >= 4 and any(tag.startswith(text) for tag in LEVEL_TAGS):
            return None  # a level alone: "[ERR"
        return "which no level of the library starts with (%s)" % ", ".join(
            '"%s"' % tag.rstrip() for tag in LEVEL_TAGS)
    if text in REFUSED_COMPOSED:
        return None
    if expected and any(re.match(pattern, text) for pattern in EXPECTED_COMPOSED):
        return None
    if text.startswith("Model1: "):
        if not any(line.startswith(text) for line in LIBRARY_TAKEOVER):
            return "which no line of the library where it takes or gives back the bus starts with"
        return None
    opening = library_lines()[0]
    if text.startswith(opening):
        title, closed, after = text[len(opening):].partition("'")
        if after:
            return "but the library's line ends with the title's closing quote"
        if not (title in strings if closed else
                any(string.startswith(title) for string in strings)):
            return "but no screen of the firmware has the title '%s'" % title
        return None
    if text.startswith(library_lines()) or printable(text, formats):
        return None
    return "which no format of the firmware prints"


def scenario_findings(rel, scenario, formats, strings):
    """The findings of the steps of the scenario `rel`, whose text is `scenario`."""
    findings = []
    for number, line in enumerate(scenario.splitlines(), 1):
        step = STEP.match(line)
        if not step:
            continue
        verb, text = step.groups()
        # As the bench reads it: \" a quote, \\ a backslash, any other backslash itself.
        text = re.sub(r'\\(["\\])', r"\1", text)
        where = "%s:%d" % (rel, number)
        expected = verb in ("expect", "wait")
        if expected:
            verdict = WRITTEN_VERDICT.search(text)
            if verdict and not text.startswith(LEVELS):
                findings.append('%s: "%s": a verdict expected without its level' % (where, text))
        problem = text_problem(text, formats, strings, expected)
        if problem:
            findings.append('%s: %s "%s", %s' % (where, STEP_DOES[verb], text, problem))
    return findings


def main():
    files = {}
    for path in sources():
        rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
        files[rel] = read(rel)
    findings, checked = source_findings(files, table_tags())
    if checked == 0:
        findings.append("no log call found in M1TestHarness: the patterns of check_log.py no "
                        "longer match the firmware's")
    formats = set()
    for text in files.values():
        formats.update(literals(text))
    # Each string whole, and each of a list packed with \0 between them (LedgerLog.h's
    # area names, the titles of Bus Check and HW Detection).
    strings = {piece for fmt in formats for piece in fmt.split("\\0") if piece}
    formats = [tokens_of(fmt) for fmt in formats if len(fmt) >= 3]
    try:
        library_lines()
    except OSError as error:
        findings.append("cannot read %s: %s" % (os.path.relpath(error.filename, ROOT),
                                                error.strerror))
    except ValueError as error:
        findings.append(str(error))
    else:
        for path in sorted(glob.glob(os.path.join(ROOT, "sim", "scenarios", "*", "*.scn"))):
            rel = os.path.relpath(path, ROOT)
            findings.extend(scenario_findings(rel, read(rel), formats, strings))
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
