"""The words of the game: the files of its languages (game/text), and the tools that make, compare and measure them."""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.append(str(ROOT / 'engine/tools'))

import additions  # noqa: E402
import letter_pages  # noqa: E402
import measure  # noqa: E402
import po  # noqa: E402
import seen_texts  # noqa: E402
import text_space  # noqa: E402
import translations  # noqa: E402
import written_texts  # noqa: E402

ENGLISH = '''#. Below a question
msgctxt "menus.yes"
msgid "Yes"

#. On a sign
msgctxt "village.sign"
msgid "*Shop*^Open all day.\\n\\nCome in!"

msgctxt "play.found"
msgid "You found {count} rupee."
msgid_plural "You found {count} rupees."

msgctxt "play.hold"
msgid "Hold {the @sword} for {seconds} seconds"
'''


class Case(unittest.TestCase):
    def setUp(self):
        place = tempfile.TemporaryDirectory()
        self.addCleanup(place.cleanup)
        self.folder = Path(place.name)
        (self.folder / 'en').mkdir()
        self.write_english(ENGLISH)
        self.enterContext(patch.object(translations, 'TEXT', self.folder))
        self.enterContext(patch('builtins.print'))

    def write_english(self, text):
        for path in (self.folder / 'en').glob('*.po'):
            path.unlink()
        for part in text.split('\n\n'):
            name = part.split('msgctxt "')[1].split('.')[0]
            with (self.folder / f'en/{name}.po').open('a', encoding='utf-8') as file:
                file.write(part + '\n\n')

    def english(self):
        return po.english(self.folder / 'en')

    def language(self, code='fr', **said):
        """A language with these texts. __ in a name stands for the dot of the key."""
        said = {key.replace('__', '.'): [text] if isinstance(text, str) else text for key, text in said.items()}
        entries = [po.Entry(entry.key, entry.source, entry.plural, said.get(entry.key, [''] * (1 + (entry.plural is not None)))) for entry in self.english()]
        po.write(po.File(self.folder / f'{code}.po', translations.head(code, *translations.KNOWN[code]), entries))
        return po.read(self.folder / f'{code}.po')

    def space(self, table):
        """This is how much space there is."""
        places = text_space.read(table)
        self.addCleanup(text_space.place_of.cache_clear)
        self.enterContext(patch.object(text_space, 'places', lambda: places))
        text_space.place_of.cache_clear()

    def told(self, language, kind='wrong'):
        return [f'{finding.entry.key}: {finding.text}' for finding in translations.look_at(language, self.english()) if finding.kind == kind]


class FileTests(Case):
    def test_a_file_is_the_same_after_it_was_read_and_written(self):
        text = ('# Somebody\nmsgid ""\nmsgstr "Language: fr\\n"\n\n# a remark\n#. a note\n#, fuzzy\n#| msgid "No"\nmsgctxt "menus.yes"\nmsgid "Yes"\nmsgstr "Oui"\n\n'
                'msgctxt "village.sign"\nmsgid ""\n"One\\n"\n"Two \\"and\\" \\\\\\\\\\n"\nmsgstr ""\n\n'
                'msgctxt "play.found"\nmsgid "{count} rupee"\nmsgid_plural "{count} rupees"\nmsgstr[0] "a"\nmsgstr[1] "b"\n')
        path = self.folder / 'fr.po'
        path.write_text(text, encoding='utf-8')
        self.assertEqual(po.text_of(po.read(path)), text)

    def test_editors_write_in_other_ways(self):
        path = self.folder / 'fr.po'
        path.write_text('\ufeffmsgid ""\r\nmsgstr ""\r\n"Language: fr\\n"\r\n#: village.gml:3\r\nmsgctxt "menus.yes"\r\nmsgid ""\r\n"Y"\r\n"es"\r\nmsgstr "Oui"\r\n#~ msgid "old"\r\n#~ msgstr "vieux"\r\n',
                        encoding='utf-8', newline='')
        file = po.read(path)
        self.assertEqual((file.field('Language'), [(entry.key, entry.source, entry.texts) for entry in file.entries]), ('fr', [('menus.yes', 'Yes', ['Oui'])]))

    def test_what_is_no_file_says_where(self):
        path = self.folder / 'fr.po'
        for text, place in (('msgid "a', 1), ('\n"b"', 2), ('msgid "a"\nmsgstr "b"', 1), ('msgctxt "a.b"\nmsgid "a"\nhello', 3)):
            path.write_text(text, encoding='utf-8')
            with self.assertRaisesRegex(po.Mistake, f'fr.po:{place}: '):
                po.read(path)

    def test_the_english_texts_keep_their_rules(self):
        for text, reason in (('msgctxt "menus.Yes"\nmsgid "Yes"', 'small letters'), ('msgctxt "menus.a"\nmsgid "{A b}"', 'no name of a value'), ('msgctxt "menus.a"\nmsgid "*a"', 'counterpart'),
                             ('msgctxt "menus.a"\nmsgid "a"\n\nmsgctxt "menus.a"\nmsgid "b"', 'too'), ('msgctxt "menus.a"\nmsgid "{@jump}"', 'no button'), ('msgctxt "menus.a"\nmsgid "{the @jump}"', 'no button'), ('msgctxt "menus.a"\nmsgid ""', 'no text'),
                             ('msgctxt "menus.a"\nmsgid "' + ' '.join('{' + 'a' * size + '}' for size in range(1, 301)) + '"', '300 names')):
            self.write_english(text)
            with self.assertRaisesRegex(po.Mistake, reason):
                self.english()


