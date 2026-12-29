"""What `beyond.py requests` says about a pull request, without GitHub."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))

import open_requests


def check(name, how, began='2026-12-29T04:00:00Z'):
    return {'name': name, 'conclusion': how, 'startedAt': began}


def request(*checks, draft=False, armed=True):
    return {'number': 7, 'isDraft': draft, 'autoMergeRequest': {} if not armed else {'enabledAt': 'now'}, 'statusCheckRollup': list(checks)}


class OpenRequestsTests(unittest.TestCase):
    def test_what_needs_nobody(self):
        for given, said in ((request(check('CI gate', 'SUCCESS')), 'merges by itself'), (request(check('engine', '')), 'merges by itself, checks run'),
                            (request(check('Quick checks', 'SUCCESS'), draft=True, armed=False), 'is worked on')):
            with self.subTest(said):
                self.assertEqual((True, [said]), open_requests.judged(given, []))

    def test_what_needs_somebody(self):
        cases = ((request(check('engine', 'FAILURE'), check('CI gate', 'FAILURE')), [], 'red: engine, CI gate'),
                 (request(check('CI gate', 'SUCCESS')), ['list.txt'], 'meets main in list.txt'),
                 (request(check('CI gate', 'SUCCESS'), armed=False), [], 'finished and not armed'),
                 (request(check('Quick checks', 'SUCCESS')), [], 'its full checks never ran: gh pr update-branch 7'))
        for given, files, said in cases:
            with self.subTest(said):
                self.assertEqual((False, [said]), open_requests.judged(given, files))

    def test_running_checks_stay_visible_beside_any_problem(self):
        running = {'name': 'engine', 'status': 'IN_PROGRESS', 'conclusion': None}
        cases = ((request(running, draft=True, armed=False), True, ['is worked on, checks run']),
                 (request(running, armed=False), False, ['finished and not armed', 'checks run']),
                 (request(running, check('unit', 'FAILURE')), False, ['red: unit', 'checks run']),
                 (request(check('unit', 'QUEUED')), True, ['merges by itself, checks run']))
        for given, right, lines in cases:
            with self.subTest(lines=lines):
                self.assertEqual((right, lines), open_requests.judged(given, []))
        self.assertEqual((False, ['meets main in file', 'checks run']), open_requests.judged(request(running), ['file']))

    def test_only_the_last_run_of_a_check_counts(self):
        first, again = check('engine', 'FAILURE'), check('engine', 'SUCCESS', '2026-12-29T05:00:00Z')
        self.assertEqual({'engine': 'SUCCESS'}, open_requests.newest([again, first]))
        self.assertEqual({}, open_requests.newest([check("github.event.pull_request.draft && 'Quick checks'", 'CANCELLED')]))


if __name__ == '__main__':
    unittest.main()
