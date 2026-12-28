"""beyond.py bodies NAME --mesh: one round of work on a body (engine/docs/BODIES.md). The program behind the page builds only this one, as it is now, and measures
both of its levels. Beside that stands what it was before the work on it began. The numbers come from engine/catalogue/mesh.h, and so do the limits.

The sheets show the game's drawings, so they stay in build/mesh on this computer."""
import json
import re
import shutil
import time

import bodies
from bodies import BEHIND_LINK, OF_GAME
from changes import base
from shared import BUILD, ROOT, Problem, git, note_down, say

OUT = BUILD / 'mesh'
SIDE, FRONT, BACK = 288, 1, 3                 # of the pictures in a strip (bodies.py has more of them): how large they are here, and which is which
SCREENS = (('at 640x480', 2.14), ('at 1080p', 4.8), ('in 4K', 9.6), ('behind Link at 1080p', 12))  # pixels for one of the game
LEVELS = NEAR, FAR = 0, 1
LOST, OUTLINE = 15, 1                         # of a hundred parts of the detail that one saw so many may go, and an outline may move so far, in pixels of the game
DENSE, LEANS = 'dense', 'leans'               # two of the names in kMeshLimits
LATER = 'drawn later'                         # so the limit says that is called so. Behind Link there is a depth buffer, and what is only right by its order is missing
FEW, MANY = 4, 12                             # so many states of a body get a sheet, or so many if the game has a drawing for each of them
PINK = 'the pink places'                      # where to look for what is lost
PAPER, INK = (30, 30, 34), (255, 225, 140)
LIGHT = 'as the game sees it, from behind Link, from beside, from behind, the far level from beside, the far level at 640x480, and the drawing'
COLOURS = 'red: never seen, violet: in the air, orange: runs through others, blue: lies on others, green: nothing below it, yellow: could be merged'


# --- Asking ---------------------------------------------------------------------------------------------------------------

def rounds():
    """What is known of the work on each body: {name: {"base": the commit from before it, "rounds": […]}}"""
    notes = OUT / 'rounds.json'
    return json.loads(notes.read_text()) if notes.exists() else {}


def fits(word, names):
    """The names that somebody means: the area may be left out, and if none is called so, a part of the name will do. The program has the same rule."""
    return [name for name in names if word in (name, name.split('/')[-1])] or [name for name in names if word in name]


def one_of(word, names):
    """The only name that somebody can mean"""
    found = fits(word, sorted(names))
    if len(found) != 1:
        raise Problem(f'"{word}" could be {", ".join(found[:12])}' if found else f'no body has "{word}" in its name')
    return found[0]


def forget(seconds=24 * 3600):
    """Pictures and shapes of yesterday's rounds go. What is still needed of them is made again."""
    for folder in ('pictures', 'shapes'):
        for path in (OUT / folder).glob('*'):
            if path.stat().st_mtime < time.time() - seconds:
                path.unlink()


def ask(words, since=None):
    """These bodies as they are now: ([(name, [its states], the commit from before the work on it)], the limits). What a state was `before` is a list: first
    what it is compared with, which is the form that somebody has kept, and if there is one, last what it was in that commit."""
    known, commits, forms = rounds(), {}, [path.read_text() for path in sorted(OUT.glob('forms/*/list.txt'))]
    for word in words:
        own = {known[name]['base'] for name in fits(word, known) if known[name].get('base')}
        commit = git('rev-parse', '--verify', '--quiet', f'{since}^{{commit}}') if since else own.pop() if len(own) == 1 else base()
        if not commit:
            raise Problem(f'git knows no {since}.')
        commits.setdefault(commit, []).append(word)
    forget()
    found, limits = [], []
    for commit, asked in commits.items():
        before = OUT / f'before-{commit[:12]}.txt'
        OUT.mkdir(parents=True, exist_ok=True)
        note_down(before, ''.join(forms) + listed(shapes_of(commit)))
        bodies.run(ROOT, OUT / 'now.json', before, *asked)
        told = json.loads((OUT / 'now.json').read_text())
        limits = told['limits']
        found += [(name, [state for state in states if state['faces']], commit) for name, states in bodies.by_name(told['bodies'])]
    return found, limits


def listed(shapes):
    return ''.join('\t'.join(map(str, line)) + '\n' for line in shapes)


def scripts(state, folder):
    """The files of its shapes, near and far, and of what the game draws of both, in its order. Libraries from before 27 December 2026 have only the first two."""
    return [folder / f'{name}.js' for name in (state['shape'], state['low'], *state.get('drawn', ()))]