class LanguageTests(Case):
    GOOD = {'menus__yes': 'Oui', 'village__sign': '*Boutique*^Ouvert toute la journée.\n\nEntrez !', 'play__found': ['{count} rubis trouvé.', '{count} rubis trouvés.'],
            'play__hold': 'Maintenir {le @sword} pendant {seconds} secondes'}

    def test_nothing_is_wrong_with_a_good_one(self):
        self.assertEqual(translations.look_at(self.language(**self.GOOD), self.english()), [])

    def test_what_the_game_cannot_use(self):
        for key, text, reason in (('menus__yes', 'Oui {count}', 'no {count}'), ('menus__yes', 'Ω', 'no letter Ω'), ('menus__yes', '*Oui*', 'stands out'), ('menus__yes', 'Oui ', 'a space'),
                                  ('menus__yes', 'Oui {', 'counterpart'), ('village__sign', '*Boutique* Ouvert.', 'ends a title'), ('play__hold', '{@action} {seconds}', 'no button {@action}'),
                                  ('play__found', ['', 'b'], 'empty'), ('village__sign', '(Link) *Boutique*^Ouvert.', '(Somebody)')):
            with self.subTest(key=key, text=text):
                told = self.told(self.language(**self.GOOD | {key: text}))
                self.assertEqual(len(told), 1, told)
                self.assertIn(reason, told[0])

    def test_what_is_missing_old_or_too_long(self):
        language = self.language(**self.GOOD | {'menus__yes': '', 'play__hold': 'Maintenir pendant {seconds} secondes'})
        self.assertEqual(self.told(language, 'missing'), ['menus.yes: "Yes"'])
        self.assertEqual(self.told(language, 'hint'), ['play.hold: the button {@sword} is not there'])
        self.assertEqual(len(self.told(self.language(**self.GOOD | {'menus__yes': 'Oui, mais seulement demain'}), 'long')), 1, 'only this one')
        language = self.language(**self.GOOD)
        self.write_english(ENGLISH.replace('Come in!', 'We are open.'))
        self.assertEqual(len(self.told(language, 'old')), 1)

    def test_a_quotation_is_something_else_in_every_language(self):
        self.write_english('msgctxt "village.bird"\nmsgid "{text}"\n\nmsgctxt "play.told"\nmsgid "It says: {text}"\n')
        self.assertEqual(self.told(self.language(village__bird='Cui !', play__told='Il dit : cui !'), 'hint'), ['play.told: {text} of the English text is not there'])

    def test_a_text_that_was_measured_says_what_it_lacks(self):
        self.space('# A note\nmenus.yes, menus.no = 40\nplay.found = 300, 60 2\nmenus.yes + play.found = 100\nmenus.yes / play.found = 300 2\n')
        long = {'menus.yes': ['Oui, mais seulement demain'], 'play.found': ['{count} rubis trouvé.']}
        self.assertEqual([(key, lacks.split(',')[0]) for key, _, lacks in text_space.too_long(long)],
                         [('menus.yes', 'is 116 pixels wide'), ('menus.yes', 'is 192 pixels wide')], 'alone, and with the other one behind it')
        self.assertEqual(text_space.too_long(long | {'menus.yes': ['Oui'], 'play.found': ['{count} rubis']}), [])
        self.assertEqual(text_space.read('play.* = flows'), [(['play.*'], '', [], False)])
        self.assertIn('needs 3 lines of 60 pixels', text_space.too_long({'play.found': ['Vous avez trouvé {count} rubis.']})[0][2])
        with self.assertRaisesRegex(po.Mistake, 'space.txt:1'):
            text_space.read('menus.yes 40')
        self.space('play.*.got in play.got = 99\nplay.can.* in play.can.got in play.got = 130\n')
        things = {'play.got': ['Vous obtenez {item} !'], 'play.bow.got': ['un arc'], 'play.book.got': ['le livre'], 'play.can.got': ['une canette {of}'], 'play.can.popsi': ['de Popsi']}
        self.assertEqual([(key, text) for key, text, _ in text_space.too_long(things)], [('play.book.got', 'Vous obtenez le livre !'),
                         ('play.can.got', 'Vous obtenez une canette {of} !'), ('play.can.popsi', 'Vous obtenez une canette de Popsi !')], 'in the value of the other one')

    def test_only_a_sentence_too_long_for_a_page_needs_a_hint(self):
        self.write_english('msgctxt "village.bird"\nmsgid "Look"\n\nmsgctxt "menus.bird"\nmsgid "Look"\n')
        self.space('village.* = message\nmenus.* = flows\n')
        long = "J'ai lancé une pierre dans l'eau, et elle n'est jamais revenue. Avec les amis, c'est pareil : il faut viser à côté."
        self.assertEqual(self.told(self.language(village__bird=long), 'hint'), [])
        joined = long.replace('. Avec', ', avec')
        hints = self.told(self.language(village__bird=joined, menus__bird=joined), 'hint')
        self.assertEqual(len(hints), 1)
        self.assertIn('village.bird: page 1 breaks a sentence', hints[0])
        self.assertIn('côté.', hints[0])

    def test_an_old_text_stays_until_somebody_says_what_to_do(self):
        self.language(**self.GOOD)
        self.write_english(ENGLISH.replace('"Yes"', '"Yes, please"') + '\nmsgctxt "menus.no"\nmsgid "No"\n')
        translations.main(['update', 'fr'])
        file = po.read(self.folder / 'fr.po')
        yes, no = (next(entry for entry in file.entries if entry.key == key) for key in ('menus.yes', 'menus.no'))
        self.assertEqual((yes.source, yes.was, yes.texts, yes.flags, no.texts), ('Yes, please', 'Yes', ['Oui'], ['fuzzy'], ['']))
        translations.main(['update'])  # once more changes nothing
        self.assertEqual(po.text_of(po.read(self.folder / 'fr.po')), po.text_of(file))
        translations.main(['keep', 'menus.yes'])
        self.assertEqual(self.told(po.read(self.folder / 'fr.po'), 'old'), [])
        self.write_english(ENGLISH.replace('"Yes"', '"No"'))
        translations.main(['drop', 'menus.yes', 'fr'])
        self.assertEqual(self.told(po.read(self.folder / 'fr.po'), 'missing'), ['menus.yes: "No"'])

    def test_no_line_ends_before_a_french_sign_or_a_unit(self):
        for code, plain, right in (('fr', 'Quoi !? « Non » : 5 % en {count} min, 3 minutes', 'Quoi\u202f!? «\u00a0Non\u00a0»\u00a0: 5\u00a0% en {count}\u00a0min, 3 minutes'),
                                   ('de', 'Was? 5 % in 2 Std.', 'Was? 5\u00a0% in 2\u00a0Std.'), ('es', '¡Qué! 5 % en {count} minutos', '¡Qué! 5\u00a0% en {count} minutos')):
            with self.subTest(code=code):
                self.assertEqual(translations.spaced(code, plain), right)
                self.assertEqual(translations.spaced(code, right), right, 'once is enough')

    def test_a_long_word_says_where_it_may_break(self):
        self.assertEqual(self.told(self.language(**self.GOOD | {'menus__yes': 'O\\-ui'})), [])
        self.assertEqual(text_space.filled('Schloss\\-keller \\*', {}), 'Schlosskeller *')
        self.assertEqual(measure.width('Schloss\u00adkeller'), measure.width('Schlosskeller'))
        self.assertEqual(measure.missing('\u00ad', 'sNovaSerif'), [])

    def test_a_new_language_is_one_file(self):
        translations.main(['new', 'it'])
        file = po.read(self.folder / 'it.po')
        self.assertEqual((file.field('Language'), file.field('X-Language-Name'), len(file.entries)), ('it', 'Italiano', 4))
        self.assertEqual(file.entries[0].notes, ['Below a question'])
        self.assertEqual([kind for kind in {finding.kind for finding in translations.look_at(file, self.english())}], ['missing'])
        for words, reason in ((['new', 'it'], 'already'), (['new', 'Italian'], 'called like'), (['es'], 'no language es')):
            with self.assertRaisesRegex(po.Mistake, reason):
                translations.main(words)

    def test_the_pack_has_only_what_the_program_reads(self):
        for code, by in (('it', 'Ada, Bea'), ('es', '')):
            translations.main(['new', code])
            path = self.folder / f'{code}.po'
            text = path.read_text(encoding='utf-8').replace('X-Translators: ', f'X-Translators: {by}').replace('msgid "Yes"\nmsgstr ""', 'msgid "Yes"\nmsgstr "Sì"')
            path.write_text(text, encoding='utf-8')
        game = self.folder / 'game'
        game.mkdir()
        (game / 'text').symlink_to(self.folder)
        packed = additions.languages(game)
        self.assertEqual(sorted(packed), ['text/es.po', 'text/it.po', 'text/languages.txt'])
        self.assertEqual(packed['text/languages.txt'].decode(), 'es Español\nit Italiano\tAda, Bea\n')
        path.write_text(text.replace('X-Translators: ', 'X-In-The-Game: no\\n"\n"X-Translators: '), encoding='utf-8')  # Spanish is not ready
        self.assertEqual(sorted(additions.languages(game)), ['text/it.po', 'text/languages.txt'])
        self.assertEqual([line for line in packed['text/it.po'].decode().splitlines() if line.startswith('msg')], ['msgid ""', 'msgstr ""', 'msgctxt "menus.yes"', 'msgid ""', 'msgstr "Sì"'])


