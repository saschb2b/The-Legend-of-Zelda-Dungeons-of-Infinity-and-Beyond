"""What stands around the rounds of work on a body (body_meshes.py): the plan before its first triangle, the form that counts from then on, somebody else who
compares, and what the next one should know (engine/docs/BODIES.md). beyond.py bodies calls this."""
import base64
import json
import math
import re
import secrets
import time

import bodies
import body_faults
import body_meshes as meshes
import body_places
from body_meshes import FAR, LEVELS, NEAR, OUT, SCREENS
from shared import ROOT, Problem, git, near, note_down, shared

LEDGER = ROOT / 'engine/tests/bodies_learned.jsonl'
READINGS = ROOT / 'engine/docs/readings', shared() / 'readings'  # what the drawings mean, one file for each body. The second one is only on this computer
LISTS = 'LIGHT.md', 'OTHER.md'                                   # beside them: on which bodies light is painted, and which are another thing than what is drawn
ROWS = 'UPRIGHT.md'                                              # and which rows of a drawing show a top, and so lie, and which a front, and so stand
TODAY = re.compile(r'^\*\*Today:?\*\*.*?(?=^\*\*|^#|\Z)', re.M | re.S)  # what a reader said of the body as it was then. It ages, so the repository has none
KEYS, ANSWERS = OUT / 'blind/key', OUT / 'blind/answers.json'
SEVEN = ('everywhere/pot', 'everywhere/chest', 'everywhere/skull', 'everywhere/wall-light', 'fortress/wizard', 'mines/cart', 'village/house')  # they stand for all
BLANK = '…'                                                      # of a plan, for whoever makes the body
AT_ONCE = 1.7                                                    # so many triangles for one that the camera of the game sees: the others are on its other sides
RADII = (1, 1.5, 2, 3, 4, 6, 8, 12, 16, 24)                      # of round parts, in pixels of the game

PLAN = """- How a remake of today would show it, in two or three sentences: …
- What today's body shows that has to stay. Count it, from its picture, at least six things: …
- How the thing stands in a real room. Which rows of its drawing are its top, and so level, and which its front, and so upright: …
- What gets better than today, at least two things. None of them is "fewer triangles": …
- Is today's form right, as its drawing means it? Then it is given, `--form NAME --today`, and only its surface is made anew. If not, what is wrong with it: …
- Which functions of today's code are the sculpture and stay (file, names), and what changes in them: …
- Then its surface. Shells, one for each piece of material, and along which lines of the form their edges run: …
- What touches what, and with which face or shared line: …
- How each material shines, and what belongs into its skin (never the light and shade of the drawing): …
- What nobody ever sees and is left out: …
- What moves, and around which axis: …
- The far level is the near one without: …
- Which other bodies the changed functions build: …
- Expected: … triangles near, … far"""

QUESTIONS = """Answer from the pictures alone. A and B are the same thing, built in two ways, and one of them is new. On the right is how the game itself draws it.
  1. In which does one know the thing at once, also in the smallest picture?
  2. Which one is the better modern version of what the drawing means? Count what each of them shows: is anything missing in one that the other has?
  3. In which does light lie better on edges and round parts? Does any face look broken, dark or like a facet where it should be round?
  4. Is anything open, cut off, in the air, sticking out, or lying in something else? In which?
  5. Which one would you put into the game? A or B only if it wins in the large pictures and in the smallest one, else same.
  6. And which one for somebody who stands in front of it, as in the second picture? There it has to stand like the real thing. A, B or same."""
SAYS = ('A', 'B', 'same')
ANSWER = 'A|B|same A|B|same "what disturbs in the other one, or in both" --by YOUR-NAME'  # of the fifth question, and of the sixth
VIEWS = (('better', 'from above'), ('behind', 'from behind Link'))  # what somebody who compares says of each, as `new`, `old` or `same`


# --- Before the first triangle --------------------------------------------------------------------------------------------

