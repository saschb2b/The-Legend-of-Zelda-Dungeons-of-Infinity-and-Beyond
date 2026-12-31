"""Finds the texts of the scripts in a folder and reads them.

Two layouts are understood:
  scripts/NAME.gml, objects/OBJECT/EVENT.gml, rooms/ROOM/Create.gml and libraries/*/{scripts,objects}/ (see game/README.md)
  gml_GlobalScript_NAME.gml, gml_Object_OBJECT_EVENT.gml  the names that GameMaker gives to the pieces of code of a game file
"""
import bisect
import re

import gml


EVENTS = {'Create': 0, 'Destroy': 1, 'Alarm': 2, 'Step': 3, 'Collision': 4, 'Keyboard': 5, 'Mouse': 6, 'Other': 7, 'Draw': 8, 'KeyPress': 9,
          'KeyRelease': 10, 'Trigger': 11, 'CleanUp': 12, 'Gesture': 13, 'PreCreate': 14}
OBJECT_CODE = re.compile(rf'gml_Object_(.+)_((?:{"|".join(EVENTS)})_\w+)$')


class Text:
    """One file. `what` is 'script', 'event' or 'room', `owner` the script, object or room, `event` a name like Step_0."""

    def __init__(self, path, shown, what, owner, event=''):
        self.shown, self.what, self.owner, self.event = shown, what, owner, event
        self.text = path.read_text(encoding='utf-8').lstrip('\ufeff')
        self.tree, self.lines = None, None

    def line(self, at):
        if self.lines is None:
            self.lines = [m.start() for m in re.finditer('\n', self.text)]
        return bisect.bisect_left(self.lines, at) + 1

    def place(self, node):
        return f'{self.shown}:{self.line(node.at)}'

    @property
    def code(self):
        """The name of its piece of code in a game file."""
        return f'gml_GlobalScript_{self.owner}' if self.what == 'script' else f'gml_{"Object" if self.what == "event" else "Room"}_{self.owner}_{self.event}'


def ordered(folder, pattern):
    # Windows compares paths without case. Script numbers and the network rules must match a clean Linux build.
    return sorted(folder.glob(pattern), key=lambda path: path.parts)


def find(folder):
    """Every text of a folder, always in the same order."""
    found = []
    if (folder / 'scripts').is_dir() or (folder / 'objects').is_dir():
        for root in [folder, *ordered(folder / 'libraries', '*')]:
            found += [Text(p, p.relative_to(folder).as_posix(), 'script', p.stem) for p in ordered(root / 'scripts', '*.gml')]
            found += [Text(p, p.relative_to(folder).as_posix(), 'event', p.parent.name, p.stem) for p in ordered(root / 'objects', '*/*.gml')]
        found += [Text(p, p.relative_to(folder).as_posix(), 'room', p.parent.name, p.stem) for p in ordered(folder / 'rooms', '*/*.gml')]
    else:
        for path in ordered(folder, 'gml_*.gml'):
            event = OBJECT_CODE.match(path.stem)
            if event:
                found.append(Text(path, path.name, 'event', event[1], event[2]))
            elif path.stem.startswith('gml_GlobalScript_'):
                found.append(Text(path, path.name, 'script', path.stem.removeprefix('gml_GlobalScript_')))
            elif path.stem.startswith('gml_Room_'):
                room, _, event = path.stem.removeprefix('gml_Room_').rpartition('_')
                found.append(Text(path, path.name, 'room', room, event))
    return found


FUNCTION = re.compile(r'^function\s+(\w+)', re.MULTILINE)
WORD = re.compile(r'\w+')


def read(folder, names, trouble):
    """The texts with their trees. `trouble(place, why)` hears about those that cannot be read."""
    texts, macros = [], {}
    found = find(folder)
    if not found:
        trouble(folder, 'there are no scripts')
    for text in found:
        functions = FUNCTION.findall(text.text)
        if names.is_left_out(text.owner):
            names.left_out.update(functions)
            names.used_outside.update(WORD.findall(text.text))
        else:
            names.left_out.difference_update(functions)
            texts.append(text)
    for text in texts:
        try:
            gml.read_macros(text.text, macros, text.shown)
        except gml.Trouble as problem:
            trouble(f'{text.shown}:{problem.line}', problem.why)
    for text in texts:
        try:
            text.tree = gml.parse(text.text, macros, text.shown)
        except gml.Trouble as problem:
            trouble(f'{text.shown}:{problem.line}', problem.why)
    return [text for text in texts if text.tree]
