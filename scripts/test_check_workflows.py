#!/usr/bin/env python3
"""Tests of check_workflows.py: python3 -B scripts/test_check_workflows.py

Rule 31 reads the workflows and the actions as text. A workflow and an action written as
the repository's are, and the forms of YAML they may take, pass; each snippet that breaks
one of the rule's demands fails for that reason, at its line. And each break planted in the
repository's own files is named in the file it is planted in, beside whatever the rule finds
in the files as they are.
"""

import os
import sys
import textwrap
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_workflows  # noqa: E402

AS_THEY_ARE = check_workflows.check()
SHA = "3d3c42e5aac5ba805825da76410c181273ba90b1"
WORKFLOW = ".github/workflows/test.yml"
ACTION = ".github/actions/test/action.yml"

GOOD_WORKFLOW = """\
name: Test
on:
  push:
    branches: [main]
  pull_request:
permissions:
  contents: read
jobs:
  build:
    runs-on: ubuntu-24.04
    strategy:
      matrix:
        display: [ST7796, SH1106]
    steps:
      - uses: actions/checkout@%(sha)s # v7.0.1
        with:
          persist-credentials: false
      - name: Set up
        uses: ./.github/actions/test
      - name: Quoted, with a path
        uses: "actions/cache/restore@%(sha)s" # v6.1.0
      - name: Its title, through env
        env:
          TITLE: ${{ github.event.pull_request.title }}
          REF: ${{ github.head_ref }}
        if: github.event_name == 'pull_request'
        run: echo "$TITLE $REF"
      - name: A matrix value and the event's name in a script
        run: |
          echo "${{ matrix.display }} ${{ github.event_name }}"
          # uses: and run: in a script are its text
  call:
    uses: ./.github/workflows/build.yml
""" % {"sha": SHA}

GOOD_ACTION = """\
name: Test
description: >
  An action. A description that says uses: x@v4 is text.
inputs:
  ref:
    description: A commit
runs:
  using: composite
  steps:
    - uses: actions/checkout@%(sha)s # v7.0.1
      with:
        ref: ${{ inputs.ref }}
        persist-credentials: "false"
    - shell: bash
      env:
        REF: ${{ inputs.ref }}
      run: echo "$REF"
""" % {"sha": SHA}


def findings(text, path=WORKFLOW):
    return check_workflows.findings_of(path, textwrap.dedent(text))


def replaced(text, old, new):
    if text.count(old) != 1:
        raise AssertionError("the plant %r is not once in the snippet" % old)
    return text.replace(old, new)


class Good(unittest.TestCase):
    def test_a_workflow_written_as_the_repository_writes_them(self):
        self.assertEqual(findings(GOOD_WORKFLOW), [])

    def test_an_action_written_as_the_repository_writes_them(self):
        self.assertEqual(findings(GOOD_ACTION, ACTION), [])

    def test_the_repository_as_it_is(self):
        self.assertEqual(AS_THEY_ARE, [])


