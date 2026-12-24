#!/usr/bin/env python3
"""The tools of tools/beyond.py that agents need all the time, as the MCP server "beyond" in .mcp.json. They answer with the picture inline."""
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from agent_server import Reply, Server, Tool, text, texts  # noqa: E402
from shared import ROOT, Problem  # noqa: E402

LONGEST = 1568  # pixels of a side. Agents do not see more of a picture at once
INSTRUCTIONS = (
    'Runs the game with the engine of a checkout, without a window, and builds first what has changed. `python3 tools/guide.py stage` explains the '
    'commands for `do`, the buttons and the floors. Pictures come smaller than they are when they are large: open the file at its path to judge it. '
    'Everything else (check, same, cost, tour, find) is on the command line: python3 tools/beyond.py.')


def inline(picture):
    """The picture as an agent can see it: not larger than it can take in."""
    from PIL import Image
    image = Image.open(picture).convert('RGB')
    image.thumbnail((LONGEST, LONGEST), Image.LANCZOS)
    small = Path(tempfile.mkdtemp()) / f'{picture.stem}.jpg'
    image.save(small, quality=95, subsampling=0)
    return small


def tool(checkout, *words):
    folder = Path(checkout).resolve() if checkout else ROOT
    if not (folder / 'tools/beyond.py').is_file():
        raise Problem(f'{folder} is no checkout of this repository.')
    done = subprocess.run([sys.executable, str(folder / 'tools/beyond.py'), *map(str, words)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    return folder, done.returncode, done.stdout.strip()


def shot(name, film=None, do=(), before=False, bare=False, kinds=False, checkout=None, **options):
    words = ['film', name, film] if film else ['shot', name]
    for command in do:
        words += ['--do', command]
    for option, value in options.items():
        words += [f'--{option}', value]
    words += [option for option, wanted in (('--before', before), ('--bare', bare), ('--kinds', kinds)) if wanted]
    folder, code, told = tool(checkout, *words)
    made = folder / 'build/scenes' / name
    wanted = [made / 'strip.png'] if film else [folder / f'build/pairs/{name}.png'] if before else []
    picture = next((file for file in [*wanted, made / 'sheet.png'] if file.exists()), None)
    return Reply(told, inline(picture) if picture and not code else None, failed=bool(code))


def gallery(floors, quality=3, before=False, clear=False, checkout=None):
    folder, code, told = tool(checkout, 'gallery', *floors, '--quality', quality, *(['--before'] if before else []), *(['--clear'] if clear else []))
    sheets = [sheet for floor in floors for sheet in sorted((folder / 'build/gallery').glob(f'sheet-{floor}-*.png'))]
    return Reply(told, [inline(sheet) for sheet in sheets[:4]], failed=bool(code))


def world(before=False, checkout=None):
    folder, code, told = tool(checkout, 'world', *(['--before'] if before else []))
    return Reply(told, [inline(Path(line)) for line in told.splitlines() if line.endswith('.png') and Path(line).is_file()], failed=bool(code))


CHECKOUT = text('The path of another checkout (git worktree) whose program is meant. Without it: the one in which this server was started')
TOOLS = {
    'shot': Tool(shot, 'Play a scene of the game and return its pictures, or a film of it as single pictures.', ['name'], {
        'name': text('A short name for the scene, its folder in build/scenes'),
        'at': text('FLOOR or FLOOR:ROOM. 0 is the night before the castle, 6 the village'),
        'do': texts('Stage commands with the step in which they run, e.g. "205 beside oPot"'),
        'input': text('Buttons, DOWN:BUTTON:UP,… e.g. "230:12:290,300:0:306"'),
        'shots': text('The steps of the pictures, e.g. "230,260". Default 260'),
        'film': text('FROM:TO or FROM:TO:EVERY instead of shots. Also says where the picture jumps or flickers'),
        'crop': text('X:Y:WIDTH:HEIGHT[:FACTOR], one piece of the picture. With film: this piece in 24 moments'),
        'size': text('Of the screen, default 1280x960. Also judge 640x480 and 2880x1920'),
        'quality': {'type': 'integer', 'description': '0 flat view, 1 smallest, 2 light, 3 full (default), 4 best'},
        'seed': {'type': 'integer', 'description': 'Which dungeon, default 6'},
        'character': {'type': 'integer', 'description': '0 to 8'},
        'bare': {'type': 'boolean', 'description': 'Without the status display'},
        'kinds': {'type': 'boolean', 'description': 'Beside each picture what everything on it is, every kind in one plain colour (engine/docs/VIEW.md, "What belongs together")'},
        'before': {'type': 'boolean', 'description': 'Beside the program as it was before the changes of this checkout. Builds that once, which takes long'},
        'checkout': CHECKOUT}),
    'gallery': Tool(gallery, 'Pictures of every room of some floors, twelve on a sheet.', ['floors'], {
        'floors': {'type': 'array', 'items': {'type': 'integer'}, 'description': '0 to 13. Take one or two at a time'},
        'quality': {'type': 'integer', 'description': 'As for shot'},
        'clear': {'type': 'boolean', 'description': 'Without enemies'},
        'before': {'type': 'boolean', 'description': 'Each room beside itself as it was before the changes of this checkout'},
        'checkout': CHECKOUT}),
    'world': Tool(world, 'One room of every area on one sheet, with the colours of the area, how full, light and fine it is, and what sticks out of all rooms. To see whether it is one world.', [], {
        'before': {'type': 'boolean', 'description': 'Above it the same as it was before the changes of this checkout'},
        'checkout': CHECKOUT}),
}
SERVER = Server('beyond', INSTRUCTIONS, TOOLS, Problem)

if __name__ == '__main__':
    SERVER.run()
