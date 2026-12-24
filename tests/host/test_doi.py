import inspect
import json
import struct
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from unittest.mock import patch

import doi
import doi_mcp


def game(width, height):
    """A game file cut down to its header, one room and that room's view."""
    header = bytes(60) + struct.pack('<2I', width, height)
    room = 8 + 8 + len(header) + 8 + 8  # file, chunk, header, chunk, room list
    views = room + 48
    rooms = (struct.pack('<2I', 1, room) + bytes(44) + struct.pack('<I', views)
             + struct.pack('<2I', 1, views + 8) + bytes(28) + struct.pack('<2I', width, height))
    chunks = b''.join(name + struct.pack('<I', len(data)) + data
                      for name, data in ((b'GEN8', header), (b'ROOM', rooms)))
    return bytearray(b'FORM' + struct.pack('<I', len(chunks)) + chunks)


class ScriptTests(unittest.TestCase):
    def test_steps_become_frames(self):
        plan = doi.compile_script('press A; hold UP+B 30\nwait 60; shot; mash A 24; set oLink.x=120')
        self.assertEqual(plan.frames, 12 + 30 + 60 + 24)
        self.assertEqual(plan.held, {1: [[0, 6], [102, 108], [114, 120]], 12: [[12, 42]], 0: [[12, 42]]})
        self.assertEqual((plan.shots, plan.sets), ([102], ['oLink.x=120@126']))

    def test_a_button_held_over_two_steps_is_not_released_between_them(self):
        self.assertEqual(doi.compile_script('hold UP 30; hold UP+A 20').held, {12: [[0, 50]], 1: [[30, 50]]})

    def test_every_route_expands_to_plain_steps(self):
        for route in [*doi.ROUTES, *(f'floor/{index}' for index in range(1, 14))]:
            with self.subTest(route=route):
                self.assertTrue(doi.compile_script(route).held)
        self.assertEqual(doi.compile_script('floor/3').stage, [f'{doi.compile_script("field").frames} floor 3 '])

    def test_a_step_it_cannot_read_is_explained(self):
        for script, message in (('jump', 'neither a route nor a step'), ('press Q', 'Cannot read "press Q"'),
                                ('hold A', 'Examples'), ('wait long', 'Examples'), ('set oLink.x', 'Examples'),
                                ('spawn', 'Examples')):
            with self.subTest(script=script), self.assertRaisesRegex(doi.Problem, message):
                doi.compile_script(script)


class PlayerTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.addCleanup(patch.stopall)
        patch.object(doi, 'BUILD', Path(temporary.name)).start()
        patch.object(doi, 'build', list).start()

    def test_both_window_sizes_change_and_nothing_else(self):
        data = game(1600, 900)
        doi.set_screen(data, 1280, 960)
        self.assertEqual(data, game(1280, 960))

    def test_a_game_with_another_window_is_refused(self):
        with self.assertRaisesRegex(ValueError, 'Unexpected window size'):
            doi.set_screen(game(1024, 768), 1280, 960)

    def suite(self, report, log=''):
        def run(droid, screen, saves, *options, timeout):
            if report:
                (saves / 'nova-test-report.json').write_text(json.dumps(report))
            return log

        with patch.object(doi, 'run', run):
            return doi.test(screens=['1280x960'])

    def test_the_suite_fails_on_failed_checks_script_errors_and_an_early_exit(self):
        def report(*failures):
            return {'complete': True, 'suites': [{'name': 'Shop', 'tests': [
                {'name': 'B closes', 'passed': not failures, 'checks': 2, 'failures': failures}]}]}

        known = '[gml] unimplemented function extension_exists (step 0, room ?)\n'
        passed = self.suite(report(), known)
        self.assertEqual((passed.text, passed.failed), ('1280x960: 1 suites, 1 tests, 2 checks; 0 tests failed', False))
        for reply, message in ((self.suite(report('B did nothing')), 'B did nothing'),
                               (self.suite(report(), known + '[gml] no such variable\n'), 'error: no such variable'),
                               (self.suite({'complete': False, 'suites': []}), 'the suite did not finish'),
                               (self.suite(None), 'the suite did not finish')):
            with self.subTest(message=message):
                self.assertTrue(reply.failed)
                self.assertIn(message, reply.text)


