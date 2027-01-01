#!/usr/bin/env python3
"""Two temporary devices in a separate Epic test lobby. Run only with explicit permission."""

import argparse
import os
from pathlib import Path
import re
import secrets
import selectors
import subprocess
import tempfile
import time

# Only these lines may reach a public log. The SDK's own output stays private.
DIAGNOSTIC = re.compile(rb'Open pair (?:stage [0-9]{1,3} \(result -?[0-9]{1,10}\)|incomplete \(reason [0-9]{1,3}\))\.')
STEPS = {
    'host': ['ready', 'relayed', 'saw guest route', 'handed off', 'left'],
    'guest': ['relayed', 'route confirmed', 'serving alone', 'left'],
}


def check(program, settings):
    rules = f'{1 + secrets.randbelow(0xffffffff):08x}'
    with tempfile.TemporaryDirectory() as place, selectors.DefaultSelector() as selector:
        clients, deadlines, buffers, seen = {}, {}, {}, {'host': 0, 'guest': 0}

        def start(role):
            home = Path(place) / role
            home.mkdir(mode=0o700)
            env = dict(os.environ, HOME=str(home), XDG_DATA_HOME=str(home / 'data'), XDG_CONFIG_HOME=str(home / 'config'),
                       XDG_CACHE_HOME=str(home / 'cache'), TMPDIR=str(home), DO_NOT_TRACK='1')
            proc = subprocess.Popen([program, '--online', settings, 'open-' + role, rules], cwd=home, env=env,
                                    stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            clients[role] = proc
            buffers[role] = b''
            deadlines[role] = time.monotonic() + 120
            selector.register(proc.stdout, selectors.EVENT_READ, role)

        try:
            start('host')
            guest_at = None
            while selector.get_map():
                now = time.monotonic()
                for role, proc in clients.items():
                    if now >= deadlines[role] and proc.poll() is None:
                        raise SystemExit(f'Timed out waiting for the {role} after {seen[role]} steps.')
                if guest_at is not None and now >= guest_at:
                    start('guest')
                    guest_at = None
                for event, _ in selector.select(0.25):
                    role = event.data
                    data = os.read(event.fd, 8192)
                    if not data:
                        selector.unregister(event.fileobj)
                        if seen[role] != len(STEPS[role]):
                            raise SystemExit(f'The {role} missed a step. Expected {STEPS[role][seen[role]]}.')
                        continue
                    *lines, buffers[role] = (buffers[role] + data).split(b'\n')
                    for line in lines:
                        line = line.rstrip(b'\r')
                        if DIAGNOSTIC.fullmatch(line):
                            print(role, line.decode('ascii'), flush=True)
                            continue
                        if seen[role] == len(STEPS[role]):
                            continue
                        expected = f'Open {role} {STEPS[role][seen[role]]}'
                        if line != expected.encode():
                            continue
                        print(expected, flush=True)
                        seen[role] += 1
                        if expected == 'Open host ready':
                            guest_at = time.monotonic() + 4  # allow the service to index the lobby
            if len(clients) != 2:
                raise SystemExit('Both programs must participate.')
            for role, proc in clients.items():
                try:
                    code = proc.wait(timeout=max(0.1, deadlines[role] - time.monotonic()))
                except subprocess.TimeoutExpired:
                    raise SystemExit(f'Timed out waiting for the {role} to leave.') from None
                if code:
                    raise SystemExit(f'The {role} exited with code {code}.')
        finally:
            for proc in clients.values():
                if proc.poll() is None:
                    proc.kill()
                proc.wait()
                proc.stdout.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('--online', action='store_true', required=True, help='contact Epic and test a change of host')
    parser.add_argument('--settings', type=Path, help='use a local settings file instead of the packaged configuration')
    args = parser.parse_args()
    check(args.build.resolve() / 'test_net_epic', str(args.settings.resolve()) if args.settings else '')