def only(word):
    """One body as it is now: (its name, its states, the commit from before the work on it, the limits)"""
    found, limits = meshes.ask([word])
    if len(found) != 1:
        meshes.one_of(word, [name for name, *_ in found])
    return *found[0], limits


def seen_on(name, key):
    """Where one meets it, and how often. Counting the rooms takes half an hour, so nobody does that for this line."""
    kept = bodies.OUT / 'bodies.json'
    if body_places.missing() or not kept.exists():
        return 'nobody has counted yet where (beyond.py bodies)'
    counts, best = body_places.places(json.loads(kept.read_text())['bodies'])
    return bodies.seen_on({'floors': counts.get(name, {}), 'at': best.get(name), 'endless': bool(body_places.ENDLESS.match(key))})


def drawn_as(name, key):
    """Whether a room has its drawing as the library does"""
    kept = bodies.OUT / 'bodies.json'
    told = json.loads(kept.read_text())['bodies'] if kept.exists() and not body_places.missing() else []
    body = next((one for one in told if one['key'] == key and one.get('tiles')), None)
    if not body:
        return []
    right, all_, floor, room = body_places.laid(body, body_places.places(told)[0].get(name, {}))
    if not right:
        return []  # things draw it, or no floor of three games has it
    return [f'The game has its drawing just like this: floor {floor}, room {room}.' if right == all_ else
            f'**No room has its drawing quite like this.** At best {right} of its {all_} tiles lie so, on floor {floor} in room {room}. Look there before you read it.']


def sides(radius, scale):
    """So many has a round part with this radius: then none is off by more than a third of a pixel."""
    seen = radius * scale
    return max(math.ceil(math.pi / math.sqrt(.7 / seen) / 2) * 2, 4) if seen > .7 else 4


def pages(file):
    return [folder / file for folder in READINGS if (folder / file).exists()]


def pages_of(name):
    """What somebody has written of its drawing. If several bodies share a page, its title names all of them."""
    return [path for folder in READINGS for path in sorted(folder.glob('*.md')) if is_among(name, names_in(path.read_text().partition('\n')[0].removeprefix('# ')))]


def reading_of(name):
    """The reading of its drawing, or where that belongs, and which of its rows lie and which stand"""
    rows = ''.join(f'\n\n**Its rows.** {row}' for path in pages(ROWS)[:1] for row in rows_of(name, path))
    for path in pages_of(name):
        return TODAY.sub('', path.read_text().partition('\n')[2]).strip() + rows
    return f'Nobody has read it yet. What do its colours mean, which of them are light and shade, and what form follows? Write {near(READINGS[0] / f"{meshes.file_of(name)}.md")} first: {BLANK}{rows}'


def names_in(words):
    """The bodies that a title or the first cell of a row names, like "ruins/owl, idol". The area of a name goes on until there is another one."""
    area, names = '', []
    for word in re.sub(r' \(.*', '', words).split(', '):
        if '/' in word:
            area = word.partition('/')[0]
        names.append(word if '/' in word else f'{area}/{word}')
    return names


def is_among(name, names):
    """Whether this body is one of these. everywhere/rail are the rails of all areas."""
    return name in names or f'everywhere/{name.partition("/")[2]}' in names


def rows_of(name, path):
    """What a list says of this body, a sentence for each of its rows"""
    head = []
    for line in path.read_text().splitlines():
        cells = [cell.strip() for cell in line.strip('| ').split('|')]
        if not line.startswith('|'):
            head = []
        elif not head:
            head = cells
        elif is_among(name, names_in(cells[0])):
            yield '. '.join(f'{title}: {cell}' for title, cell in zip(head[1:], cells[1:]))


def weak(name):
    """What others found wrong with it as it is"""
    found = [f'- {row}' for file in LISTS for path in pages(file)[:1] for row in rows_of(name, path)]
    for path in pages_of(name):
        if said := TODAY.search(path.read_text()):
            day = time.localtime(path.stat().st_mtime)
            found.append(f'- On {day.tm_mday} {time.strftime("%B", day)}, and perhaps not any more: {" ".join(said[0].partition("**")[2].partition("**")[2].split())}')
    return found or ['Nobody has said it.']


