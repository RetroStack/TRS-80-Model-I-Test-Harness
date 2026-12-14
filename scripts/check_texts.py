#!/usr/bin/env python3
"""The firmware's texts against docs/conventions.md, sections 2.1 and 2.5.

Every string literal of M1TestHarness/, read as check_log.py reads them - comments skipped,
adjacent literals joined - is a text someone reads: a screen's sentence, a title, a menu
row, a footer, a log line. Each is held to

  - the table of words in section 2.1: none of the words of its "Not" column, matched
    case-sensitively and whole - a letter, a digit or "_" before or after it makes it part
    of another word, so the library's identifiers (Model1, M1Shield) are not "Model 1" or
    "M1", and a line's name followed by its "*" (TEST*) is the right name. A pair written
    "Active/Inactive" is two words; "on/off" is one;
  - section 2.5: no sentence ends in "!".

Not checked, as sections 2.1 and 2.5 allow or as no script can tell: "EI", which the table
allows where a column is too narrow; "key" and "button", whose right word depends on what
they name; the marks "*" and ">"; and the three dots that end a step in progress. Nor the
generated files (scripts/generated.sha256, the packed texts of rule 23) or the paths of an
#include. A use that the rules cannot tell from a wrong one is named in ALLOWED, with why.

Exit status 1 with path:line and what was found, one line each. Run by scripts/check.sh,
rule 26; its own tests are scripts/test_check_texts.py (rule 13).
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "texts"))
import check_log  # noqa: E402  its literal parser
import gen_texts  # noqa: E402  the packed texts it writes

ROOT = check_log.ROOT
# Words of the table's "Not" column that are not checked (above).
NOT_CHECKED = {"EI", "key", "button", "*", ">"}
# (path, word or "!", a piece of the text, why): a text that is right as it is.
ALLOWED = (
    ("M1TestHarness/screens/cassette/CassetteSongData.cpp", "!", "Oh! Susanna",
     "the song's title, as Stephen Foster wrote it; no sentence ends there"),
)
QUOTED = 70  # characters of a text a finding quotes
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"[^"\n]*"', re.MULTILINE)
SENTENCE_END = re.compile(r"!(?=\s|$)")


def table_words(conventions):
    """(word, what to write instead) for each word of the "Not" column of the table in
    section 2.1 of the conventions' text, but those NOT_CHECKED; a word of two rows is
    given both ("Active": "HIGH, LOW, Float" or "On, Off")."""
    start = conventions.find("### 2.1 Words")
    end = conventions.find("### 2.2", start)
    words = {}
    if start < 0 or end < 0:
        return []
    for line in conventions[start:end].splitlines():
        cells = [cell.strip() for cell in line.split("|")[1:-1]]
        if len(cells) != 3 or cells[0] in ("Write", "---"):
            continue
        write = cells[0].replace("`", "")
        for item in cells[1].split(","):
            item = item.strip().strip("`")
            pair = re.fullmatch(r"([A-Z][a-z]+)/([A-Z][a-z]+)", item)
            for word in pair.groups() if pair else (item,):
                if word and word not in NOT_CHECKED:
                    words[word] = words[word] + '" or "' + write if word in words else write
    return list(words.items())


def pattern(word):
    """The word, matched whole: not where a letter, digit or "_" continues it, nor, after
    it, a "*" - TEST* is the line's name, TEST is not."""
    before = r"(?<![A-Za-z0-9_])" if word[0].isalnum() else ""
    after = r"(?![A-Za-z0-9_*])" if word[-1].isalnum() else ""
    return re.compile(before + re.escape(word) + after)


def unescaped(literal):
    """The text a literal stands for: "\\n" a line break, "\\"" a quote."""
    return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)),
                  literal)


def file_findings(rel, source, words):
    """(word, text, finding) for each text of one source that breaks a rule above."""
    source = INCLUDE.sub(lambda m: " " * len(m.group(0)), source)
    patterns = [(word, write, pattern(word)) for word, write in words]
    found = []
    for at, literal in check_log.literal_spans(source):
        spot = "%s:%d" % (rel, source.count("\n", 0, at) + 1)
        text = unescaped(literal)
        quoted = literal if len(literal) <= QUOTED else literal[:QUOTED - 3] + "..."
        for word, write, match in patterns:
            if match.search(text):
                found.append((word, literal, '%s: "%s", where conventions 2.1 writes "%s": "%s"'
                              % (spot, word, write, quoted)))
        if SENTENCE_END.search(text):
            found.append(("!", literal, '%s: a sentence ends in "!" (conventions 2.5): "%s"' %
                          (spot, quoted)))
    return found


def generated():
    """The firmware's generated files, which are not read."""
    files = {gen_texts.HEADER, gen_texts.TABLES}
    with open(os.path.join(ROOT, "scripts", "generated.sha256"), encoding="ascii") as handle:
        for line in handle:
            fields = line.split()
            if len(fields) == 2 and fields[1].startswith("M1TestHarness/"):
                files.add(fields[1])
    return files


def findings(files, words, allowed=ALLOWED):
    """Every finding of the sources {path: text}, but those allowed; and each entry of
    `allowed` that allows nothing, so that none stays once its text has gone."""
    out = []
    used = set()
    for rel in sorted(files):
        for word, literal, finding in file_findings(rel, files[rel], words):
            entry = next((a for a in allowed if a[:2] == (rel, word) and a[2] in literal), None)
            if entry is None:
                out.append(finding)
            else:
                used.add(entry)
    for entry in allowed:
        if entry not in used:
            out.append('%s: ALLOWED in check_texts.py lets "%s" stand in "%s", and no text '
                       'there has it now: take the entry out' % entry[:3])
    return out


def main():
    words = table_words(check_log.read("docs/conventions.md"))
    if not words:
        print("docs/conventions.md: no table of words in section 2.1")
        return 1
    skip = generated()
    files = {}
    for path in check_log.sources():
        rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
        if rel not in skip:
            files[rel] = check_log.read(rel)
    if not any(check_log.literals(text) for text in files.values()):
        print("no string literal found in M1TestHarness: check_texts.py reads none")
        return 1
    found = findings(files, words)
    for finding in found:
        print(finding)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
