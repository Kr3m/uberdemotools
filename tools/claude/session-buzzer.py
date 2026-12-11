#!/usr/bin/env python3
# Copyright (C) 2026 Kevin Remisoski (Kr3m). GPL-2.0-or-later.
"""Buzz when every OTHER Claude Code session of one project is finished.

usage: session-buzzer.py PROJECT_FOLDER [--check]     (--check prints what it sees and exits)
Reads only the status files in ~/.claude/sessions/ (pid, cwd, name, status); never a conversation.
"""
import glob, json, os, struct, subprocess, sys, tempfile, time, wave

ROOT = os.path.realpath(os.path.expanduser(sys.argv[1]))
DIR = os.path.expanduser('~/.claude/sessions')
QUIET = 30  # seconds everything must stay idle, so a pause between two turns does not count


def own_session():
    """The session that started this script: the nearest parent process with a status file."""
    pid = os.getpid()
    while pid > 1:
        if os.path.exists(f'{DIR}/{pid}.json'):
            return pid
        with open(f'/proc/{pid}/stat') as f:
            pid = int(f.read().rsplit(')', 1)[1].split()[1])
    return None


def background(pid):
    """An idle session may still be waiting for its own background command (a test run)."""
    out = subprocess.run(['ps', '-o', 'args=', '--ppid', str(pid)], capture_output=True, text=True).stdout
    return any('shell-snapshots' in line for line in out.splitlines())


def others(me):
    found = {}
    for path in glob.glob(f'{DIR}/*.json'):
        try:
            with open(path) as f:
                d = json.load(f)
        except (OSError, ValueError):
            continue
        pid, cwd = d.get('pid'), os.path.realpath(d.get('cwd') or '/')
        if pid == me or not os.path.exists(f'/proc/{pid}') or not (cwd == ROOT or cwd.startswith(ROOT + '/')):
            continue
        status = d.get('status')
        found[f"{d.get('name')} [{pid}]"] = 'background' if status == 'idle' and background(pid) else status
    return found


def buzz():
    rate, data = 44100, b''
    for on, secs in ((1, .35), (0, .15)) * 3:
        n = int(rate * secs)
        data += b''.join(struct.pack('<h', int(14000 * on * min(1, i / 400, (n - i) / 400)
                         * sum(1 if (i / rate * f) % 1 < .5 else -1 for f in (150, 153)) / 2)) for i in range(n))
    with tempfile.NamedTemporaryFile(suffix='.wav') as tmp:
        with wave.open(tmp.name, 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(data)
        for _ in range(3):
            for player in ('pw-play', 'paplay', 'aplay'):
                try:
                    if subprocess.run([player, tmp.name]).returncode == 0:
                        break
                except FileNotFoundError:
                    continue
            time.sleep(.6)


me = own_session()
print('project', ROOT, '| own session', me, '| watching', others(me), flush=True)
if '--check' in sys.argv:
    sys.exit()
since = None
while True:
    now = others(me)
    if all(s == 'idle' for s in now.values()):
        since = since or time.time()
        if time.time() - since >= QUIET:
            break
    else:
        since = None
    time.sleep(3)
buzz()
print('all idle, buzzer played', now)
