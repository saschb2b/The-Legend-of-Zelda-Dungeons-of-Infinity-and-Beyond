"""Leave the display to another program while the game waits for a friend or plays on."""
import re

SECONDS = 30


def answer_delay(which):
    # The host answers a knock only after coming back to the window.
    return 60 * SECONDS if which == 'invite' else 0


def on_guest(which):
    return which in ('guest', 'joining')


def setup(which, host, end, folder, settings, command):
    if host == on_guest(which):
        return
    if which in ('invite', 'after'):
        step = 355
    elif which == 'joining':
        step = end - 7  # one step after the last wheel
    else:
        step = end + 200
    settings['BEYOND_TEST_MINIMIZE'] = f'{step}:{SECONDS}'
    # A picture just before and after the long gap. None in it.
    shots = folder.parent / 'pictures'
    shots.mkdir()
    wanted = [step - 1, step + 120, step + 60 * SECONDS + 30]
    command.extend(['--shots', ','.join(map(str, wanted)), '--shots-to', shots])


def check(which, folder):
    text = (folder / 'output').read_text(errors='replace')
    steps = re.search(r'Window: minimized at step (\d+)(.*?)Window: restored at step (\d+)', text, re.S)
    if not steps:
        raise RuntimeError('No trip away from the game')
    start, during, stop = int(steps[1]), steps[2], int(steps[3])
    print(f'{which}: {start} to {stop} in {SECONDS} s')
    if which in ('alone', 'after'):
        if start != stop:
            raise RuntimeError('The game ran on while alone or waiting at the code in --fast')
    elif which == 'invite':
        if 'pause together knock knocking' not in during or 'Together: sending ' not in text[steps.end():]:
            raise RuntimeError('No knock while hidden or no answer afterwards')
    else:
        if not 60 < stop - start <= 60 * SECONDS + 2 or 'Together: step ' not in during:
            raise RuntimeError('No shared steps at the ordinary pace')
        if which == 'joining':
            if 'Together: received ' not in during:
                raise RuntimeError('The guest did not receive the game while away')
        elif 'Together: step ' not in text[:steps.start()]:
            raise RuntimeError('The game had not begun yet')
        if 'Together: step ' not in text[steps.end():]:
            raise RuntimeError('The game did not go on')
    shots = folder.parent / 'pictures'
    if any((shots / f'shot_{at}.png').is_file() != (not start <= at < stop)
           for at in (start - 1, start + 120, start + 60 * SECONDS + 30)):
        raise RuntimeError('The pictures do not match the time away from the game')
