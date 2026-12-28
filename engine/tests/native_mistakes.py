#!/usr/bin/env python3
"""Checks that the compiler finds the mistakes in scripts and says where they are.

  engine/tests/native_mistakes.py

Needs nothing. The message that a line has to give stands in the line itself, behind `//!`. All other lines must not give any.
"""
import sys
import tempfile
from pathlib import Path

sys.path.append(str(Path(__file__).absolute().parents[1] / 'compiler'))
sys.path.append(str(Path(__file__).absolute().parents[1] / 'tools'))

import compile as compiler  # noqa: E402
import output
from names import THINGS, Names
from words import Words

SCRIPTS = {
    'scripts/Calls.gml': '''
        function Add(a, b = 1) { return a + b; }
        function Sum() { var all = 0; for (var i = 0; i < argument_count; i++) all += argument[i]; return all; }
        function Add(a) { return a; }                      //! the function Add is already in scripts/Calls.gml:2
        function Call_Them() {
            Add(1);
            Add(1, 2, 3);                                  //! Add cannot take 3 arguments
            Sum(1, 2, 3);
            Nobody_Wrote_This(1);                          //! there is no function Nobody_Wrote_This
            var f = method(self, function(a) { return a; });
            f(1, 2);
            return abs(1, 2);                              //! abs cannot take 2 arguments
        }
        function Animal() constructor { legs = 4; }
        function Bird() : Animal() constructor { legs = 2; }
        function Fish() : Plant() constructor { legs = 0; }  //! the constructor that it inherits from is not there''',
    'scripts/Variables.gml': '''
        enum Colour { Red, Green = 5, Blue }
        enum Mood { Good = Colour.Blue + 1, Bad = Colour.Pink }  //! the value of an enum has to be a whole constant
        enum Colour { Black }                              //! the enum Colour is already in scripts/Variables.gml:2
        #macro kLimit 10
        function Use_Variables(lamp) {
            var never;
            global.is_set = kLimit;
            lamp.is_lit = true;
            if (variable_global_exists("perhaps")) return global.perhaps;
            if (lamp.is_lit) return global.is_set;
            if (never) return Colour.Blue;                 //! the local variable never never gets a value
            if (lamp.is_lid) return Mood.Good;             //! nothing ever sets is_lid
            if (global.is_sett) return 1;                  //! nothing ever sets global.is_sett
            if (vk_nothing) return 2;                      //! compiler/constants.txt has no vk_nothing
            if (mouse_x > 0) return 3;                     //! this engine does not have GameMaker's variable mouse_x
            fps = 60;                                      //! fps cannot be changed
            oLamp = 3;                                     //! only a variable can be changed
            return Mood.Ugly;                              //! the enum Mood has no Ugly
        }''',
    'scripts/Others.gml': '''
        function Next_Place() { global.place++; return global.place; }
        function Make_Things(what) {
            global.place = 0;
            global.list = [];
            global.list[Next_Place()] += what;
            global.list[Next_Place()].x += what;           //! the variable is worked out twice here, which changes something: use a local variable
            instance_create_layer(0, 0, "Things", oLamp, {hp: 5});
            instance_create_layer(0, 0, "Things", oLamp, what);  //! write a struct in curly braces: the compiler has to see which variables the new instance gets
            try { Next_Place(); } finally { global.place = 0; }  //! `finally` cannot be compiled
        }''',
    'scripts/Words.gml': '''
        function Say_Things(won, key) {
            show_debug_message(Say("shop.price", {count: 3}) + Say(won ? "arcade.won" : "arcade.lost"));
            for (var i = 0; i < array_length(SayAll("village.gambler")); i++) show_debug_message(Say("shop.price", {count: i}));
            Say("shop.prize");                             //! game/text/en has no text shop.prize
            show_debug_message(Say(["arcade.won", "arcade.lost"][won]));
            Say(["arcade.won", "arcade.draw"][won]);       //! game/text/en has no text arcade.draw
            Say(key);                                      //! Say needs the key of a text between two ", so that everybody can find who says it
            Say("shop.price");                             //! the text needs a value for {count}
            Say("arcade.won", {count: 3});                 //! the text has no {count}
            Say("shop.price", key);                        //! write the values of a text in curly braces, {count: 3}
            SayAll("village.smith");                       //! SayAll needs what stands before the numbers in "village.gambler.1", "village.gambler.2", and game/text/en has no such texts
        }''',
    'scripts/__input_config_verbs.gml': '''
        function __input_config_verbs() { return verbs; }  //! nothing ever sets verbs''',
    'scripts/No_End.gml': '''
        function No_End() {                                //! the block that begins here has no end
            if (true) { return 1;
        }''',
    'scripts/No_Value.gml': '''
        function No_Value() {
            return 1 + ;                                   //! expected a value, found ';'
        }''',
    'scripts/No_Sign.gml': '''
        var a = 1;
        a = a ` 2;                                         //! cannot read '` 2;                '
        ''',
    'scripts/No_Statement.gml': '''
        5;                                                 //! expected an assignment or a call, found 5.0''',
    'objects/oLamp/Step_0.gml': 'hp -= 1; if (hp < 0) instance_destroy();',
    'objects/oLamp/Collision_oMoth.gml': 'hp -= other.hp;',
    'objects/oLamp/Collision_oWasp.gml': '//! there is no event Collision_oWasp',
    'objects/oLamp/Stepp_0.gml': '//! there is no event Stepp_0',
    'objects/oLamp/Step.gml': '//! there is no event Step',
    'objects/oGate/Step_0.gml': '//! there is no object oGate',
}


def expected():
    for path, text in SCRIPTS.items():
        for number, line in enumerate(text.split('\n'), 1):
            _, mark, message = line.partition('//! ')
            if mark:
                yield f'{path}: {message}' if text.startswith('//!') else f'{path}:{number}: {message}'


def main():
    known = {kind: [] for kind in [*THINGS, 'audio_groups', 'scripts', 'start_codes']}
    known['objects'] = ['oLamp', 'oMoth']
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        for path, text in SCRIPTS.items():
            (folder / path).parent.mkdir(parents=True, exist_ok=True)
            (folder / path).write_text(text, encoding='utf-8')
        found = []
        report = lambda place, why: found.append(f'{place}: {why}')
        words = {'texts': {'shop.price': ['count'], 'arcade.won': [], 'arcade.lost': [], 'village.gambler.1': [], 'village.gambler.2': []}, 'values': ['count']}
        program = compiler.analyse(folder, Names(known, None, compiler.LIBRARIES), report, Words(words))
        output.write_all(program, folder / 'out', report)
    wanted = set(expected())
    for message in sorted(wanted - set(found)):
        print('not found:   ', message)
    for message in sorted(set(found) - wanted):
        print('not expected:', message)
    if set(found) == wanted:
        print(f'all {len(wanted)} mistakes are found')
    return set(found) != wanted


if __name__ == '__main__':
    sys.exit(main())
