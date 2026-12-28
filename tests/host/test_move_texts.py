"""The tool that takes the words out of the scripts (tools/words/move.py). It runs once on every branch, and somebody will run it twice."""
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'tools/words'), str(ROOT / 'engine/tools')]

import move  # noqa: E402

SCRIPT = '''function Draw(price) {
    NovaUI_Text(0, 0, "Hello, {friend}!");
    NovaMenu_Tabs(["Game", "Sound"]);
    if (kind == "Shop") draw_text(0, 0, string(price) + " rupees");
    draw_text(0, 0, "CLOSE");
}

var dead = ["One", "Two"];
'''
TABLE = '''note test A page of the test
== scripts/Test.gml
-- Draw
test.hello "Hello, {friend}!"
test.tabs.* ["Game", "Sound"]
id "Shop" => "shop"
test.close "CLOSE" => "Close"
<<<
string(price) + " rupees"
===
Say("test.price", {count: price})
>>>
test.price + "{count} rupee" / "{count} rupees"
<<<
function Draw(price) {
===
function Name() { return Say("test.hello"); }

function Draw(price) {
>>>
<<<
var dead = ["One", "Two"];
===
>>>
'''


class MoveTests(unittest.TestCase):
    def setUp(self):
        place = tempfile.TemporaryDirectory()
        self.addCleanup(place.cleanup)
        self.folder = Path(place.name)
        for name in ('words', 'game/scripts'):
            (self.folder / name).mkdir(parents=True)
        (self.folder / 'words/test.txt').write_text(TABLE, encoding='utf-8')
        self.script = self.folder / 'game/scripts/Test.gml'
        self.script.write_text(SCRIPT, encoding='utf-8')

    def move(self):
        scripts, texts, told, moved, already = move.move(move.read(self.folder / 'words'), self.folder / 'game')
        for path, text in scripts.items():
            path.write_text(text, encoding='utf-8')
        return texts, told, moved, already

    def test_the_words_go_into_files(self):
        texts, told, moved, already = self.move()
        self.assertEqual((told, moved, already), ([], 7, 0))
        self.assertEqual(texts, {'test.hello': ['Hello, *friend*!'], 'test.tabs.1': ['Game'], 'test.tabs.2': ['Sound'], 'test.close': ['Close'],
                                 'test.price': ['{count} rupee', '{count} rupees']})
        code = self.script.read_text(encoding='utf-8')
        for line in ('NovaUI_Text(0, 0, Say("test.hello"));', 'NovaMenu_Tabs(SayAll("test.tabs"));', 'kind == "shop"', 'Say("test.price", {count: price})', 'Say("test.close")'):
            self.assertIn(line, code)
        self.assertNotIn('dead', code)

    def test_a_second_time_changes_nothing(self):
        self.move()
        before = self.script.read_text(encoding='utf-8')
        _, told, moved, already = self.move()
        self.assertEqual((told, moved, already), ([], 0, 7))
        self.assertEqual(self.script.read_text(encoding='utf-8'), before)

    def test_what_somebody_has_changed_is_told(self):
        self.script.write_text(SCRIPT.replace('Hello, {friend}!', 'Good morning!'), encoding='utf-8')
        _, told, moved, _ = self.move()
        self.assertEqual((len(told), moved), (1, 6))
        self.assertIn('has this text 0 times: Hello, {friend}!', told[0])

    def test_what_only_some_branches_have(self):
        with (self.folder / 'words/test.txt').open('a', encoding='utf-8') as file:
            file.write('-- Draw\nmaybe test.hello "Good morning!"\nmaybe test.sun "The sun shines."\nmaybe <<<\nrain(1)\n===\nrain(Say("test.rain"))\n>>>\nmaybe test.rain + "It rains."\n'
                       '== scripts/Weather.gml\n-- Wind\nmaybe test.wind "Wind"\n')
        texts, told, moved, _ = self.move()
        self.assertEqual((told, moved, 'test.sun' in texts, 'test.rain' in texts), ([], 7, False, False))
        self.script.write_text(SCRIPT.replace('draw_text(0, 0, "CLOSE");', 'draw_text(0, 0, "CLOSE");\n    draw_text(0, 0, "The sun shines.");\n    rain(1);'), encoding='utf-8')
        texts, told, moved, _ = self.move()
        self.assertEqual((told, moved, texts['test.sun'], texts['test.rain']), ([], 9, ['The sun shines.'], ['It rains.']))
        # The same place with one text on this branch and another one on that, and all of it once more
        with (self.folder / 'words/test.txt').open('a', encoding='utf-8') as file:
            file.write('== scripts/Test.gml\n-- Draw\nmaybe test.sun "The sun shines, and it is warm."\n')
        self.assertEqual(self.move()[1], [])
        self.assertEqual(self.move()[1:3], ([], 0))

    def test_what_stood_out_in_messages_does_so_in_the_text(self):
        for key, text, marked in (('village.potions.waits', "a potion,| I'm missing is a magic mushroom.", "a potion,| I'm missing is a *magic mushroom*."),
                                  ('village.king.asks', 'my medallion? The key to my keyhole', 'my *medallion*? The *key* to my keyhole'),
                                  ('play.shop.offer', '{item}: {count} rupees', '{item}: *{count} rupees*'), ('dungeon.sign.pond', 'Throw in 2\ngems', 'Throw in *2\ngems*'),
                                  ('items.lamp.candle.info', 'Lights torches with the action button.', 'Lights *torches* with {the @action}.'),
                                  ('items.bow.normal.got', 'a Bow', 'a *Bow*'), ('items.bow.normal', 'Bow', 'Bow'), ('menus.gear.rupees', '100 rupees', '100 rupees')):
            self.assertEqual(move.with_marks(key, text), marked)

    def test_what_goes_away_is_gone_or_has_changed(self):
        code = '// The name of a day\nfunction Day_Name() {\n    return "Monday";\n}'
        self.assertTrue(move.is_gone(code, 'function Night_Name() {}'))
        self.assertFalse(move.is_gone(code, code.replace('Monday', 'Tuesday')), 'somebody has written into it')
        self.assertTrue(move.is_gone('// It rains\nrain(1);\nwind(2);', 'wind(2);'))
        self.assertFalse(move.is_gone('// It rains\nrain(1);\nwind(2);', 'rain(1);\nwind(3);'))

    def test_code_stands_where_the_old_one_stood(self):
        script = 'function A() {\n    b();\n}'
        self.assertEqual(move.indented('c();\nif (d) {\n    e();\n}', script, script.index('b();')), 'c();\n    if (d) {\n        e();\n    }')
        self.assertEqual(move.indented('c();\n    d();', script, script.index('b();')), 'c();\n    d();')
        self.assertEqual(move.indented('    c();\n    d();\n}', script, script.index('b();')), 'c();\n    d();\n}')


if __name__ == '__main__':
    unittest.main()
