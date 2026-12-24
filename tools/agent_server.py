"""An MCP server with a few tools for agents: JSON-RPC on stdio, one message per line. A tool answers with text, and pictures inline."""
import base64
import contextlib
import json
import sys
import traceback
from dataclasses import dataclass


@dataclass
class Tool:
    run: object            # gets the arguments by name and gives back something with text, picture (a path, several or None) and failed
    description: str
    required: list
    properties: dict


@dataclass
class Reply:
    text: str
    picture: object = None
    failed: bool = False


def text(description):
    return {'type': 'string', 'description': description}


def texts(description):
    return {'type': 'array', 'items': {'type': 'string'}, 'description': description}


class Server:
    def __init__(self, name, instructions, tools, problem):
        self.name, self.instructions, self.tools = name, instructions, tools
        self.problem = problem  # the kind of exception whose text explains to the caller what to do

    def call(self, name, arguments):
        try:
            if name not in self.tools:
                raise self.problem(f'There is no tool {name}, only {", ".join(self.tools)}.')
            tool = self.tools[name]
            wrong = [f'It has no {key}.' for key in arguments if key not in tool.properties]
            wrong += [f'It needs {key}.' for key in tool.required if key not in arguments]
            if wrong:
                raise self.problem(' '.join([f'{name} takes {", ".join(tool.properties)}.', *wrong]))
            # Standard output belongs to the protocol.
            with contextlib.redirect_stdout(sys.stderr):
                reply = tool.run(**arguments)
        except self.problem as problem:
            reply = Reply(str(problem), failed=True)
        except Exception:
            reply = Reply(traceback.format_exc(limit=-3), failed=True)
        content = [{'type': 'text', 'text': reply.text}]
        for picture in reply.picture if isinstance(reply.picture, list) else [reply.picture] if reply.picture else []:
            kind = 'image/jpeg' if picture.suffix == '.jpg' else 'image/png'
            content.append({'type': 'image', 'data': base64.b64encode(picture.read_bytes()).decode(), 'mimeType': kind})
        return {'content': content, 'isError': reply.failed}

    def answer(self, message):
        """The response to one message, or None for a notification."""
        if 'id' not in message:
            return None
        method, params = message.get('method'), message.get('params') or {}
        if method == 'initialize':
            result = {'protocolVersion': params.get('protocolVersion', '2025-06-18'), 'capabilities': {'tools': {}},
                      'serverInfo': {'name': self.name, 'version': '1'}, 'instructions': self.instructions}
        elif method == 'tools/list':
            result = {'tools': [{'name': name, 'description': tool.description, 'inputSchema': {
                'type': 'object', 'required': tool.required, 'properties': tool.properties, 'additionalProperties': False,
            }} for name, tool in self.tools.items()]}
        elif method == 'tools/call':
            result = self.call(params.get('name'), params.get('arguments') or {})
        elif method == 'ping':
            result = {}
        else:
            return {'jsonrpc': '2.0', 'id': message['id'], 'error': {'code': -32601, 'message': f'No method {method}'}}
        return {'jsonrpc': '2.0', 'id': message['id'], 'result': result}

    def run(self):
        for line in sys.stdin:
            if line.strip():
                response = self.answer(json.loads(line))
                if response:
                    print(json.dumps(response), flush=True)
