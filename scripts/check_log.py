#!/usr/bin/env python3
"""The serial log against docs/conventions.md, section 3, and the scenarios against the log.

  - every line the firmware writes starts with a tag of the table in section 3.1 (a tag
    written as %S comes from a variable: the RAM suites' and viewers' DRAM, VRAM, EI RAM);
  - RESULT is followed by a verdict - PASS, FAIL, INCONCLUSIVE, SKIPPED, ABORTED, or %S, a
    verdict word chosen at run time - except where section 3.1 names the exception;
  - a scenario that expects a verdict says at which level it is written: "[ERR ] DRAM:
    RESULT FAIL", not "DRAM: RESULT FAIL";
  - a scenario refuses (`refuse`, `never`) only a text that the firmware can write: a piece
    of what one of its format strings in M1TestHarness/ can print, with at least three of
    its characters taken from the format itself (a conversion stands for any value); or a
    level alone ("[ERR", every line written at it), or a level and then such a text
    ("[INFO] Bus: ..."); or a line of the library (LIBRARY_LINES), a screen opening naming
    a title the firmware has ("opening screen 'Bus Check'"), or the start of one of its
    lines where it takes the bus (LIBRARY_TAKEOVER). Reword a line or rename a
    screen, and the refusal of its old words fails here instead of passing for ever. A text
    put together from several strings at run time is named in REFUSED_COMPOSED, with where
    it comes from.

A step marked "oled", which the bench takes on the OLED images only, is held to the same.

Exit status 1 with a line per finding. Run by scripts/check.sh, rule 20.
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

VERDICTS = ("PASS", "FAIL", "INCONCLUSIVE", "SKIPPED", "ABORTED", "%S")
# The one RESULT without a verdict (conventions 3.1).
RESULT_WITHOUT_VERDICT = ("Target: RESULT proposed=",)
LEVELS = ("[INFO] ", "[WARN] ", "[ERR ] ")
# Every level a line of the library's loggers can start with (ILogger.cpp at the pin).
LEVEL_TAGS = ("[DBUG] ",) + LEVELS
# What a scenario may refuse although no string of the firmware holds it whole: a text
# composed at run time, and where it comes from.
REFUSED_COMPOSED = {
    "Ledger: hardware detection,": 'globals.cpp "Ledger: %S, %u probes", with F("hardware detection")',
}
# Lines the TRS-80 Model I library writes, which scenarios use to follow the screens: a
# screen opening ("M1Shield: loop(): opening screen 'Main Menu'") and a menu row activated
# ("MenuScreen[Main Menu]: actionTaken(): item 12 'About' activated", a debug line).
LIBRARY_LINES = ("opening screen '", "MenuScreen[")
OPENING_SCREEN = LIBRARY_LINES[0]
# The library's lines where it takes the bus, as Model1.cpp writes them at the pin (2.2.1): a
# debug line before it asserts TEST*, and an [ERR ] line when TEST* does not read LOW 5 us
# later, both before the harness's "Bus: not taken". A scenario may refuse a piece of one -
# the library never asked to take a bus that TEST* held LOW - from its tag on.
LIBRARY_TAKEOVER = (
    "Model1: activateTestSignal(): taking the bus",
    "Model1: activateTestSignal(): TEST* does not read low after 5 us, so another device "
    "drives it high; TEST* released, bus not taken",
)
CONVERSION = re.compile(r"%[-0-9.]*l?[sSuUdxXc]")
LOG_CALL = re.compile(r'(?:logger\.(?:info|warn|err)F|LOG_DEBUG)\(\s*F\(\s*"((?:[^"\\]|\\.)*)"'
                      r'|\blog(?:Info|Warn|Err)\(\s*TX\(\s*"((?:[^"\\]|\\.)*)"')
# Calls whose arguments after the format are read by printf: a packed text (TX()) there
# prints its packed bytes. The packed log calls refuse one when they compile.
PRINTF_CALL = re.compile(r"\b(?:(?:info|warn|err|debug)F|v?sn?printf(?:_P)?|LOG_DEBUG)\(")
LEDGER_PUT = re.compile(r'_put\(\s*Level::\w+,\s*LEDGER_P\(\s*"((?:[^"\\]|\\.)*)"')
# A step, also one marked "oled" (taken on the OLED images only, sim/bench.cpp).
STEP = re.compile(r'^(?:oled\s+)?(expect|wait|refuse|never)\s+"((?:[^"\\]|\\.)*)"')


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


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
    found = []
    current = None  # the literal being joined, or None
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            i = text.find("\n", i)
            i = n if i < 0 else i
        elif text.startswith("/*", i):
            i = text.find("*/", i + 2)
            i = n if i < 0 else i + 2
        elif c == "'":
            end = i + 1
            while end < n and text[end] != "'":
                end += 2 if text[end] == "\\" else 1
            i = end + 1
        elif c == '"':
            end = i + 1
            while end < n and text[end] != '"':
                end += 2 if text[end] == "\\" else 1
            current = (current or "") + text[i + 1:end]
            i = end + 1
        elif c.isspace():
            i += 1
        elif current is not None and text.startswith("LEDGER_FS", i):
            current += "%S"
            i += len("LEDGER_FS")
        else:
            if current is not None:
                found.append(current)
                current = None
            i += 1
    if current is not None:
        found.append(current)
    return found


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


def refusable(text, formats):
    """A text the firmware can write (see the module's description). After a tag the words
    have to come from a format, not from the value of a conversion - or be the words of a
    string of their own, handed to one: "Ledger: not explained"."""
    tag = re.match(r"[A-Z][A-Za-z0-9]*(?: RAM| Writes)?: ", text)
    skip = tag.end() if tag else 0
    if any(printable_by(tokens, text, skip) for tokens in formats):
        return True
    rest = text[skip:]
    return bool(tag) and len(rest) >= 3 and any(printable_by(tokens, rest) for tokens in formats)


def refusal_problem(text, formats, strings):
    """Why a scenario cannot refuse `text` (see the module's description), or None.
    `strings` are the firmware's string literals, whole: a screen's title is one."""
    level = next((tag for tag in LEVEL_TAGS if text.startswith(tag)), None)
    if level:
        rest = text[len(level):]
        return refusal_problem(rest, formats, strings) if rest else None
    if text.startswith("["):
        if len(text) >= 4 and any(tag.startswith(text) for tag in LEVEL_TAGS):
            return None  # a level alone: "[ERR"
        return "which no level of the library starts with (%s)" % ", ".join(
            '"%s"' % tag.rstrip() for tag in LEVEL_TAGS)
    if text in REFUSED_COMPOSED:
        return None
    if text.startswith("Model1: "):
        if not any(line.startswith(text) for line in LIBRARY_TAKEOVER):
            return "which no line of the library where it takes the bus starts with"
        return None
    if text.startswith(OPENING_SCREEN):
        title, closed, after = text[len(OPENING_SCREEN):].partition("'")
        if after:
            return "but the library's line ends with the title's closing quote"
        if not (title in strings if closed else
                any(string.startswith(title) for string in strings)):
            return "but no screen of the firmware has the title '%s'" % title
        return None
    if text.startswith(LIBRARY_LINES) or refusable(text, formats):
        return None
    return "which no format of the firmware prints"


def call_text(text, open_paren):
    """The text of a call's arguments, from its opening parenthesis to the closing one,
    with its string literals blanked."""
    depth, i, out = 0, open_paren, []
    while i < len(text):
        c = text[i]
        if c in "\"'":
            end = i + 1
            while text[end] != c:
                end += 2 if text[end] == "\\" else 1
            out.append(c + " " * (end - i - 1) + c)
            i = end + 1
            continue
        out.append(c)
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                break
        i += 1
    return "".join(out)


def main():
    findings = []
    tags = table_tags()
    formats = set()
    calls = 0
    for path in sources():
        rel = os.path.relpath(path, ROOT)
        text = read(rel)
        formats.update(literals(text))
        for match in PRINTF_CALL.finditer(text):
            if "TX(" in call_text(text, match.end() - 1):
                line = text.count("\n", 0, match.start()) + 1
                findings.append("%s:%d: a packed text (TX) among the arguments of %s: it prints "
                                "its packed bytes; F() it" % (rel, line, match.group(0)[:-1]))
        for pattern in (LOG_CALL, LEDGER_PUT):
            for match in pattern.finditer(text):
                calls += 1
                fmt = match.group(1) if match.group(1) is not None else match.group(2)
                if fmt == "%s":
                    continue  # a line the ledger's LineWriter wrote: checked at its formats
                line = text.count("\n", 0, match.start()) + 1
                where = "%s:%d" % (rel, line)
                if fmt.startswith("%S: "):
                    tag = None  # from a variable
                else:
                    head = re.match(r"([A-Z][A-Za-z0-9]*(?: RAM| Writes)?): ", fmt)
                    if not head:
                        findings.append('%s: "%s" starts with no tag' % (where, fmt))
                        continue
                    tag = head.group(1)
                    if tag not in tags:
                        findings.append("%s: tag %s is not in conventions 3.1" % (where, tag))
                at = fmt.find("RESULT ")
                if at >= 0 and not fmt.startswith(RESULT_WITHOUT_VERDICT):
                    after = fmt[at + len("RESULT "):]
                    if not after.startswith(VERDICTS):
                        findings.append('%s: "%s": RESULT without a verdict' % (where, fmt))
    if calls == 0:
        findings.append("no log call found in M1TestHarness: the patterns of check_log.py no "
                        "longer match the firmware's")
    # Each string whole, and each of a list packed with \0 between them (LedgerLog.h's
    # area names, the titles of Bus Check and HW Detection).
    strings = {piece for fmt in formats for piece in fmt.split("\\0") if piece}
    formats = [tokens_of(fmt) for fmt in formats if len(fmt) >= 3]
    for path in sorted(glob.glob(os.path.join(ROOT, "sim", "scenarios", "*", "*.scn"))):
        rel = os.path.relpath(path, ROOT)
        for number, line in enumerate(read(rel).splitlines(), 1):
            step = STEP.match(line)
            if not step:
                continue
            verb, text = step.groups()
            where = "%s:%d" % (rel, number)
            if verb in ("expect", "wait"):
                verdict = re.search(r"RESULT (PASS|FAIL|INCONCLUSIVE|SKIPPED|ABORTED)", text)
                if verdict and not text.startswith(LEVELS):
                    findings.append('%s: "%s": a verdict expected without its level' %
                                    (where, text))
            else:
                problem = refusal_problem(text, formats, strings)
                if problem:
                    findings.append('%s: refuses "%s", %s' % (where, text, problem))
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