class PlayTests(unittest.TestCase):
    def setUp(self):
        def look(script, name, screen, seed, since=0):
            doi.compile_script(script)
            self.seen = (script, screen, seed, since)
            return doi.Reply('Frame 1: playing')

        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.addCleanup(patch.stopall)
        patch.object(doi, 'BUILD', Path(temporary.name)).start()
        patch.object(doi, 'look', look).start()

    def test_a_call_replays_the_game_and_adds_to_it(self):
        doi.play('kai', start='field', do='hold UP 60', screen='1920x1080', seed=3)
        doi.play('kai', do='press A')
        self.assertEqual(self.seen, ('field;hold UP 60;press A', '1920x1080', 3, doi.compile_script('field').frames + 60))

    def test_undo_takes_back_steps_but_keeps_the_start(self):
        doi.play('kai', start='field', do='hold UP 60')
        doi.play('kai', do='hold LEFT 60', undo=True)
        self.assertEqual(self.seen[0], 'field;hold LEFT 60')
        doi.play('kai', undo=True)
        doi.play('kai', undo=True)
        self.assertEqual(self.seen[0], 'field')

    def test_refused_steps_are_not_kept(self):
        doi.play('kai', start='field')
        with self.assertRaises(doi.Problem):
            doi.play('kai', do='jump')
        doi.play('kai')
        self.assertEqual(self.seen[0], 'field')

    def test_a_new_game_needs_a_start(self):
        with self.assertRaisesRegex(doi.Problem, 'Give it a start'):
            doi.play('kai', do='press A')


class ServerTests(unittest.TestCase):
    def ask(self, method, **params):
        return doi_mcp.answer({'jsonrpc': '2.0', 'id': 7, 'method': method, 'params': params})

    def call(self, name, **arguments):
        return self.ask('tools/call', name=name, arguments=arguments)['result']

    def test_handshake_lists_tools_whose_arguments_exist(self):
        self.assertEqual(self.ask('initialize', protocolVersion='2025-06-18')['result']['protocolVersion'], '2025-06-18')
        self.assertEqual([tool['name'] for tool in self.ask('tools/list')['result']['tools']], ['shot', 'play', 'test'])
        for name, tool in doi_mcp.TOOLS.items():
            with self.subTest(tool=name):
                accepted = {*inspect.signature(tool.run).parameters, *inspect.signature(doi.look).parameters}
                self.assertLessEqual({*tool.properties}, accepted)

    def test_a_picture_comes_back_inline(self):
        with tempfile.NamedTemporaryFile() as file:
            file.write(b'pixels')
            file.flush()
            shot = lambda start: doi.Reply('menu home', Path(file.name))
            with patch.dict(doi_mcp.TOOLS, shot=replace(doi_mcp.TOOLS['shot'], run=shot)):
                result = self.call('shot', start='menu')
        self.assertEqual(result, {'isError': False, 'content': [
            {'type': 'text', 'text': 'menu home'}, {'type': 'image', 'data': 'cGl4ZWxz', 'mimeType': 'image/png'}]})

    def test_mistakes_come_back_as_one_line(self):
        for arguments, message in (({}, 'It needs start.'), ({'start': 'jump'}, 'neither a route'),
                                   ({'start': 'menu', 'colour': 'red'}, 'full. It has no colour.')):
            with self.subTest(arguments=arguments):
                result = self.call('shot', **arguments)
                self.assertTrue(result['isError'])
                self.assertIn(message, result['content'][0]['text'])
                self.assertNotIn('Traceback', result['content'][0]['text'])

    def test_notifications_get_no_answer_and_unknown_methods_an_error(self):
        self.assertIsNone(doi_mcp.answer({'jsonrpc': '2.0', 'method': 'notifications/initialized'}))
        self.assertEqual(self.ask('resources/list')['error']['code'], -32601)
