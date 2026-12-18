#!/usr/bin/env python3
"""The hardening of the workflows and the actions, held: python3 -B scripts/check_workflows.py

Every workflow in .github/workflows/ and every action in .github/actions/ is read for what
keeps a run of it from doing what someone else wants:

- every `uses:` names a local action or workflow (./...), or owner/repository[/path]@ the
  40 hex digits of a commit, with the version that commit is in a comment after it
  (`# v7.0.1`): a tag or a branch can be moved to other code, a commit cannot, and the
  comment is what Dependabot and a reader go by;
- a workflow has a `permissions:` block of its own, at the top, so that its token has what
  that block names and not the repository's default;
- every actions/checkout says `persist-credentials: false`, so that the token is not left
  in .git/config for every step after it;
- no workflow runs on `pull_request_target` or `workflow_run`, which run with a token that
  can write, and the secrets, on what a fork sent;
- no `run:` script has `${{ github.event... }}`, `${{ github.head_ref }}` or
  `${{ inputs... }}` in it: what someone else wrote - a title, a branch's name, an input -
  is pasted into the script before the shell reads it, and runs as a command. Such a value
  reaches a script through `env:`; a matrix value is the workflow's own and may stand in it.

The files are read a line at a time, without a YAML library, which CI's Python does not
have: a key, its value on its line and the lines indented below it. A `uses:` or a `run:`
written in a form this does not read is a finding of its own, as is a workflow without
`on:`. Exit status 1 with a line per finding, naming the file and the line. Run by
scripts/check.sh, rule 31; its tests are scripts/test_check_workflows.py (rule 13).
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORKFLOWS = (".github/workflows/*.yml", ".github/workflows/*.yaml")
ACTIONS = (".github/actions/*/action.yml", ".github/actions/*/action.yaml")

# A key of a block mapping, after the dashes of the list items it opens: its column is
# where the key starts, the value is what follows the colon on its line.
KEY = re.compile(r"""^(?P<lead>[ ]*(?:-[ ]+)*)(?P<key>[A-Za-z0-9_.-]+|"[^"]*"|'[^']*')[ ]*:"""
                 r"""(?:[ ]+(?P<value>.*?))?[ ]*$""")
COMMENT = re.compile(r"(?:^|[ \t])#.*$")
# uses: or run: anywhere in a line, as a key of a flow mapping would be: { uses: ... }.
NAMED = re.compile(r"(?:^|[\s{,\[-])(uses|run)[ ]*:")
# The value of a uses: key, quoted or not, and the comment after it.
USES = re.compile(r"""^(?P<quote>["']?)(?P<target>[^\s"'#]+)(?P=quote)"""
                  r"""(?:[ ]+#[ ]*(?P<comment>.*))?$""")
REMOTE = re.compile(r"^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+(?:/[^@\s]+)?@(?P<ref>[^@\s]+)$")
COMMIT = re.compile(r"^[0-9a-f]{40}$")
VERSION = re.compile(r"^v?[0-9]+(?:\.[0-9]+)*(?![\w.])")
EXPRESSION = re.compile(r"\$\{\{(.*?)\}\}", re.S)
# What an expression in a script may not reach. GitHub reads context names without regard
# to case; github.event_name is not github.event.
UNTRUSTED = re.compile(r"\bgithub\s*(?:\.\s*|\[\s*['\"])(?:event|head_ref)(?![\w-])"
                       r"|\binputs\s*[.\[]", re.I)
TRIGGERS = re.compile(r"\b(pull_request_target|workflow_run)\b")
NO_CREDENTIALS = re.compile(r"""^\s*persist-credentials\s*:\s*["']?false["']?\s*(?:#.*)?$""")


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def indent_of(line):
    return len(line) - len(line.lstrip(" "))


def skipped(line):
    return not line.strip() or line.lstrip().startswith("#")


def nodes(lines):
    """The keys of a file, in order: (line number, column, key, the value written on the
    key's line, the lines of the scalar below it). A key whose value is on its line, or is
    a block scalar's | or >, takes every line indented below it as that value, as YAML
    does; so does run:, which is always a script. Other keys have their children below
    them, read as keys in turn."""
    found = []
    index = 0
    while index < len(lines):
        line = lines[index]
        index += 1
        key = KEY.match(line)
        if skipped(line) or not key:
            continue
        number = index
        column = len(key.group("lead"))
        name = key.group("key").strip("\"'")
        value = key.group("value") or ""
        if value.startswith("#"):  # a comment, and no value
            value = ""
        scalar = []
        if value or name == "run":
            while index < len(lines) and (not lines[index].strip() or
                                          indent_of(lines[index]) > column):
                scalar.append(lines[index])
                index += 1
            while scalar and not scalar[-1].strip():  # the blank lines after it
                scalar.pop()
                index -= 1
        found.append((number, column, name, value, scalar))
    return found


