#!/usr/bin/env python3
"""The tools of tools/patch/doi.py for agents, as the MCP server "patch" in .mcp.json. The new engine has tools/beyond_mcp.py."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import doi  # noqa: E402
from agent_server import Server, Tool, text, texts  # noqa: E402

INSTRUCTIONS = (
    'Only for the old patch in src/. The game with the new engine has the server "beyond". '
    f'Runs the patched game on this PC and rebuilds it first when a source changed. Routes to start from: {", ".join(doi.ROUTES)}, '
    'floor/1 to floor/13. Steps, separated by ; at 60 frames a second: press A [frames], hold UP+B 30, mash A 90, wait 60, '
    'shot, set oLink.x=120, floor 3, room boss or a number, give hookshot [index amount], spawn oEnemy_Keese [dx dy]. '
    f'Buttons: {", ".join(doi.PADS)}. The same script and seed always give the same game.')

VIEW = {
    'do': text('Steps after the start, e.g. "press A; hold UP 30; wait 60"'),
    'screen': text(f'WIDTHxHEIGHT, default {doi.SCREENS[0]}. {doi.SCREENS[1]} is the 16:9 handheld'),
    'seed': {'type': 'integer', 'description': 'Default 1'},
    'every': {'type': 'integer', 'description': 'A sheet with a picture every N frames of do, 24 at most'},
    'full': {'type': 'boolean', 'description': 'Full-size picture instead of half'},
}
TOOLS = {
    'shot': Tool(doi.shot, 'Start the patched game fresh, reach a screen and return its state and picture.', ['start'],
                 {'start': text('A route or steps from power-on'), **VIEW}),
    'play': Tool(doi.play, 'Play a named game of the patch over several calls. Each call replays it and adds its steps.', ['name'],
                 {'name': text('Any short name'), 'start': text('Begin again from this route'),
                  'undo': {'type': 'boolean', 'description': 'Take back the last do first'}, **VIEW}),
    'test': Tool(doi.test, 'Run the device suite of the patch. Return the totals and every failed check.', [],
                 {'suites': texts('Only suites whose name contains one of these words'),
                  'screens': texts(f'Default {" and ".join(doi.SCREENS)}')}),
}
SERVER = Server('patch', INSTRUCTIONS, TOOLS, doi.Problem)
answer = SERVER.answer

if __name__ == '__main__':
    SERVER.run()