class MadeUpTests(Case):
    def test_it_is_longer_and_has_all_marks(self):
        file = translations.made_up(self.english())
        said = {entry.key: entry.texts for entry in file.entries}
        self.assertEqual(said['village.sign'], ['«*Shóóp*^ÓÓpéén ááll dááýý.\n\nCóóméé íín!»'])
        self.assertEqual(said['play.hold'], ['«Hóóóld {thé @sword} fóóór {seconds} sééécóóónds»'])
        self.assertEqual([translations.made_up_text(text) for text in ('{first} {second}', '?{text}', '?Yes', '(Zelda) Yes', '3:')], ['{first} {second}', '?{text}', '?«ÝÝÝééés»', '(Zééldáá) «ÝÝéés»', '3:'])
        file.path = 'xx.po'
        self.assertEqual([str(finding) for finding in translations.look_at(file, self.english())], [])

    def test_it_is_as_long_as_a_translation_may_be(self):
        for table, longest in (('menus.yes = 90', '«ÝÝÝééés»'), ('menus.yes = 40', '«ÝÝéés»'), ('menus.yes + play.hold = 150', '«Ýés»'), ('menus.yes = 5', '«Ýés»')):
            with self.subTest(table=table):
                self.space(table)
                self.assertEqual(translations.made_up(self.english()).entries[0].texts, [longest])

    def test_what_a_walk_finds(self):
        def line(step, box, text, target=0):
            return f'[text] {step} {target} 640 480 {" ".join(map(str, box))} {text}'
        told = '\n'.join(['something else', line(5, (10, 10, 90, 26), '«Shóóp»'), line(5, (11, 11, 91, 27), '«Shóóp»'), line(5, (10, 40, 90, 56), 'Shop'), line(5, (600, 60, 700, 76), '«Cóóméé íín»'),
                          line(5, (50, 14, 140, 30), '«Báág»'), line(5, (50, 14, 140, 30), '«Báág»', 3), line(9, (10, 10, 90, 26), 'Link 42')])
        self.assertEqual(seen_texts.judge(told, {5: 'shop'}, (640, 480)),
                         ['shop: in no file: "Shop" (Shop)', 'shop: cut off: "«Cóóméé íín»" 600,60 to 700,76 of 640x480', 'shop: over one another: "«Shóóp»" and "«Báág»"'])

        # A heading in pieces is one text, what another room says is nowhere on the picture, and what the walk writes itself may stay
        told = '\n'.join([line(5, (10, 10, 40, 40), '«Stá'), line(5, (39, 10, 90, 40), 'tús»'), line(5, (700, 10, 790, 26), 'Shop'), line(5, (10, 60, 90, 76), 'Mira'), line(5, (10, 90, 90, 106), 'MIRA')])
        self.assertEqual(seen_texts.judge(told, {}, (640, 480), known={'Mira'}), [])

        # The box of a large number goes down into the line below it, its letters do not
        self.assertEqual(seen_texts.judge('\n'.join([line(5, (78, 72, 153, 156), '60'), line(5, (68, 141, 177, 168), '«Áá sééc.»')]), {}, (640, 480)), [])

        # Nor do the letters at the lower edge end where their box does: the first is whole, the second is not
        self.assertEqual(seen_texts.judge('\n'.join([line(5, (430, 454, 500, 483), '«Déál»'), line(5, (10, 462, 90, 491), '«Bét»')]), {5: 'poker'}, (640, 480)),
                         ['poker: cut off: "«Bét»" 10,462 to 90,491 of 640x480'])

        # What a question covers is nobody's mistake, only what lies over its own lines
        told = '\n'.join([line(5, (10, 10, 90, 26), '«Báág»'), line(5, (10, 40, 90, 56), '«Máp»'), line(5, (20, 12, 120, 28), '«Qúíít?»'), line(5, (20, 40, 60, 56), '«Ýés»'),
                          line(5, (50, 40, 90, 56), '«Nó»')])
        wrong = ['5: over one another: "«Ýés»" and "«Nó»"']
        self.assertEqual(seen_texts.judge(told, {}, (640, 480), states={5: 'menu pause row 1 asks 0'}), wrong)
        self.assertGreater(len(seen_texts.judge(told, {}, (640, 480), states={5: 'menu pause row 1'})), len(wrong))
        self.assertEqual(seen_texts.judge(told, {}, (640, 480), presses=[(2, 'CLOSE', 3), (6, 'B', 7)]), wrong)
        self.assertGreater(len(seen_texts.judge(told, {}, (640, 480), presses=[(2, 'CLOSE', 3), (4, 'B', 5)])), len(wrong))