def shapes_of(commit):
    """The key, the state and the shapes of every body in this commit. Its library lies beside its program, for all checkouts."""
    from before import files
    tree = files(commit)
    if not (tree / 'engine/catalogue').is_dir():
        raise Problem(f'{commit[:9]} is from before there was a list of all bodies. Name a later one with --base.')
    folder = tree / 'build/bodies'
    if not (folder / 'bodies.json').exists():
        say(f'asks the library of {commit[:9]}, once for all checkouts, to compare with it')
    told = bodies.listed(tree, folder / 'bodies.json')
    return [(body['key'], body['state'], *scripts(body, folder / 'shapes')) for body in told['bodies'] if 'low' in body]


def form_of(name):
    return OUT / f'forms/{file_of(name)}'


def keep_form(name, states):
    """From now on a body is compared with these states of it. Without any the ones from before the work on it count again."""
    folder = form_of(name)
    if folder.exists():
        shutil.rmtree(folder)
    if states:
        folder.mkdir(parents=True)
        for path in {path for state in states for path in scripts(state, OUT / 'shapes')}:
            shutil.copy(path, folder)
        note_down(folder / 'list.txt', listed((state['key'], state['state'], *scripts(state, folder)) for state in states))


# --- What is wrong --------------------------------------------------------------------------------------------------------

def moved(state, level=NEAR, since=0):
    """How far its outline has moved for the camera of the game, and from elsewhere, in pixels of the game. A single dot is none."""
    if not state.get('before'):
        return 0, 0
    first, *others = (max(out, behind) for _, out, behind in state['before'][since]['moved'][level])
    return tuple(way if way > 0.2 else 0 for way in (first, max(others)))


def lost(state, level, since=0):
    """Of a hundred parts of the detail that the camera of the game saw so many are gone, so many are new, and so far larger fields lie apart. The last number is
    the largest of these from elsewhere. No limit counts there: a body that stands looks other from the side than one that leans."""
    return state['before'][since]['lost'][level] if state.get('before') else (0, 0, 0, 0)


def looks_new(state, level, since=0):
    """Whether one can see a difference, from wherever"""
    return max(lost(state, level, since)) >= 1


def allowed(mesh, limits):
    """So many triangles of it may be seen by the camera of the game."""
    return mesh['most'][[name for name, *_ in limits].index(DENSE)] * mesh['covered']


def lean(mesh):
    """How many degrees it leans back, or below 0 forward, and whether only what the game draws for its own camera does so"""
    whole, drawn = mesh['leans']
    return (drawn, True) if abs(drawn) > abs(whole) else (whole, False)


def leans(mesh):
    degrees, is_drawn = lean(mesh)
    return f'leans {abs(degrees)} degrees {"back" if degrees > 0 else "forward"}{", but only as the game draws it" * is_drawn}'


def too_much(mesh, limits):
    """Which of its numbers are above their limits, in words"""
    said = {DENSE: lambda _: f'one sees {mesh["seen"]} triangles, {allowed(mesh, limits):.0f} are enough', LEANS: lambda most: f'it {leans(mesh)} (at most {most:g}, or as far as its wall)'}
    return [said[name](most) if name in said else f'{round(value, 1):g} {wrong} (at most {most:g})' for value, most, (name, wrong, _) in zip(mesh['numbers'], mesh['most'], limits) if value > most]


def wrongs(state, limits):
    """All that is wrong with a state, for each of its levels"""
    found = []
    for level in LEVELS:
        gone, way = lost(state, level)[0], moved(state, level)[0] if level == NEAR else 0
        found.append([f'{gone:.0f} in a hundred parts of the detail that one saw before are lost (at most {LOST}): {PINK}'] * (gone > LOST)
                     + [f'its outline has moved by {way:.1f} pixels of the game (at most {OUTLINE})'] * (way > OUTLINE) + too_much(state['meshes'][level], limits))
    many, few = (state['meshes'][level]['triangles'] for level in LEVELS)
    if many > 60 and few > many / 2:
        found[FAR].append(f'it has {few / many:.0%} of the triangles of the near one (at most half)')
    return found


