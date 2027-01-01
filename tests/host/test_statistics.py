"""The table in docs/STATISTICS.md has every event that the game sends, with everything it says, and none that is not sent."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DOCUMENT = (ROOT / 'docs/STATISTICS.md').read_text(encoding='utf-8')
SCRIPTS = (ROOT / 'game/scripts/NovaTell.gml').read_text(encoding='utf-8')
TELLS, QUEUE, WORDS, APP = [(ROOT / f'engine/app/{name}.cpp').read_text(encoding='utf-8') for name in ('statistics', 'statistics_queue', 'statistics_words', 'app')]


class StatisticsTests(unittest.TestCase):
    def test_the_table_of_the_document_is_what_the_game_sends(self):
        rows = re.search(r'\| Event \| When \| What it says \| Question \|\n\| --- .*\n((?:\|.*\n)+)', DOCUMENT)[1].splitlines()
        table = {re.match(r'\| `([a-z]+)` \|', row)[1]: row.split(' | ')[2] for row in rows}
        # {hero: ..., level: ...} without what stands in brackets, in quotes or between "?" and ":"
        scripts = {name: re.findall(r'(\w+): ', re.sub(r'\([^()]*\)|"[^"]*"|\?.*?:', '', values))
                   for name, values in re.findall(r'NovaTell_Event\("(\w+)", \{(.*?)\}(?:, \w+\.place)?\)', SCRIPTS, re.S)}
        program = {*re.findall(r'\{(?:place_|"[^"]*"), "([a-z]+)", ', TELLS + APP), *re.findall(r'"name":"([a-z]+)"', QUEUE)}
        self.assertEqual(sorted(table), sorted({*scripts, *program}))
        for name, values in scripts.items():
            for value in values:
                self.assertIn(f'`{value}`', table[name], name)
        said = ' '.join(table[name] for name in program)
        for value in re.findall(r'\\"(\w+)\\":', TELLS + WORDS):
            self.assertIn(f'`{value}`', said)

    def test_the_document_has_every_floor(self):
        floors = re.findall(r'"(\w+)"', re.search(r'NovaTellFloors = \[(.*)\]', SCRIPTS)[1])
        self.assertIn(f'`/floor/00-{floors[0]}` to `/floor/{len(floors) - 1}-{floors[-1]}`', DOCUMENT)
        self.assertIn(', '.join(f'`{floor}`' for floor in floors), DOCUMENT)


if __name__ == '__main__':
    unittest.main()