def step_of(lines, number, column):
    """The lines of the list item - a step - that the key on line `number` at `column`
    belongs to."""
    start = number - 1
    while start > 0:
        key = KEY.match(lines[start])
        if key and "-" in key.group("lead") and len(key.group("lead")) == column:
            break
        if not skipped(lines[start]) and indent_of(lines[start]) < column:
            break
        start -= 1
    end = number
    while end < len(lines) and (not lines[end].strip() or indent_of(lines[end]) >= column):
        end += 1
    return lines[start:end]


def unread(path, lines, found):
    """A uses: or run: in a form nodes() does not take as a key: in a flow mapping."""
    findings = []
    inside = set()
    for number, _, _, _, scalar in found:
        inside.update(range(number + 1, number + 1 + len(scalar)))
    read_at = {(number, name) for number, _, name, _, _ in found}
    for number, line in enumerate(lines, 1):
        if number in inside or skipped(line):
            continue
        key = KEY.match(line)
        text = (key.group("value") or "") if key else line
        for name in NAMED.findall(COMMENT.sub("", text)):
            if key or (number, name) not in read_at:
                findings.append("%s:%d: a %s: this rule cannot read - write it as a key on "
                                "a line of its own" % (path, number, name))
    return findings


def uses_findings(path, lines, number, column, value, scalar):
    """What is wrong with one uses:, and with the checkout it names."""
    uses = USES.match(value) if all(skipped(line) for line in scalar) else None
    if not uses:
        return ["%s:%d: a uses: this rule cannot read: %s" %
                (path, number, value or "(on the lines below)")]
    target, comment = uses.group("target"), uses.group("comment") or ""
    if target.startswith("./"):
        return []
    findings = []
    remote = REMOTE.match(target)
    if not remote or not COMMIT.match(remote.group("ref")):
        findings.append("%s:%d: %s is not pinned to a commit: write the 40 hex digits of the "
                        "commit, and its version in a comment" % (path, number, target))
    elif not VERSION.match(comment):
        findings.append("%s:%d: %s has no version in a comment after it (# v1.2.3)" %
                        (path, number, target))
    if target.lower().startswith("actions/checkout@") and not any(
            NO_CREDENTIALS.match(line) for line in step_of(lines, number, column)):
        findings.append("%s:%d: actions/checkout without persist-credentials: false - the "
                        "token would stay in .git/config" % (path, number))
    return findings


def triggers(path, lines, number, value):
    """pull_request_target and workflow_run in the on: that starts on line `number`."""
    findings = []
    section = [(number, value)]
    for index in range(number, len(lines)):
        if not skipped(lines[index]) and indent_of(lines[index]) == 0:
            break
        section.append((index + 1, lines[index]))
    for index, line in section:
        for trigger in TRIGGERS.findall(COMMENT.sub("", line)):
            findings.append("%s:%d: runs on %s, with a token that can write, on what a fork "
                            "sent" % (path, index, trigger))
    return findings


def findings_of(path, text):
    """Every finding of one file; `path` says whether it is a workflow."""
    lines = text.splitlines()
    found = nodes(lines)
    findings = unread(path, lines, found)
    for number, column, name, value, scalar in found:
        if name == "uses":
            findings.extend(uses_findings(path, lines, number, column, value, scalar))
        elif name == "run":
            for expression in EXPRESSION.findall("\n".join([value] + scalar)):
                if UNTRUSTED.search(expression):
                    findings.append("%s:%d: ${{%s}} in a run: script - pass it through env: "
                                    "and use the variable" % (path, number, expression))
    if path.startswith(".github/workflows/"):
        top = {name: (number, value) for number, column, name, value, _ in found
               if column == 0}
        if "permissions" not in top:
            findings.append("%s: no permissions: block at the top - the token would have the "
                            "repository's default" % path)
        if "on" not in top:
            findings.append("%s: no on: at the top that this rule can read" % path)
        else:
            findings.extend(triggers(path, lines, *top["on"]))
    return findings


def check(read=read):
    """Every finding of every workflow and action, a line each: `read` gives a file's text
    by its path from the repository's root (the tests plant findings through it)."""
    paths = []
    for pattern in WORKFLOWS + ACTIONS:
        paths += sorted(os.path.relpath(path, ROOT).replace(os.sep, "/")
                        for path in glob.glob(os.path.join(ROOT, pattern)))
    if not paths:
        return ["no workflow or action found under .github/"]
    findings = []
    for path in paths:
        findings.extend(findings_of(path, read(path)))
    return findings


def main():
    findings = check()
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
