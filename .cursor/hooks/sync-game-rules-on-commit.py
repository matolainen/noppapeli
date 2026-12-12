#!/usr/bin/env python3
"""Inject a prompt to sync rules/game.md after a new commit."""

import json
import re
import subprocess
import sys

CREATES_COMMIT = re.compile(
    r"(?:^|\s|&&|\|\||[;&|`(])\s*git(?:\s+-C\s+\S+)?\s+"
    r"(?:commit|merge|cherry-pick|revert|rebase|pull)(?![\w-])"
)
DRY_RUN_OR_HELP = re.compile(r"(?:^|\s)(?:--dry-run|--help|-h)(?:\s|$)")
NO_COMMIT = (
    "nothing to commit",
    "no changes added to commit",
    "already up to date",
    "already up-to-date",
)

COMMIT_CONTEXT = (
    "A new commit was just created in this repository. "
    "Read and follow .cursor/skills/sync-game-rules/SKILL.md before you finish. "
    "If that commit changes the game rules in code, ask whether the rules change "
    "was intended and wait before editing rules/game.md. "
    "If it does not change the rules, or that commit is already recorded in "
    ".cursor/skills/sync-game-rules/state.json, say nothing about this check."
)

SESSION_CONTEXT = (
    "Read and follow .cursor/skills/sync-game-rules/SKILL.md for the latest commit. "
    "If that commit changes the game rules in code relative to rules/game.md, "
    "ask whether the rules change was intended and wait before editing rules/game.md. "
    "If it does not change the rules, there is no commit yet, or that commit is "
    "already recorded in .cursor/skills/sync-game-rules/state.json, say nothing "
    "about this check."
)


def emit(context=None):
    if context:
        json.dump({"additional_context": context}, sys.stdout)
    else:
        json.dump({}, sys.stdout)
    sys.stdout.write("\n")


def command_creates_commit(command):
    if not CREATES_COMMIT.search(command):
        return False
    if DRY_RUN_OR_HELP.search(command):
        return False
    return True


def parse_output(tool_output):
    exit_code = None
    text = ""
    if isinstance(tool_output, str):
        try:
            parsed = json.loads(tool_output)
        except json.JSONDecodeError:
            parsed = None
        if isinstance(parsed, dict):
            exit_code = parsed.get("exitCode", parsed.get("exit_code"))
            text = " ".join(
                str(parsed.get(key) or "")
                for key in ("stdout", "stderr", "output")
            )
        else:
            text = tool_output
    elif isinstance(tool_output, dict):
        exit_code = tool_output.get("exitCode", tool_output.get("exit_code"))
        text = " ".join(
            str(tool_output.get(key) or "")
            for key in ("stdout", "stderr", "output")
        )
    return exit_code, text.lower()


def head_exists():
    try:
        result = subprocess.run(
            ["git", "rev-parse", "--verify", "HEAD"],
            capture_output=True,
            text=True,
            timeout=5,
        )
    except (OSError, subprocess.TimeoutExpired):
        return False
    return result.returncode == 0 and bool(result.stdout.strip())


def succeeded(exit_code, text):
    if any(phrase in text for phrase in NO_COMMIT):
        return False
    if exit_code in (0, "0"):
        return True
    if exit_code is None and re.search(r"\[[\w./+-]+ [0-9a-f]{7,}\]", text):
        return True
    return False


def main():
    raw = sys.stdin.read()
    try:
        data = json.loads(raw) if raw.strip() else {}
    except json.JSONDecodeError:
        emit()
        return

    event = data.get("hook_event_name") or ""
    if event == "sessionStart":
        emit(SESSION_CONTEXT)
        return

    if data.get("tool_name") != "Shell":
        emit()
        return

    tool_input = data.get("tool_input") or {}
    if isinstance(tool_input, str):
        try:
            tool_input = json.loads(tool_input)
        except json.JSONDecodeError:
            tool_input = {}
    command = tool_input.get("command") or ""
    if not command_creates_commit(command):
        emit()
        return

    exit_code, text = parse_output(data.get("tool_output"))
    if not succeeded(exit_code, text) or not head_exists():
        emit()
        return

    emit(COMMIT_CONTEXT)


if __name__ == "__main__":
    main()
