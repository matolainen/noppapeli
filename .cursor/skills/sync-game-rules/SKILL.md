---
name: sync-game-rules
description: >-
  Compare a new git commit's code with rules/game.md and update the written
  game rules when that code changes them. Use after every new commit to the
  project repository, including commits, merges, rebases, cherry-picks,
  reverts, and pulls that move HEAD, and when the user asks to sync the game
  rules with the code. Ask for confirmation before editing rules/game.md when
  a rules change looks intended.
---

# Sync game rules

After a new commit, check whether the code changes the game rules. Update `rules/game.md` only after the user confirms the change was intended.

## When to run

Run for the latest commit when a commit has just been created, when a session starts and that commit is not yet recorded, or when the user asks to sync the rules with the code.

If this is not a git repository, or `HEAD` does not exist, stop. Say nothing about this check.

## Inspect

1. Read `.cursor/skills/sync-game-rules/state.json` if it exists. If `commits` already has this commit SHA, stop and say nothing.
2. Read `git show -1 --format='%H%n%s' HEAD` and `git show -1 --format= HEAD`.
3. Read `rules/game.md`.
4. Decide whether the code in that commit changes a rule the document defines:
   - host settings (player count, round count, dice count)
   - dice and how a turn starts
   - scoring, including the table through 10 of a kind
   - set-aside and separate follow-up rolls
   - keep, throw again, and a fresh roll when every die scored
   - bust and the zero floor
   - turn order and winning
   - worked examples, when a formula or outcome they state is no longer true

Ignore formatting, renaming, networking, UI layout, and tests that still encode the same rules. A commit that only edits `rules/game.md` needs no further doc edit when the document already matches the code.

If the code and `rules/game.md` still agree, stop. Do not edit the file and do not mention this check.

## Ask before editing

When the code and `rules/game.md` disagree, do not edit the file yet. Show the commit subject, each rule that would change (document wording, then code behavior), and the edits you would make.

Ask whether the rules change was intended, then wait. Use the AskQuestion tool with one question, id `rules-change-intended`:

- `yes`: Yes, update rules/game.md
- `no`: No, leave the rules document unchanged

## After the answer

**Yes.** Update `rules/game.md` so it matches the code. Keep it to game rules only. Do not describe the server or the client. Keep the current section order. Rebuild the scoring table and worked examples when a formula, dice count, bust, or follow-up rule changes. Then record the commit.

**No.** Do not edit `rules/game.md`. Name the rule the code and the document disagree on. Do not change the code unless the user asks. Then record the commit.

## State file

Write `.cursor/skills/sync-game-rules/state.json` after the user answers:

```json
{"commits": {"<full sha>": "confirmed"}}
```

Use `"declined"` when the user said the change was not intended. Create the file if needed. Do not commit it.

## Examples

Scoring change: a commit replaces three 1s = 1000 with three 1s = 500. Ask before editing. On yes, change the 1s formula, the scoring table, and any example that used 1000 for three 1s.

No rules change: a commit renames a function and leaves scores, set-aside, keep, bust, and turn order the same. Stop without asking and without editing `rules/game.md`.