def plan(word):
    """Writes the sheet with which work on a body begins. Its maker fills in the blanks, and its rounds stand below."""
    name, states, commit, limits = only(word)
    path, state = meshes.plan_of(name), max(states, key=lambda state: state['meshes'][NEAR]['covered'])
    if path.exists():
        print(f'There is a plan already, it goes on: {path}')
        return 0
    wide, deep, tall = (most - least for least, most in zip(state['least'], state['most']))
    most = [meshes.allowed(state['meshes'][level], limits) for level in LEVELS]
    radii, scales = [radius for radius in RADII if radius <= max(wide, deep) / 2 + 1], (SCREENS[1][1], SCREENS[0][1])
    rows = [('triangles that one sees from the camera of the game, at most', *(f'{one:.0f}' for one in most)),
            ('so with those on its other sides about', *(f'{one * AT_ONCE:.0f}' for one in most)),
            ('what is narrower than this is skin and no form', *(f'{1 / scale:.1f} pixels of the game' for scale in scales)),
            ('sides of a round part, by its radius in pixels of the game', *(', '.join(f'{radius:g}: {sides(radius, scale)}' for radius in radii) for scale in scales))]
    text = [f'# {name}', '',
            f'Where one meets it: {seen_on(name, state["key"])}. States: {" | ".join(dict.fromkeys(one["state"] or "as one meets it first" for one in states))}.',
            f'It is {wide:.0f} pixels of the game wide, {deep:.0f} deep and {tall:.0f} high, and covers {state["meshes"][NEAR]["covered"]:.0f} of them. On the screen that is '
            + ', '.join(f'{max(wide, 1) * scale:.0f} pixels wide {where}' for where, scale in SCREENS) + '.', *drawn_as(name, state['key']), '',
            '| | near: High, Best, behind Link | far: Low, Medium |', '| --- | --- | --- |', *(f'| {" | ".join(row)} |' for row in rows), '',
            f'Today, {state["state"] or "as one meets it first"}:', '', '```', meshes.told_of(state, limits), '```', '',
            '## What its drawing means', '', reading_of(name), '', '## What is weak today', '', *weak(name), '',
            f'## Plan. Every {BLANK} has to go before you build', '', PLAN, '', '## Rounds', '']
    path.parent.mkdir(parents=True, exist_ok=True)
    note_down(path, '\n'.join(text) + '\n')
    meshes.note_round(name, states, commit, limits)
    print('\n'.join(text[:-3]), *meshes.sheets_of(name, state, 1, commit), meshes.below([meshes.drawing(state, 768)], path.with_suffix('.png')), path, sep='\n')
    return 0


def form(word, today, because):
    """What one sees is measured against the form from before the work on it, which is given if it is right, or from now on against this new one."""
    if not (today or because):
        raise Problem('Was its form right before, as its drawing means it? Then that is given: beyond.py bodies --form NAME --today. Only if it was wrong this one takes its place: '
                      'beyond.py bodies --form NAME --because "what was wrong with it"')
    name, states, _, _ = only(word)
    meshes.keep_form(name, [] if today else states)
    meshes.note_in_plan(name, f'the form is {"that of before" if today else f"a new one, because {because}"}. From here on its surface')
    print(f'{name}: what one sees is measured against {"what it was before the work on it" if today else "this form"} from now on. Now its surface: beyond.py bodies {name} --mesh')
    return 0


# --- Somebody else compares -----------------------------------------------------------------------------------------------

def is_new(state):
    """Whether one could see a difference to what it was before the work on it"""
    return any(meshes.looks_new(state, level, since=-1) for level in LEVELS)


def keys():
    """Which letter is the new one, written so that nobody reads it by accident: {name: {"new": "A", "shape": …}}"""
    return json.loads(base64.b64decode(KEYS.read_text())) if KEYS.exists() else {}