def told_of(state, limits):
    """A state in a few lines"""
    before, lines = state.get('before'), []
    for level, (name, wrong) in enumerate(zip(('near', 'far'), wrongs(state, limits))):
        mesh, was = state['meshes'][level], before[-1]['meshes'][level]['triangles'] if before else None
        lines.append(f'  {name}: {mesh["triangles"]} triangles{f" (before {was})" * (was is not None)} in {mesh["parts"]} parts. One sees {mesh["seen"]}, and there may be '
                     f'{allowed(mesh, limits):.0f}. {mesh["hanging"]:.0f} square pixels of undersides have nothing below them' if mesh['triangles'] else
                     f'  {name}: it is made of leaves alone. They have no limits, only what one saw before and its outline count')
        lines += [f'    WRONG: {one}' for one in wrong] or ['    clean'] * bool(mesh['triangles'])
    if before:
        gone, new = ([round(lost(state, level)[which]) for level in LEVELS] for which in (0, 1))
        lines.append(f'  of the detail that the camera of the game saw before {gone[NEAR]}% are lost near and {gone[FAR]}% far. Of what it sees now {new[NEAR]}% and {new[FAR]}% are new. '
                     f'Larger fields differ by {lost(state, NEAR)[2]:.1f}, where 1 is what an eye can just tell')
        (here, there), (far, _) = moved(state), moved(state, FAR)
        lines.append(f'  its outline has moved by {here:.1f} pixels of the game for its camera, {far:.1f} in the far level, and by {there:.1f} from elsewhere' if max(here, there, far) else '  its outline is as before')
        if max(lost(state, level)[3] for level in LEVELS) >= 1:
            lines.append('  from the side and from behind it looks other than before. No number says whether that is better: look at it')
        if len(before) > 1:
            lines.append(f'  from what it was before the work on it its outline is {moved(state, since=-1)[0]:.1f} pixels away, for the camera of the game')
        if state['fit'] and before[0]['fit']:
            lines.append(f'  it covers {state["fit"]:.0%} of its drawing, before {before[0]["fit"]:.0%}')
    return '\n'.join(lines)


# --- Pictures -------------------------------------------------------------------------------------------------------------

def label(picture, text):
    from PIL import Image, ImageDraw, ImageFont
    out = Image.new('RGB', (picture.width, picture.height + 24), PAPER)
    out.paste(picture, (0, 24))
    ImageDraw.Draw(out).text((6, 4), text, font=ImageFont.load_default(14), fill=INK)
    return out


def beside(*pictures):
    from PIL import Image
    out, at = Image.new('RGB', (sum(one.width for one in pictures), max(one.height for one in pictures)), PAPER), 0
    for one in pictures:
        out.paste(one, (at, 0))
        at += one.width
    return out


def below(rows, path):
    from PIL import Image
    out, at = Image.new('RGB', (max(row.width for row in rows), sum(row.height for row in rows)), PAPER), 0
    for row in rows:
        out.paste(row, (0, at))
        at += row.height
    path.parent.mkdir(parents=True, exist_ok=True)
    out.save(path)
    return path


def picture(name):
    from PIL import Image
    with Image.open(OUT / f'pictures/{name}.png') as file:
        return file.convert('RGB')


