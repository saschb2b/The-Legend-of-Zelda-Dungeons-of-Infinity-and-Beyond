#!/usr/bin/env python3
"""The tools of tools/doi.py for agents, as an MCP server registered in .mcp.json.

It answers with a few lines of text and the picture inline, one JSON-RPC message per line on stdio.
"""
import base64
import contextlib
import json
import sys
import traceback

import doi

INSTRUCTIONS = (
    f'Runs the patched game on this PC and rebuilds it first when a source changed. Routes to start from: {", ".join(doi.ROUTES)}, '
    'floor/1 to floor/13. Steps, separated by ; at 60 frames a second: press A [frames], hold UP+B 30, mash A 90, wait 60, '
    'shot, set oLink.x=120, floor 3, room boss or a number, give hookshot [index amount], spawn oEnemy_Keese [dx dy]. '
    f'Buttons: {", ".join(doi.PADS)}. The same script and seed always give the same game.')


def text(description):
    return {'type': 'string', 'description': description}


def texts(description):
    return {'type': 'array', 'items': {'type': 'string'}, 'description': description}


VIEW = {
    'do': text('Steps after the start, e.g. "press A; hold UP 30; wait 60"'),
    'screen': text(f'WIDTHxHEIGHT, default {doi.SCREENS[0]}. {doi.SCREENS[1]} is the 16:9 handheld'),
    'seed': {'type': 'integer', 'description': 'Default 1'},
    'every': {'type': 'integer', 'description': 'A sheet with a picture every N frames of do, 24 at most'},
    'full': {'type': 'boolean', 'description': 'Full-size picture instead of half'},
}
TOOLS = {
    'shot': (doi.shot, 'Start the game fresh, reach a screen and return its state and picture.', ['start'],
             {'start': text('A route or steps from power-on'), **VIEW}),
    'play': (doi.play, 'Play a named game over several calls. Each call replays it and adds its steps.', ['name'],
             {'name': text('Any short name'), 'start': text('Begin again from this route'),
              'undo': {'type': 'boolean', 'description': 'Take back the last do first'}, **VIEW}),
    'test': (doi.test, 'Run the device suite. Return the totals and every failed check.', [],
             {'suites': texts('Only suites whose name contains one of these words'),
              'screens': texts(f'Default {" and ".join(doi.SCREENS)}')}),
}


def call(name, arguments):
    try:
        run, _, required, properties = TOOLS[name]
        wrong = [f'It has no {key}.' for key in arguments if key not in properties]
        wrong += [f'It needs {key}.' for key in required if key not in arguments]
        if wrong:
            raise doi.Problem(' '.join([f'{name} takes {", ".join(properties)}.', *wrong]))
        # Standard output belongs to the protocol.
        with contextlib.redirect_stdout(sys.stderr):
            reply = run(**arguments)
    except doi.Problem as problem:
        reply = doi.Reply(str(problem), failed=True)
    except Exception:
        reply = doi.Reply(traceback.format_exc(limit=-3), failed=True)
    content = [{'type': 'text', 'text': reply.text}]
    if reply.picture:
        pixels = base64.b64encode(reply.picture.read_bytes()).decode()
        content.append({'type': 'image', 'data': pixels, 'mimeType': 'image/png'})
    return {'content': content, 'isError': reply.failed}


def answer(message):
    """The response to one message, or None for a notification."""
    if 'id' not in message:
        return None
    method, params = message.get('method'), message.get('params') or {}
    if method == 'initialize':
        result = {'protocolVersion': params.get('protocolVersion', '2025-06-18'), 'capabilities': {'tools': {}},
                  'serverInfo': {'name': 'doi', 'version': '1'}, 'instructions': INSTRUCTIONS}
    elif method == 'tools/list':
        result = {'tools': [{'name': name, 'description': description, 'inputSchema': {
            'type': 'object', 'required': required, 'properties': properties, 'additionalProperties': False,
        }} for name, (_, description, required, properties) in TOOLS.items()]}
    elif method == 'tools/call':
        result = call(params.get('name'), params.get('arguments') or {})
    elif method == 'ping':
        result = {}
    else:
        return {'jsonrpc': '2.0', 'id': message['id'], 'error': {'code': -32601, 'message': f'No method {method}'}}
    return {'jsonrpc': '2.0', 'id': message['id'], 'result': result}


def main():
    for line in sys.stdin:
        if line.strip():
            response = answer(json.loads(line))
            if response:
                print(json.dumps(response), flush=True)


if __name__ == '__main__':
    main()