def answers():
    return json.loads(ANSWERS.read_text()) if ANSWERS.exists() else {}


def shapes_of(states):
    return ' '.join(state['shape'] for state in states)


def blind(words):
    if not words:
        raise Problem('Of which body? beyond.py bodies --blind NAME')
    found, _ = meshes.ask(words)
    known, made = keys(), []
    for name, states, _ in found:
        looks, left = meshes.looks_of([state for state in states if is_new(state)])
        if not looks:
            print(f'{name}: there is nothing to compare, it looks as before')
            continue
        new = 'AB'[secrets.randbelow(2)]
        known[name] = {'new': new, 'shape': shapes_of(states)}
        pairs = [[meshes.label(meshes.in_light(state['look'] if letter == new else state['before'][-1]['look'], state),
                               f'{letter} {meshes.called(state, states)}'.strip() + f': {meshes.LIGHT}' * (letter == 'A')) for letter in 'AB'] for state in looks]
        path = OUT / f'blind/{meshes.file_of(name)}.png'
        for old in path.parent.glob(f'{path.stem}-[2-9].png'):
            old.unlink()
        sheets = [meshes.below(sum(pairs[at:at + meshes.FEW], []), path.with_stem(f'{path.stem}-{at // meshes.FEW + 1}') if at else path) for at in range(0, len(pairs), meshes.FEW)]
        made.append((name, '\n'.join(map(str, sheets)) + f'\n{left} more look different and are not in there.' * bool(left)))
    if made:
        note_down(KEYS, base64.b64encode(json.dumps(known).encode()).decode())
        print(QUESTIONS, *(f'{path}\nThen: python3 tools/beyond.py bodies --answer {name} {ANSWER}' for name, path in made), sep='\n')
    return 0


def verdicts(said):
    """What somebody has said of both views. Until 27 December 2026 nobody was asked for the second one."""
    return [(said.get(view, said['better']), where) for view, where in VIEWS]


def in_words(said):
    first, second = ('both as good' if better == 'same' else f'the {better} one better' for better, _ in verdicts(said))
    return first if first == second else f'{first} {VIEWS[0][1]}, {second} {VIEWS[1][1]}'


def answer(words, by):
    if len(words) < 4 or not {*words[1:3]} <= {*SAYS}:
        raise Problem(f'beyond.py bodies --answer NAME {ANSWER}')
    if not by or by in (ROOT.name, git('branch', '--show-current')):
        raise Problem('Whoever has built it does not answer. --by says who has looked, and that is somebody else.')
    known, told = keys(), answers()
    name = meshes.one_of(words[0], known)
    found = {view: 'same' if word == 'same' else 'new' if word == known[name]['new'] else 'old' for (view, _), word in zip(VIEWS, words[1:3])}
    told.setdefault(name, []).append({'at': time.strftime('%d.%m. %H:%M'), 'by': by, 'shape': known[name]['shape'], **found, 'why': ' '.join(words[3:])})
    note_down(ANSWERS, json.dumps(told, indent=1, ensure_ascii=False))
    meshes.note_in_plan(name, f'{by} finds {in_words(found)}: {" ".join(words[3:])}')
    print(f'{name}: A was {"the new one" if known[name]["new"] == "A" else "that from before"}, so {by} finds {in_words(found)}.')
    return 0


# --- Done -----------------------------------------------------------------------------------------------------------------

