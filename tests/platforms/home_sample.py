"""Where each half of the Mac game is, once a minute until it ends."""
import re
import subprocess
import threading
import time


def threads(text):
    """The main thread and each of the game's workers. The full sample stays beside the log."""
    graph = text.partition('Call graph:')[2].partition('Total number in stack')[0]
    for part in re.split(r'(?m)(?=^[ +]*\d+ +Thread_)', graph):
        lines = part.strip().splitlines()
        if not lines:
            continue
        yield lines[0].strip()
        names = set()
        for line in lines[1:]:
            name = re.sub(r'^[ +!:|]*\d+\s+', '', line).split('  [')[0]
            if name in names or (len(names) >= 20 and 'beyond::' not in name):
                continue
            names.add(name)
            yield '  ' + name


def watch(game, home):
    start = time.monotonic()
    # Finish the fifth sample before the invitation's 300 second limit.
    at = start + 55
    while True:
        try:
            game.process.wait(timeout=max(0, at - time.monotonic()))
            return
        except subprocess.TimeoutExpired:
            pass
        at += 60
        seconds = round(time.monotonic() - start)
        pid = str(game.process.pid)
        logs = [line for _, line in game.lines]
        state = next((line for line in reversed(logs) if line.startswith('[state]')), 'no step reported')
        process = subprocess.run(['ps', '-p', pid, '-o', 'state=,%cpu=,time='], text=True, capture_output=True)
        sockets = subprocess.run(['lsof', '-nP', '-a', '-p', pid, '-iUDP', '-Ff'], text=True, capture_output=True)
        count = sum(line.startswith('f') for line in sockets.stdout.splitlines())
        print(f'{game.name} at {seconds} s: {state}, picture {any(home.glob("shot_*.png"))}, '
              f'invited {game.find("[stage] 4700 invites") is not None}, UDP sockets {count}, '
              f'state, CPU %, CPU time {process.stdout.strip()}, last line {logs[-1][:160] if logs else "-"}', flush=True)
        path = home / f'after-{seconds}.txt'
        result = subprocess.run(['sample', pid, '1', '-file', path], capture_output=True, text=True)
        if path.exists():
            print(game.name, seconds, *threads(path.read_text(errors='replace')), sep='\n', flush=True)
        elif game.process.poll() is None:
            print(result.stderr, flush=True)


def begin(game, home):
    print(f'{game.name} started', flush=True)
    threading.Thread(target=watch, args=(game, home), daemon=True).start()