def in_light(look, state):
    """What one sees of it, in six pictures, and its drawing. The sixth is as large as at 640x480, and only enlarged."""
    from PIL import Image
    near, far = picture(look), picture(f'{look}-low')
    cells = [near.crop((at * SIDE, 0, (at + 1) * SIDE, SIDE)) for at in (OF_GAME, BEHIND_LINK, FRONT, BACK)] + [far.crop((0, 0, SIDE, SIDE))]
    small = max(round(SIDE * SCREENS[0][1] / state['scale']), 8)
    times = max(SIDE // small, 1)
    seen = far.crop((SIDE, 0, 2 * SIDE, SIDE)).resize((small, small), Image.BOX).resize((small * times, small * times), Image.NEAREST)
    cell, off = Image.new('RGB', (SIDE, SIDE), seen.getpixel((0, 0))), (SIDE - seen.width) // 2
    cell.paste(seen, (off, off))
    return beside(*cells, cell, drawing(state))


def drawing(state, side=SIDE):
    """That of the game, as large as fits"""
    from PIL import Image
    out, path = Image.new('RGB', (side, side), (70, 76, 84)), OUT / f'drawings/{state.get("picture")}.png'
    if path.exists():
        with Image.open(path) as file:
            one = file.convert('RGBA')
        times = min(side / one.width, side / one.height)
        times = int(times) or times
        one = one.resize((max(round(one.width * times), 1), max(round(one.height * times), 1)), Image.NEAREST if times >= 1 else Image.LANCZOS)
        out.paste(one, ((side - one.width) // 2, (side - one.height) // 2), one)
    return out


def looks_of(states):
    """One state for each look that one can see: first one for each drawing of the game, like the ten signs of the shops, then others. And how many there was no place for."""
    looks, first, others = {}, {}, []
    for state in states:
        looks.setdefault(state['shape'] + state['low'], state)
    for state in looks.values():
        if first.setdefault(state.get('picture'), state) is not state:
            others.append(state)
    shown = [*first.values()][:MANY] + others[:max(FEW - len(first), 0)]
    return shown, len(looks) - len(shown)


def called(state, states):
    """What tells it from the others: its state, or what the game calls it if several have the same one"""
    keys = {one['key'] for one in states if one['state'] == state['state']}
    return ', '.join(word for word in (state['state'], state['key'] if len(keys) > 1 else '') if word)


def sheets_of(name, state, number, commit, states=()):
    """One with what it was and what it is in light, beside its drawing, and what one does not see any more. And one with every edge and what is wrong there, if it
    is not made of leaves alone."""
    title, before, path = f'{name} {called(state, states or [state])}'.strip(), state.get('before') or [], OUT / (file_of(name) + f'-{number}' * (number > 1))
    changed = [level for level in LEVELS if before and state['shape' if level == NEAR else 'low'] and looks_new(state, level)]
    rows = [label(in_light(before[-1]['look'], state), f'{title} in {commit[:9]}: {LIGHT}')] if before else []
    if len(before) > 1:
        rows.append(label(in_light(before[0]['look'], state), 'its form, before it got this surface'))
    rows.append(label(in_light(state['look'], state), f'{title} now' + f': {LIGHT}' * (not before)))
    for level in changed:
        gone, new, *_ = lost(state, level)
        rows.append(label(picture(before[0]['marked'][level]), f'{("near", "far")[level]}, before and now. Pink: what the camera of the game does not see any more, {gone:.0f}%. '
                                                               f'Blue: what is new, {new:.0f}%. With another outline the other sides are not marked'))
    edges = [label(picture(before[0]['drafts'][NEAR]), f'before: {before[0]["meshes"][NEAR]["triangles"]} triangles')] if changed else []
    edges += [label(picture(state['drafts'][level]), f'{called}: {state["meshes"][level]["triangles"]} triangles') for level, called in ((NEAR, 'now'), (FAR, 'now, the far level'))]
    whole = below(rows, path.with_suffix('.png'))
    return (whole, below([label(edges.pop(0), f'{title}. {COLOURS}'), *edges], path.with_name(f'{path.name}-edges.png'))) if state['meshes'][NEAR]['triangles'] else (whole,)


def file_of(name):
    return re.sub(r'\W+', '-', name)


# --- One round ------------------------------------------------------------------------------------------------------------

def note_round(name, states, commit, limits):
    """A body's rounds stand in its plan, so whoever goes on later sees what has been tried. Gives back how many there are."""
    known, first = rounds(), states[0]
    own = known.setdefault(name, {'rounds': []})
    own['base'] = commit
    wrong, shape = [*dict.fromkeys(one for state in states for part in wrongs(state, limits) for one in part)], ' '.join(state['shape'] for state in states)
    if not own['rounds'] or own['rounds'][-1]['shape'] != shape:
        near, far = (first['meshes'][level]['triangles'] for level in LEVELS)
        own['rounds'].append({'at': time.strftime('%d.%m. %H:%M'), 'shape': shape, 'near': near, 'far': far, 'wrong': len(wrong)})
        note_in_plan(name, f'round {len(own["rounds"])}: {near} triangles near, {far} far. {"; ".join(wrong[:6]) or "Clean"}')
    note_down(OUT / 'rounds.json', json.dumps(known, indent=1))
    return len(own['rounds'])


def plan_of(name):
    return OUT / f'plans/{file_of(name)}.md'


def note_in_plan(name, line):
    if plan_of(name).exists():
        with plan_of(name).open('a') as text:
            text.write(f'- {time.strftime("%d.%m. %H:%M")}, {line}\n')


def one_round(words, since=None):
    if not words:
        raise Problem('Of which body? beyond.py bodies NAME --mesh')
    found, limits = ask(words, since)
    for name, states, commit in found:
        said, (shown, left) = {}, looks_of(states)
        for state in states:
            said.setdefault(told_of(state, limits), []).append(called(state, states) or 'first state')
        print(f'{name}, round {note_round(name, states, commit, limits)}, compared with {"its form" if form_of(name).exists() else commit[:9]}')
        for text, those in said.items():
            print(f' {" | ".join(dict.fromkeys(those[:3]))}{f" | and {len(those) - 3} more" * (len(those) > 3)}', text, sep='\n')
        for number, state in enumerate(shown, 1):
            print(*sheets_of(name, state, number, commit, states), sep='\n')
        if left:
            print(f'{left} more states look different. The page has them: beyond.py bodies {name}')
    return 0