def missing(name, states, limits):
    """What there is no excuse for, what else is left to do, and what the last one has said who has compared this state"""
    said = [one for one in answers().get(name, []) if one['shape'] == shapes_of(states)][-1:]
    poorer, later, left, path = [], [], [], meshes.plan_of(name)
    for state in states:
        for level, wrong in zip(('near', 'far'), meshes.wrongs(state, limits)):
            for one in wrong:
                (poorer if one.endswith(meshes.PINK) else later if meshes.LATER in one else left).append(f'{state["state"] or "first state"}, {level}: {one}')
    found = {better for one in said for better, _ in verdicts(one)}
    if 'new' in found and 'old' not in found:
        poorer = []
    if not path.exists():
        left.append('there is no plan (--plan)')
    elif BLANK in path.read_text().partition('\n## Plan')[2].partition('\n## Rounds')[0].partition('\n')[2]:
        left.append(f'the plan still has blanks: {near(path)}')
    left += [f'{near(path)} still says what was wrong with it: take its row out, or say there what is left' for path in (READINGS[0] / file for file in LISTS) if path.exists() and any(rows_of(name, path))]
    if not said and any(map(is_new, states)):
        poorer.append('nobody else has compared it as it is now (--blind)')
    elif 'old' in found:
        poorer.append(f'{said[0]["by"]} finds {in_words(said[0])}: {said[0]["why"]}')
    elif found == {'same'} and meshes.form_of(name).exists():
        poorer.append(f'{said[0]["by"]} finds both as good. A new form has to win, from above or from behind Link. If it cannot, that of before is given again (--form {name} --today)')
    return later + poorer, left, said


def done(words, because):
    if len(words) != 2:
        raise Problem('beyond.py bodies --done NAME "what the next one should know"')
    name, states, _, limits = only(words[0])
    refused, left, said = missing(name, states, limits)
    if refused or (left and not because):
        every, later = refused + left, [one for one in refused if meshes.LATER in one]
        print(f'{name} is not done:', *(f'  {one}' for one in every[:20]), *[f'  and {len(every) - 20} more'] * (len(every) > 20), sep='\n')
        if later:
            print('Behind Link there is a depth buffer, so what is only right because it is drawn later is missing there. No reason excuses that.')
        if len(refused) > len(later):
            print('Nothing replaces a body that loses anything against it, whatever the reason. Somebody else has to find the new one better (--blind).')
        if not refused:
            print('If something has to stay as it is: the same with --because "why", then that is entered, too.')
        return 1
    first, was = states[0], (states[0].get('before') or [{}])[-1].get('meshes')
    many = [[mesh['triangles'] for mesh in one] if one else None for one in (was, first['meshes'])]
    entry = {'at': time.strftime('%Y-%m-%d'), 'name': name, 'rounds': len(meshes.rounds()[name]['rounds']) if name in meshes.rounds() else 0, 'was': many[0], 'now': many[1],
             'better': said[0]['better'] if said else None, 'behind': verdicts(said[0])[1][0] if said else None, 'why': said[0]['why'] if said else None, 'left': left, 'because': because,
             'learned': words[1]}
    enter(entry)
    body_faults.note_mesh(name, states, limits)
    print(told_of(entry), f'It is entered in {near(LEDGER)}, and its numbers in {near(body_faults.MESHES)}. If the page had it as open or hovering: beyond.py bodies --mended', sep='\n')
    return 0


def entries():
    return [json.loads(line) for line in LEDGER.read_text().splitlines()] if LEDGER.exists() else []


def enter(entry):
    with LEDGER.open('a') as text:
        text.write(json.dumps(entry, ensure_ascii=False) + '\n')


def told_of(entry):
    """An entry of the ledger in a line"""
    if 'slopes' in entry:
        return f'{entry["name"]} ({entry["at"]}) slopes by nature: {entry["slopes"]}'
    was = f'{entry["was"][NEAR]} -> ' if entry['was'] else ''
    return (f'{entry["name"]} ({entry["at"]}, {entry["rounds"]} round{"s" * (entry["rounds"] != 1)}, {was}{entry["now"][NEAR]} triangles near, {entry["now"][FAR]} far): {entry["learned"]}'
            + (f' Exceptions, because {entry["because"]}: {"; ".join(entry["left"][:4])}' if entry['left'] else ''))


def learned(words):
    found = [entry for entry in entries() if all(word in told_of(entry).lower() for word in words)]
    print(f'{sum("learned" in entry for entry in found)} bodies are done.', *map(told_of, found[-40:]), sep='\n')
    return 0