class WidthTests(unittest.TestCase):
    def test_lines_break_as_in_the_box(self):
        self.assertEqual(measure.message('One.\n\nTwo.'), ['One.', '', '', 'Two.'])
        lines = measure.message('This is a long sentence that needs more than a line. And here is another one, which is even longer than the first one was.')
        self.assertTrue(all(measure.width(line) < measure.MESSAGE_WIDTH for line in lines))
        self.assertEqual(measure.width('\u00a0'), measure.width(' '))
        self.assertLess(measure.width('\u202f'), measure.width(' '))

    def test_lines_without_spaces(self):
        self.assertEqual(text_space.filled('赤い*石*を{@action}で', {'play.action_button': ['ボタン']}), '赤い{石}を{ボタン}で')
        self.assertEqual(list(measure.line_words('キーをギュッと')), ['キー', 'を', 'ギュッ', 'と'])
        self.assertEqual(measure.split('a  b', 'sNovaLetters', 100), ['a  b'])
        self.assertEqual(measure.width('　', 'sNovaLetters'), 6)
        self.assertEqual(measure.width('　', 'sNovaSans'), 17)
        self.assertEqual(text_space.lines('何？　村だ！', 36), ['何？', '村だ！'])
        self.assertEqual(text_space.lines('何？　村だ！', 66), ['何？　村だ！'])
        # Ten pixels for each sign, including those that do not have a drawing yet.
        with patch.object(measure, 'width', lambda text, font: 10 * len(text)):
            self.assertEqual(text_space.lines('行く。「行こう！」', 30), ['行く。', '「行こ', 'う！」'])
            self.assertEqual(text_space.lines('門のABC123を開く', 60), ['門の', 'ABC123', 'を開く'])
            self.assertEqual(text_space.lines('村の１２３４階', 40), ['村の', '１２３４', '階'])
            self.assertEqual(text_space.lines('鍵を{action button}で使う', 160), ['鍵を', '{action button}で', '使う'])
            self.assertEqual(text_space.lines('赤い{石}を取る', 50), ['赤い', '{石}を', '取る'])
            self.assertEqual(measure.message('一二三四五六七。八九十十一十二十三十四', 'test', 31),
                             ['一二三', '四五', '六七。', '八九十', '十一十', '二十', '三十四'])
            self.assertEqual(measure.message('一二三四五六七八九十', 'test', 31), ['一二三', '四五六', '七', '八九十'])
            self.assertEqual(list(measure.line_words('一、二。三！四？（五）「六」')), ['一、', '二。', '三！', '四？', '（五）', '「六」'])
            self.assertEqual(text_space.lines('이 마을에서 만나요', 50), ['이', '마을에서', '만나요'])
            self.assertEqual(text_space.lines('이 마을에서는', 30), ['이', '마을에', '서는'])

    def test_japanese_phrases(self):
        self.assertEqual(measure.message('反乱軍の村へようこそ！　悪さをしたら、サルラックの穴行きだぞ！'),
                         ['反乱軍の村へようこそ！', '悪さをしたら、サルラックの', '穴行きだぞ！'])
        self.assertEqual(text_space.lines('道具を拾ったときにメッセージを表示します。', 127),
                         ['道具を拾ったときに', 'メッセージを', '表示します。'])
        self.assertEqual(text_space.lines('入手メッセージの表示を切り替える。', 127), ['入手メッセージの', '表示を切り替える。'])
        for word in ('お守り', 'ご用', '切り替え', '引き返す', '思い出', '持ち主'):
            self.assertEqual(text_space.lines('話、' + word + 'あいうえお', 48)[0], '話、', word)
        self.assertEqual(text_space.lines('あいうえおかきくけこ', 96), ['あいうえおかき', 'くけこ'])
        info = '敵の動きを止める。小さな敵なら倒せる。道具も引きよせる。'
        self.assertEqual(text_space.lines(info, int(322 / 0.92)), [info])

    def test_square_labels_and_titles(self):
        for key in ('options.touch_way.2', 'options.keys.status', 'play.glass.status'):
            self.assertEqual(text_space.too_long({key: ['ステータス']}), [])
            self.assertTrue(text_space.too_long({key: ['ステータスス']}))
        title = {'items.got': ['{item}を手に入れた！'], 'items.kinstone.red.got': ['赤の*しあわせのカケラ*']}
        self.assertEqual(text_space.too_long(title), [])
        title['items.kinstone.red.got'] = ['赤' * 30]
        self.assertTrue(text_space.too_long(title))

    def test_turn_before_a_japanese_question(self):
        guard = '反乱軍の村へようこそ！　悪さをしたら、サルラックの穴行きだぞ！'
        self.assertEqual(measure.message(guard, answers=True),
                         ['反乱軍の村へようこそ！', '', '', '悪さをしたら、サルラックの', '穴行きだぞ！'])

    def test_turn_after_a_whole_sentence(self):
        joke = "You must be made of cheese, because you're looking Gouda! I know, good right? I'm such a stud!"
        intro = 'What do you think of my pick-up line?'
        self.assertEqual(measure.message(f'{intro} "{joke}'), measure.message(f'{intro}\n\n"{joke}'))
        self.assertEqual(measure.message('Well.\nI have a question\nfor you.', answers=True), ['Well.', '', '', 'I have a question', 'for you.'])
        self.assertEqual(measure.message('A.\nB C.\nD\nE.'), ['A.', 'B C.', '', 'D', 'E.'])
        self.assertEqual(list(measure.cut_sentences('Quartz (pink)\nTopaz (orange)\nJade (green)\nRuby (red)\nThe end.')), [])
        gems = '水晶（桃色）\nトパーズ（オレンジ）\nトルコ石（水色）\nシトリン（黄）'
        self.assertEqual(list(measure.cut_sentences(gems)), [])
        self.assertEqual(len(list(measure.thoughts(gems))), 4)
        self.assertEqual(list(measure.cut_sentences('The last\n\nbreath.')), [(1, 'The last', 'breath.')])
        self.assertEqual(list(measure.cut_sentences('One\ntwo\nthree\nfour.')), [(1, 'three', 'four.')])


