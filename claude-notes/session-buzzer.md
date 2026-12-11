# Session buzzer

`tools/claude/session-buzzer.py` waits until every other Claude Code session of this project is
finished, then plays a buzzer three times. Python standard library only, Linux.

```bash
python3 tools/claude/session-buzzer.py <project folder> --check   # print the sessions it sees, no sound
python3 tools/claude/session-buzzer.py <project folder>           # wait, buzz, exit
```

## Rules for the session that uses it

1. Use it when the user asks for a sound or buzzer when sessions are completed. **"All sessions" means
   this project's sessions only.** Never watch, subscribe to, read or report on another project's
   sessions: the user objected strongly when that happened (2026-12-10).
2. Run `--check` first and tell the user which sessions it is waiting for, linked by title.
3. Then start it without `--check` through the Bash tool with `run_in_background: true`.
4. When it has sounded, check what really finished (commits, branches, open questions) before telling
   the user it is done. Idle means stopped, not succeeded: a session that ended its turn with a
   question also counts.

## How it decides

- It reads only the status files in `~/.claude/sessions/` (pid, cwd, name, status), never a
  conversation, and skips the session that started it.
- A session is finished when it is `idle`, has no background command of its own still running, and
  everything has stayed that way for 30 seconds. The background check matters: a session waiting for its
  own test run shows `idle`.

## Limits

- It buzzes once and exits. It does not sound if the session that started it or the app is closed, or
  the computer is asleep.
- Run one at a time: a waiting buzzer is itself a background command, so two started by different
  sessions of the project wait for each other forever.
- Sound goes through `pw-play`, then `paplay`, then `aplay`.