# --- What does not stand upright ------------------------------------------------------------------------------------------

def slopes(names):
    """Those of these that may lean, as somebody has said: {name: why}"""
    return {name: entry['slopes'] for entry in entries() if 'slopes' in entry for name in names if is_among(name, [entry['name']])}


def excuse(word, why, names):
    """One of these names may lean, or the same thing in all of its areas"""
    fit = meshes.fits(word, names)
    things = {name.split('/')[-1] for name in fit}
    if len(things) != 1:
        raise Problem(f'Of what? beyond.py bodies --leaning NAME --because "why". These lean: {", ".join(fit or names)}')
    enter({'at': time.strftime('%Y-%m-%d'), 'name': fit[0] if len(fit) == 1 else f'everywhere/{things.pop()}', 'slopes': why.rstrip('.')})
    print(f'{told_of(entries()[-1])}. It is entered in {near(LEDGER)}')
    return 0


def leaning(words, because):
    """All that lean, the worst first, with pictures from the side: an eye that goes around a body may see another form of it than the game draws for its own camera.
    What several areas have is there once. What slopes by nature gets a reason and stands behind the others."""
    told = bodies.listed()
    counts, at = body_places.places(told['bodies'])[0], [name for name, *_ in told['limits']].index(meshes.LEANS)
    found = {}  # {name: (degrees, the state that leans most, its level)}
    for name, states in bodies.by_name(told['bodies']):
        levels = [(abs(meshes.lean(mesh)[0]), state, mesh) for state in states if state['faces'] for mesh in state['meshes'] if mesh['numbers'][at] > mesh['most'][at]]
        if levels and all(word in name for word in words):
            found[name] = max(levels, key=lambda one: one[0])
    if because:
        return excuse(' '.join(words), because, [*found])
    may, alike, cells = slopes(found), {}, []
    for name in found:
        alike.setdefault((name in may, name.split('/')[-1]), []).append(name)
    for (is_fine, _), names in sorted(alike.items(), key=lambda one: (one[0][0], -max(found[name][0] for name in one[1]))):
        _, state, mesh = max((found[name] for name in names), key=lambda one: one[0])
        met, others = sum(sum(each) / len(each) for name in names for each in counts.get(name, {}).values()), ', '.join(name.partition('/')[0] for name in names[1:])
        cells.append((f'{names[0]}{f", also in {others}" * bool(others)}{", " * bool(state["state"])}{state["state"]}: {meshes.leans(mesh)}. Met {met:.0f} times in a game'
                      + (f'. By nature: {may[names[0]]}' if is_fine else ''), state))
    print(f'{len(found) - len(may)} bodies do not stand upright, and {len(may)} more slope by nature.', *(line for line, _ in cells),
          'Each as the game sees it, from the side, from the side as the game draws it, and from behind Link:',
          *bodies.make_sheets(cells, 3, (bodies.OF_GAME, bodies.FROM_SIDE, bodies.SIDE_DRAWN, bodies.BEHIND_LINK)), sep='\n')
    return 0


# --- Which one next -------------------------------------------------------------------------------------------------------

def waste(state, limits):
    """So many of its triangles nobody would miss: those that are never seen, could be merged, or are more than are allowed. In both levels"""
    names = [name for name, *_ in limits]
    share = (names.index('hidden'), names.index('spare'))
    return sum(sum(mesh['counts'][one] for one in share) + max(mesh['seen'] - meshes.allowed(mesh, limits), 0) for mesh in state['meshes'])


def comes_later(states, limits):
    """Of a hundred parts of what one sees of it so many are only there because they are drawn later. In the worst of its states, near and far"""
    at = [name for name, *_ in limits].index('later')
    return [max(state['meshes'][level]['numbers'][at] for state in states) for level in LEVELS], states[0]['meshes'][NEAR]['most'][at]