class GameTests(unittest.TestCase):
    """What lies in game/text now."""

    @unittest.skipUnless(shutil.which('node'), 'node is not here')
    def test_language_of_the_browser(self):
        subprocess.run(['node', ROOT / 'engine/tests/browser_languages.mjs'], check=True, timeout=30)

    def test_the_game_can_use_all_of_it(self):
        english = po.english(translations.TEXT / 'en')
        self.assertEqual([str(finding) for path in translations.files() for finding in translations.look_at(po.read(path), english) if finding.kind == 'wrong'], [])

    def test_published_languages_stay_in_the_game(self):
        """A complete translation can still be marked as a draft and disappear from the menu."""
        packed = additions.languages(ROOT / 'game')
        offered = {line.split()[0] for line in packed['text/languages.txt'].decode().splitlines()}
        for code in ('de', 'es', 'fr', 'he', 'it', 'ja', 'ko', 'nl', 'pl', 'pt-BR', 'ru', 'tr', 'zh-Hans', 'zh-Hant'):
            self.assertIn(code, offered)
            self.assertIn(f'text/{code}.po', packed)

    def test_the_language_setting_is_recognisable_after_switching(self):
        for language in map(po.read, translations.files()):
            if language.in_the_game:
                row = next(entry for entry in language.entries if entry.key == 'options.language')
                self.assertIn('Language', row.texts[0], language.path)

    def test_every_language_has_every_text(self):
        """Whoever writes a new one in English brings the others along. `python3 tools/beyond.py text` counts what is missing, `text de` names it."""
        english = po.english(translations.TEXT / 'en')
        languages = [language for language in map(po.read, translations.files()) if language.in_the_game]
        self.assertEqual([str(finding) for language in languages for finding in translations.look_at(language, english) if finding.kind == 'missing'], [])

    def test_every_place_has_a_text(self):
        """A key that was renamed would be measured no more, and nobody would hear of it."""
        keys = [entry.key for entry in po.english(translations.TEXT / 'en')]
        self.assertEqual([pattern for place in text_space.places() for pattern in place.keys if not any(text_space.fnmatchcase(key, pattern) for key in keys)], [])

    def test_english_has_space_everywhere(self):
        self.assertEqual(text_space.too_long({entry.key: entry.english for entry in po.english(translations.TEXT / 'en')}), [])

    def test_the_drawings_of_each_catalogue(self):
        for code, name in letter_pages.NAMES.items():
            path = translations.TEXT / f'{code}.po'
            rows = letter_pages.drawings(code)
            signs = letter_pages.signs(po.read(path)) if path.exists() else set(rows)
            for c in sorted(signs | set(name)):
                self.assertIn(c, rows)
                if c == '　':
                    continue
                ink = rows[c][:400]
                self.assertTrue(any(ink), c)
                self.assertTrue(any(ink[20 * y + x] for y in range(4, 16) for x in range(3, 15)), c)
                self.assertGreater(max(rows[c][800:2400]), 127, c)
                self.assertGreater(max(rows[c][2400:]), 127, c)

    def test_only_the_needed_letters_are_packed(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'text').mkdir()
            (root / 'touch').mkdir()
            language = po.File(header='Language: ja\nX-In-The-Game: no\n', entries=[po.Entry('play.glass.bag', 'Bag', texts=['バッグ'])])
            language.entries.append(po.Entry('village.grave.stupid', 'Arrow', texts=['A1\n→']))
            po.write(language, root / 'text/ja.po')
            files = letter_pages.pages(root)
            self.assertEqual(files['letters/names/signs'].decode(), ''.join(dict.fromkeys(''.join(letter_pages.NAMES.values()))))
            self.assertEqual(set(files['letters/ja/signs'].decode()), set('バッグ→'))
            self.assertEqual(len(files['letters/ja/pixels']), 4 * 800)
            self.assertEqual(len(files['letters/ja/heading']), 4 * 1600)
            self.assertEqual(len(files['letters/ja/world']), 4 * 1600)
            self.assertIn('グ 900'.encode(), files['touch/ja/glass'])

    def test_clear_menus_keep_polish_and_turkish_accents(self):
        for font in ('sNovaSans', 'sNovaSerif'):
            self.assertEqual(measure.missing('ĄąĆćĘęŁłŃńÓóŚśŹźŻżÇçĞğİıÖöŞşÜü', font), [])

    def test_russian_uses_the_same_strokes_as_latin(self):
        self.assertEqual(measure.width('АРТ', 'sNovaLetters'), measure.width('APT', 'sNovaLetters'))
        self.assertEqual(measure.width('АРТ'), measure.width('APT'))
        self.assertGreater(measure.width('Ж'), measure.width('Г'))
        self.assertGreater(measure.width('Ш', 'sNovaSerif'), measure.width('Г', 'sNovaSerif'))
        label = po.Entry('play.glass.pause', 'Pause', texts=['Пауза'])
        rows = letter_pages.drawings('ru')
        on_glass = letter_pages.glass(po.File(entries=[label]), rows)
        for c in 'ПАУЗ':
            self.assertIn(f'{c} '.encode(), on_glass)

    def test_hebrew_letters_and_names(self):
        rows = letter_pages.drawings('he')
        letters = {chr(i) for i in range(0x5d0, 0x5eb)}
        self.assertEqual(set(rows), letters)
        for start, stop in [(0, 400), (800, 2400), (2400, 4000)]:
            self.assertEqual(len({row[start:stop] for row in rows.values()}), len(letters))
        for font in ['sFont_Blue', 'sNovaLetters', 'sNovaSans', 'sNovaSerif']:
            self.assertLess(measure.width('י', font), measure.width('ש', font))
        catalogue = po.read(translations.TEXT / 'he.po')
        self.assertTrue(catalogue.in_the_game)
        self.assertEqual(catalogue.field('X-Language-Name'), letter_pages.NAMES['he'])
        pack = letter_pages.pages(ROOT / 'game')
        self.assertTrue(set('עברית') <= set(pack['letters/names/signs'].decode()))
        self.assertTrue(letters <= set((pack['letters/he/signs'] + pack['letters/names/signs']).decode()))
        self.assertIn('touch/he/glass', pack)

    def test_local_drawings_take_priority_over_names(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'text').mkdir()
            language = po.File(header='Language: zh-Hant\n', entries=[po.Entry('menus.title', 'Chinese', texts=['中文'])])
            po.write(language, root / 'text/zh-Hant.po')
            files = letter_pages.pages(root)
            self.assertEqual(files['letters/zh-Hant/signs'].decode(), '中文')
            self.assertEqual(files['letters/zh-Hant/heading'][:1600], letter_pages.drawings('zh-Hant')['中'][800:2400])
            self.assertNotIn('letters/zh-Hans/pixels', files)

    def test_whole_sentences_in_every_language(self):
        english = {entry.key: entry.english for entry in po.english(translations.TEXT / 'en')}
        cuts = []
        for path in [None, *translations.files()]:
            texts = english.copy()
            if path:
                texts.update({entry.key: entry.texts for entry in po.read(path).entries if all(entry.texts)})
            for key, text in self.messages(texts):
                where = f'{path.stem if path else "en"} {key}'
                plain = text_space.filled(text, texts)
                for page, last, first in measure.cut_sentences(plain):
                    cuts.append(f'{where} page {page}: {last} / {first}')
                if key.endswith('.asks') or key in ('dungeon.pezo.tells', 'village.barmaid.creep', 'dungeon.stranger.hearts', 'dungeon.stranger.magic'):
                    if len(measure.message(plain.replace('|', ''), answers=True)) % 3 == 0:
                        cuts.append(f'{where} leaves no line for the answers')
        self.assertFalse(cuts, '\n'.join(cuts))

    @staticmethod
    def messages(texts):
        for key, forms in texts.items():
            if text_space.is_message(key) or (key.startswith('items.') and key.endswith('.info')):
                for text in forms:
                    yield key, text
        # The task ends the sentence, and some effects come with their own line breaks.
        for key in texts:
            if key.startswith('play.curse.effect.'):
                for task in ('kill', 'open', 'buy', 'rupees', 'hearts', 'heart_container'):
                    for action in texts['play.curse.' + task]:
                        yield f'{key} + {task}', texts['play.curse.message'][0].replace('{effect}', texts[key][0]).replace('{task}', action)

    def test_the_glass_has_all_capitals(self):
        there = {line.split(' ')[0] for line in (ROOT / 'game/touch/letters.txt').read_text(encoding='utf-8').splitlines()}
        self.assertEqual([letter for letter in measure.base_widths('sNovaLetters') if letter.isalpha() and letter.upper() != letter.lower() and len(letter.upper()) == 1 and letter.upper() not in there], [])