class Bad(unittest.TestCase):
    def assertFails(self, text, line, *words, path=WORKFLOW):
        found = findings(text, path)
        where = "%s:%d:" % (path, line) if line else path + ":"
        self.assertTrue(any(finding.startswith(where) and all(word in finding for word in words)
                            for finding in found), "%s %s: %s" % (where, words, found))

    def test_an_action_by_its_tag(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "checkout@%s # v7.0.1" % SHA, "checkout@v4"),
                         15, "actions/checkout@v4", "not pinned to a commit")

    def test_an_action_by_a_short_commit(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "checkout@%s" % SHA, "checkout@3d3c42e"),
                         15, "not pinned to a commit")

    def test_an_action_by_a_branch_in_an_action(self):
        self.assertFails(replaced(GOOD_ACTION, "checkout@%s # v7.0.1" % SHA, "checkout@main"),
                         10, "not pinned to a commit", path=ACTION)

    def test_a_container(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "./.github/actions/test",
                                  "docker://alpine:3.20"), 19, "not pinned to a commit")

    def test_a_commit_without_its_version(self):
        self.assertFails(replaced(GOOD_WORKFLOW, '%s" # v6.1.0' % SHA, '%s"' % SHA), 21,
                         "no version in a comment")
        self.assertFails(replaced(GOOD_WORKFLOW, '%s" # v6.1.0' % SHA, '%s" # latest' % SHA),
                         21, "no version in a comment")

    def test_a_uses_in_a_flow_mapping(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "      - name: Set up\n        uses: "
                                  "./.github/actions/test\n",
                                  "      - { uses: actions/checkout@v4 }\n"), 18, "cannot read")

    def test_no_permissions_at_the_top(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "permissions:\n  contents: read\n", ""), 0,
                         "no permissions")

    def test_permissions_only_for_a_job(self):
        text = replaced(GOOD_WORKFLOW, "permissions:\n  contents: read\n", "")
        text = replaced(text, "    runs-on: ubuntu-24.04\n",
                        "    runs-on: ubuntu-24.04\n    permissions:\n      contents: read\n")
        self.assertFails(text, 0, "no permissions")

    def test_a_checkout_that_keeps_the_token(self):
        without = replaced(GOOD_WORKFLOW, "        with:\n          persist-credentials: false\n",
                           "")
        self.assertFails(without, 15, "persist-credentials")
        self.assertFails(replaced(GOOD_WORKFLOW, "persist-credentials: false",
                                  "persist-credentials: true"), 15, "persist-credentials")
        self.assertFails(replaced(GOOD_ACTION, 'persist-credentials: "false"', "fetch-depth: 0"),
                         10, "persist-credentials", path=ACTION)

    def test_persist_credentials_on_another_step(self):
        text = replaced(GOOD_WORKFLOW, "        with:\n          persist-credentials: false\n",
                        "")
        text = replaced(text, "        uses: ./.github/actions/test\n",
                        "        uses: ./.github/actions/test\n        with:\n"
                        "          persist-credentials: false\n")
        self.assertFails(text, 15, "persist-credentials")

    def test_the_triggers_that_run_on_what_a_fork_sent(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "  pull_request:\n",
                                  "  pull_request_target:\n"), 5, "pull_request_target")
        self.assertFails(replaced(GOOD_WORKFLOW, "  pull_request:\n",
                                  "  workflow_run:\n    workflows: [Build]\n"), 5, "workflow_run")
        self.assertFails(replaced(GOOD_WORKFLOW, "on:\n  push:\n    branches: [main]\n"
                                  "  pull_request:\n", "on: [push, workflow_run]\n"), 2,
                         "workflow_run")
        self.assertFails(replaced(GOOD_WORKFLOW, "on:\n  push:\n    branches: [main]\n"
                                  "  pull_request:\n", '"on": pull_request_target\n'), 2,
                         "pull_request_target")

    def test_no_on(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "on:\n  push:\n    branches: [main]\n"
                                  "  pull_request:\n", ""), 0, "no on:")

    def test_the_event_in_a_script(self):
        self.assertFails(replaced(GOOD_WORKFLOW, 'run: echo "$TITLE $REF"',
                                  "run: echo ${{ github.event.issue.title }}"), 27,
                         "github.event.issue.title", "env:")
        self.assertFails(replaced(GOOD_WORKFLOW, '"${{ matrix.display }}',
                                  '"${{ GitHub.Event.pull_request.title }}'), 29,
                         "GitHub.Event")
        self.assertFails(replaced(GOOD_WORKFLOW, '"${{ matrix.display }}',
                                  "\"${{ github['event']['comment']['body'] }}"), 29, "event")

    def test_a_branch_name_in_a_script(self):
        self.assertFails(replaced(GOOD_WORKFLOW, "# uses: and run: in a script are its text",
                                  "git push origin ${{github.head_ref}}"), 29, "head_ref")

    def test_an_input_in_a_script(self):
        self.assertFails(replaced(GOOD_ACTION, 'run: echo "$REF"',
                                  "run: git checkout ${{ inputs.ref }}"), 17, "inputs.ref",
                         path=ACTION)
        self.assertFails(replaced(GOOD_WORKFLOW, '"${{ matrix.display }}',
                                  '"${{ github.event.inputs.name }}'), 29, "inputs.name")

    def test_a_script_on_the_lines_below_its_key(self):
        self.assertFails(replaced(GOOD_ACTION, 'run: echo "$REF"',
                                  "run:\n        echo ${{ inputs.ref }}"), 17, "inputs.ref",
                         path=ACTION)
        self.assertFails(replaced(GOOD_ACTION, 'run: echo "$REF"',
                                  "run: >-\n        echo\n\n        ${{ inputs.ref }}"), 17,
                         "inputs.ref", path=ACTION)


class Planted(unittest.TestCase):
    """SEC-05's four, in the repository's own files."""

    def assertNamed(self, path, old, new, *words):
        def read(name):
            text = check_workflows.read(name)
            if name == path:
                if text.count(old) != 1:
                    raise AssertionError("the plant %r is not once in %s" % (old, path))
                text = text.replace(old, new)
            return text
        found = [line for line in check_workflows.check(read) if line not in AS_THEY_ARE]
        self.assertTrue(any(line.startswith(path) and all(word in line for word in words)
                            for line in found), "%s, planted %r: %s" % (path, new, found))

    def test_a_tag(self):
        self.assertNamed(".github/workflows/build.yml",
                         "uses: actions/cache@55cc8345863c7cc4c66a329aec7e433d2d1c52a9 # v6.1.0\n"
                         "        with:\n          path: ~/.arduino15",
                         "uses: actions/cache@v4\n        with:\n          path: ~/.arduino15",
                         "actions/cache@v4", "not pinned to a commit")

    def test_a_checkout_without_persist_credentials(self):
        self.assertNamed(".github/actions/arduino-setup/action.yml",
                         "        persist-credentials: false\n", "", "persist-credentials")

    def test_no_permissions(self):
        self.assertNamed(".github/workflows/weekly.yml", "permissions:\n  contents: read\n", "",
                         "no permissions")

    def test_an_issue_title_in_a_script(self):
        self.assertNamed(".github/workflows/release.yml", "run: sha256sum -c SHA256SUMS",
                         "run: echo ${{ github.event.issue.title }}",
                         "github.event.issue.title")


if __name__ == "__main__":
    unittest.main()