def order(count):
    """First what is wrong and often met, then what is heavy and often met"""
    told = bodies.listed()
    counts, limits = body_places.places(told['bodies'])[0], told['limits']
    kinds = [(name, [state for state in states if state['faces']]) for name, states in bodies.by_name(told['bodies'])]
    clean = [sum(not any(meshes.too_much(state['meshes'][level], limits) for state in states) for _, states in kinds) for level in LEVELS]
    whole = [sum(states[0]['meshes'][level]['triangles'] for _, states in kinds) for level in LEVELS]
    print(f'{clean[NEAR]} of {len(kinds)} bodies keep every limit in the near level and {clean[FAR]} in the far one. Each once they have {whole[NEAR]} triangles and {whole[FAR]}.')
    lines, later = [], []
    for name, states in kinds:
        state, floors = states[0], counts.get(name, {})
        met = sum(sum(each) / len(each) for each in floors.values())
        wrong = [' '.join(f'{limit[0]} {number:.0f}' for number, most, limit in zip(mesh['numbers'], mesh['most'], limits) if number > most) or 'clean' for mesh in state['meshes']]
        where, (parts, most) = f'{name:30} met {met:5.0f} times in a game, floors {bodies.runs(floors):18}', comes_later(states, limits)
        lines.append((-met * waste(state, limits), f'{where} {state["meshes"][NEAR]["triangles"]:5} triangles. Near: {wrong[NEAR]}. Far: {wrong[FAR]}'))
        if max(parts) > most:
            later.append((-met * max(parts), f'{where} {parts[NEAR]:3.0f}% near, {parts[FAR]:3.0f}% far'))
    print(f'Begin with these. More than {most:g}% of {len(later)} bodies are only seen because they are drawn later, and missing behind Link. That share, times how often one meets it:',
          *(line for _, line in sorted(later)[:count]), sep='\n')
    print('What nobody would miss, times how often one meets it:', *(line for _, line in sorted(lines)[:count]), sep='\n')
    return 0


def main(given):
    """Does what one of the options below asks for. None if nobody has asked for any of them"""
    asked = {'mesh': lambda: meshes.one_round(given.words, given.base), 'plan': lambda: each(plan), 'form': lambda: each(lambda word: form(word, given.today, given.because)), 'blind': lambda: blind(given.words),
             'answer': lambda: answer(given.words, given.by), 'done': lambda: done(given.words, given.because), 'learned': lambda: learned([word.lower() for word in given.words]),
             'order': lambda: order(given.order), 'leaning': lambda: leaning([word.lower() for word in given.words], given.because), 'score': lambda: score(given.base)}

    def each(do):
        if not given.words:
            raise Problem('Of which body? Its NAME belongs behind that')
        return max(do(word) for word in given.words)

    return next((do() for option, do in asked.items() if getattr(given, option)), None)


def score(since):
    """Seven bodies that stand for all: how good a model, a rule or a change of these tools makes them"""
    found, limits = meshes.ask(SEVEN, since)
    for name, states, commit in found:
        state, said = states[0], [one for one in answers().get(name, []) if one['shape'] == shapes_of(states)][-1:]
        was = state['before'][-1]['meshes'] if state.get('before') else state['meshes']
        broken = [[len(meshes.too_much(mesh, limits)) for mesh in one] for one in (was, state['meshes'])]
        print(f'{name:24} since {commit[:9]}: {was[NEAR]["triangles"]:5} -> {state["meshes"][NEAR]["triangles"]:5} triangles near, {was[FAR]["triangles"]:5} -> {state["meshes"][FAR]["triangles"]:5} far. '
              f'Limits broken {broken[0][NEAR]} -> {broken[1][NEAR]} near, {broken[0][FAR]} -> {broken[1][FAR]} far. {meshes.lost(state, NEAR)[0]:.0f}% of what one saw is lost. '
              + (f'{said[0]["by"]} finds {in_words(said[0])}' if said else 'Nobody has compared it'))
    return 0