class WrittenTests(unittest.TestCase):
    """Words in a script or in the program that a player would read."""
    SCRIPT = '''
function NovaTest_Draw(name) {
    static labels = ["Open", "sword"];
    var layer_name = "ObjsFloor_";
    if (name == "Hidden words are compared here") return Say("menus.yes");
    NovaUI_Text(10, 20, "Hello there, " + name + "!");
    NovaMenu_Hints([NovaHint_Item("Random")]);
    show_debug_message("Nobody reads this one");
    beyond_place("The place for the log");
    return "Two words";
}
function NovaTest_Do(inside) { return inside ? "LEAVE" : "Ride|"; }
'''
    PROGRAM = '''
#include "app/first_page.h"
void Test::draw() {  // "A remark"
    constexpr const char* kWord = "Loading";
    log_line("This is for the log");
    if (!read("touch/controls.png")) error = "The file is missing";
    page_.show({texts_->say(text::start_loading), "or a sentence", -1, true});
}
'''

    def setUp(self):
        place = tempfile.TemporaryDirectory()
        self.addCleanup(place.cleanup)
        self.game, self.list, self.app = (Path(place.name) / name for name in ('game', 'written_texts.txt', 'app'))
        for folder in ('scripts', 'objects', 'text/en'):
            (self.game / folder).mkdir(parents=True)
        self.app.mkdir()
        (self.game / 'scripts/NovaTest.gml').write_text(self.SCRIPT, encoding='utf-8')
        (self.game / 'text/en/village.po').write_text('', encoding='utf-8')

    def test_words_are_found_and_names_are_not(self):
        self.assertEqual([text for _, _, text in written_texts.written(self.game)], ['Open', 'Hello there, ', 'Random', 'Two words', 'Ride|'])

    def test_the_list_only_gets_shorter(self):
        self.list.write_text('# Why\nscripts/NovaTest.gml\n  Open\n  Hello there,\n  Random\n  Two words\n  Ride|\n', encoding='utf-8')
        self.assertEqual(written_texts.look(self.game, self.list, self.app), [])
        self.list.write_text('scripts/NovaTest.gml\n  Open\n  Hello there,\n  Random\n  Three words\n  Ride|\n', encoding='utf-8')
        wrong = written_texts.look(self.game, self.list, self.app)
        self.assertEqual(len(wrong), 2)
        self.assertIn('NovaTest.gml:10: "Two words"', wrong[0])
        self.assertIn('"Three words" any more', wrong[1])

    def test_words_in_the_program(self):
        (self.app / 'test.cpp').write_text(self.PROGRAM, encoding='utf-8')
        (self.app / 'other.cpp').write_text('void draw() { write("This one shows nothing to anybody"); }', encoding='utf-8')
        self.assertEqual(written_texts.in_program(self.app), [('engine/app/test.cpp', 4, 'Loading'), ('engine/app/test.cpp', 7, 'or a sentence')])
        (self.game / 'text/en/village.po').unlink()  # the words of the scripts still stand in them
        self.list.write_text('scripts/NovaTest.gml\n  Three words\nengine/app/test.cpp\n  *\n', encoding='utf-8')
        self.assertEqual(written_texts.look(self.game, self.list, self.app), [])
        self.list.write_text('', encoding='utf-8')
        self.assertEqual(len(written_texts.look(self.game, self.list, self.app)), 2)

    def test_no_words_in_the_game(self):
        self.assertEqual(written_texts.look(), [])


if __name__ == '__main__':
    unittest.main()
