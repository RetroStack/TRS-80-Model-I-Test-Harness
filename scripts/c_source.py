"""A C++ source in the parts the compiler reads it in: comments, character literals, string
literals, and the code between them.

The tools that read the firmware's sources walk them with this one scanner, so that they
agree on where a comment or a literal begins and ends, and a fix to it is made once:
scripts/check_log.py - its string literals, its log calls and their arguments, which
scripts/check_texts.py reads too - and scripts/texts/gen_texts.py, its TX() texts.

A comment runs from // to the end of its line, or from /* past the next */; a literal from
its quote past the next one that no backslash escapes. What does not end - a /* comment or a
literal at the end of the text - runs to the end of the text.
"""

import re

COMMENT = "comment"
CHAR = "char"
STRING = "string"
CODE = "code"

# Where a comment or a literal can begin.
OPENING = re.compile(r"/[/*]|[\"']")


def parts(text, start=0):
    """(kind, start, end) of each part of `text` from `start` on, in order: a COMMENT, a CHAR
    or a STRING literal with its quotes, or the CODE between them. Read as they are asked
    for: a caller that has found what it wants stops reading there. `start` is in code."""
    n = len(text)
    i = start
    while i < n:
        found = OPENING.search(text, i)
        at = found.start() if found else n
        if at > i:
            yield CODE, i, at
        if not found:
            return
        opening = found.group(0)
        if opening == "//":
            end = text.find("\n", at)
            kind, end = COMMENT, n if end < 0 else end
        elif opening == "/*":
            end = text.find("*/", at + 2)
            kind, end = COMMENT, n if end < 0 else end + 2
        else:
            end = at + 1
            while end < n and text[end] != opening:
                end += 2 if text[end] == "\\" else 1
            kind, end = STRING if opening == '"' else CHAR, min(end + 1, n)
        yield kind, at, end
        i = end


def code_after(text, start):
    """The place of the first character from `start` on that is neither a blank nor in a
    comment: code, or the quote that opens a literal. The text's length where there is
    none."""
    for kind, begin, end in parts(text, start):
        if kind == COMMENT:
            continue
        if kind != CODE:
            return begin
        for i in range(begin, end):
            if not text[i].isspace():
                return i
    return len(text)
