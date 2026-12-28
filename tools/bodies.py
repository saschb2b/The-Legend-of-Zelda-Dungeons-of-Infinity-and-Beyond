"""beyond.py bodies: one page with every body that the view builds, build/bodies/index.html. A program that is made from the same functions as the game
(engine/catalogue) builds each of them alone and says who has built what. The page needs no server and nothing from others. It shows the game's drawings, so
it stays on this computer."""
import base64
import collections
import contextlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

import body_faults
import body_places
import body_rooms
import body_twins
from shared import BUILD, ROOT, Problem, fingerprint, free_place, git, lock, mark_of, needs, note_down, original, say, slot

OUT = BUILD / 'bodies'
NOTES = BUILD / 'bodies-notes'  # no tool makes it, so it is not among what can be thrown away
HELP = """Each has its name, its states, its drawing, the file and the function that build it, its triangles in the best and in the smallest quality, pictures from all sides,
where it stands and how often, and what a machine finds wrong with it. WORDS are parts of a name, a key, a file or a function: whatever has all of them is
listed here, too, and shown from all sides on build/bodies/found.png. Without WORDS all of them are on one picture as well, build/bodies/all.png."""
AREAS = ('everywhere', 'forest', 'castle', 'basement', 'prison', 'catacombs', 'sewers', 'village', 'lanmola', 'ruins', 'temple', 'mines', 'moldorm', 'fortress', 'last-floor', 'arcade', 'winter')
FEW = 10  # so many states fit in their full size on a sheet
# Which pictures of a strip are what the game's camera sees, the body from the side, the same of what the game draws, and from behind Link, and how many it has
OF_GAME, FROM_SIDE, SIDE_DRAWN, BEHIND_LINK, SIGHTS = 8, 10, 11, 12, 13
WIDE = 1560  # of a sheet: whoever looks at a larger one gets it smaller
AT_ONCE = 6  # so many files are compiled without a place in the line of the builds
UNKNOWN = 3  # what the program gives back if a body is not known
STAYS = 6 * 3600  # so many seconds the pictures of an older page stay, because somebody may still have it open
# What the pictures depend on besides the bodies themselves
DRAWS = ('engine/catalogue/portraits.*', 'engine/catalogue/judge.*', 'engine/catalogue/sources.*', 'engine/catalogue/program')


# --- The program ----------------------------------------------------------------------------------------------------------

def make_program(tree, now, jobs=5):
    """Builds it if something has changed, with a view that tells of its functions, in a folder of its own. What one checkout has compiled the others take
    from the cache: no path in it names the checkout. If a few files are left, that does not wait behind whole builds."""
    out = tree / 'build/bodies'
    folder, notes, log = out / 'program', out / 'built.txt', out / 'build.txt'
    program = folder / 'bodies'
    if notes.exists() and notes.read_text() == f'{now} {mark_of(program)}':
        return program
    from scene import forget_blind
    cache = ['-DCMAKE_CXX_COMPILER_LAUNCHER=ccache'] if shutil.which('ccache') else []
    settings = dict(os.environ, CCACHE_BASEDIR=str(tree), CCACHE_NOHASHDIR='1')
    prepare = ['cmake', '-S', tree / 'engine', '-B', folder, '-G', 'Ninja', '-DBEYOND_TRACES=ON', f'-DCMAKE_CXX_FLAGS=-ffile-prefix-map={tree}=.', *cache]

    def run(call, to=subprocess.PIPE, **more):
        return subprocess.run([*map(str, call)], stdout=to, stderr=subprocess.STDOUT, text=True, errors='replace', env=settings | more)

    def make(jobs, *how, **more):
        return run(['nice', '-n', '5' if jobs < 5 else '12', 'ninja', '-C', folder, f'-j{jobs}', *how, 'bodies'], **more)

    def left():
        """Takes what the cache has. Gives back how many files nobody has compiled yet: this once there is no compiler for them."""
        told = make(4, '-k0', CCACHE_PREFIX='false', CCACHE_PREFIX_CPP='false').stdout
        return told.count('FAILED: ') + forget_blind(folder)

    with log.open('w') as text:
        done = not run(prepare, text).returncode
        many = left() if cache else AT_ONCE + 1
        with contextlib.nullcontext() if many <= AT_ONCE else slot('build'):
            many = left() if cache and many > AT_ONCE else many  # others may have compiled some in the meantime
            if many:
                say(f'compiles {many} files of the program behind the page, the log is {log}')
            done = done and not make(3 if many <= AT_ONCE else jobs, to=text, CCACHE_RECACHE='1').returncode
    if not done:
        wrong = [line for line in log.read_text(errors='replace').splitlines() if re.search('error|undefined reference', line, re.I)]
        raise Problem('\n'.join([f'The build failed, see {log}', *wrong[:20]]))
    notes.write_text(f'{now} {mark_of(program)}')
    if tree != ROOT:  # An older state never changes, so nobody compiles it again: 90 MB.
        shutil.rmtree(folder / 'CMakeFiles', ignore_errors=True)
        for part in folder.glob('*.a'):
            part.unlink()
    return program


def make_pack(tree, now):
    """Our additions to the game. Some drawings are there. The one of build/stage belongs to the game that somebody may be playing."""
    stage, notes = tree / 'build/bodies/stage', tree / 'build/bodies/packed.txt'
    pack = stage / 'beyond.pack'
    if notes.exists() and notes.read_text() == f'{now} {mark_of(pack)}':
        return pack
    done = subprocess.run([sys.executable, '-B', str(tree / 'engine/tools/stage.py'), str(tree / 'game'), str(stage), '--original', str(original() / 'game.droid')], capture_output=True, text=True)
    if done.returncode:
        raise Problem(f'The additions cannot be packed: {(done.stdout + done.stderr).strip()[-2000:]}')
    notes.write_text(f'{now} {mark_of(pack)}')
    return pack


def state_of(tree):
    """What the answers of its program depend on"""
    return [fingerprint(('engine', ':!engine/tests', ':!engine/app', ':!engine/library', ':!engine/tools', ':!*.md'), tree), fingerprint(('game',), tree), fingerprint(DRAWS)]


def run(tree, to, *more):
    """Asks the program of a checkout, once it is up to date. What it says goes to this file, and what it draws beside that. Gives back what that depends on."""
    needs('cmake', 'ninja', 'c++', why='The page of all bodies')
    out = tree / 'build/bodies'
    for folder in (out, to.parent):
        folder.mkdir(parents=True, exist_ok=True)
    with lock('bodies', folder=out):
        built, packed, draws = now = state_of(tree)
        call = make_program(tree, built), original() / 'game.droid', make_pack(tree, packed), to.parent, to, draws, *more
        done = subprocess.run(['nice', '-n', '5', *map(str, call)], capture_output=True, text=True)
    if done.returncode:
        raise Problem(done.stderr.strip() if done.returncode == UNKNOWN else f'The program behind the page failed ({done.returncode}): {done.stderr.strip()[-2000:]}')
    return now


def listed(tree=ROOT, to=OUT / 'bodies.json'):
    """What the program of a checkout says of all bodies. It draws what is not drawn yet. If nothing has changed, what it said the last time is still right,
    unless another commit with the same bodies has said it: then this one still has no program, and that knows the names of the functions."""
    notes = to.with_suffix('.txt')
    if not (notes.exists() and notes.read_text() == ' '.join(state_of(tree)) and are_drawn(to) and (tree / 'build/bodies/program/bodies').exists()):
        notes.write_text(' '.join(run(tree, to)))
    return json.loads(to.read_text())


def ask(tree=ROOT, name='bodies'):
    """The same with the names of the functions that have built them"""
    needs('addr2line', why='The page of all bodies')
    told, program = listed(tree, OUT / f'{name}.json'), tree / 'build/bodies/program/bodies'
    told['functions'] = name_functions(program, told['bodies'], tree)
    told['twins'], told['copies'] = body_twins.twins(told['functions'], tree), body_twins.copies(tree)
    boxes, users = of_boxes(told['functions'], tree), collections.defaultdict(set)
    for body in told['bodies']:
        for call in body['calls']:
            users[call[1]].add(body['name'])
    for body in told['bodies']:
        body['by'] = builders_of(body, told['functions'], users) or [boxes]
    return told


def are_drawn(told):
    """Whether all pictures and shapes that the program has told of are there"""
    if not told.exists():
        return False
    there = {path.name for folder in ('pictures', 'shapes', 'drawings') for path in (told.parent / folder).glob('*')}
    told = json.loads(told.read_text())
    needed = {f'{told["paints"]}.png'}
    for body in told['bodies']:
        needed |= {f'{body[name]}{end}' for name, end in (('look', '.png'), ('look', '-low.png'), ('shape', '.js'), ('low', '.js')) if name in body} | {f'{name}.js' for name in body.get('drawn', ())}
    return needed <= there


# --- Who has built what ---------------------------------------------------------------------------------------------------

def plain(name):
    """A function as one calls it: without our namespace, what is in its brackets, and the lambdas in it."""
    name = name.replace('beyond::', '').replace('(anonymous namespace)::', '')
    name = re.sub(r'::\{lambda.*| \[clone .*', '', name)
    depth, out = 0, ''
    for letter in name:
        depth += letter in '(<'
        if not depth:
            out += letter
        depth -= letter in ')>'
    return re.sub(r'( const)?&*$', '', out.strip()).split(' ')[-1] or name


def told_above(path, line, texts={}):
    """The comment above a function, which says what it is."""
    if path not in texts:
        texts[path] = path.read_text(errors='replace').splitlines() if path.is_file() else []
    lines, at = texts[path], line - 2
    while 0 <= at < len(lines) and lines[at].startswith(('template', '[[')):
        at -= 1
    found = []
    while 0 <= at < len(lines) and lines[at].strip().startswith('//') and not lines[at].strip().startswith('// ---'):
        found.insert(0, lines[at].strip().lstrip('/').strip())
        at -= 1
    return ' '.join(found)


TAKES = re.compile(r'(Modeller|ShapeMaker|SolidFaces|PropFaces|ShapeFaces)&|beyond::Corner, std::allocator<beyond::Corner> >&')


def all_builders(program):
    """The places in the program of all functions of the view that take something to put faces into, whether a body needs them or not."""
    lines = subprocess.run(['nm', '-C', '--defined-only', str(program)], capture_output=True, text=True).stdout.splitlines()
    return {f'{int(line.split()[0], 16):x}' for line in lines if ' beyond::' in line and TAKES.search(line) and not re.search(r'lambda|\[clone|std::make_unique', line)}


def name_functions(program, bodies, tree=ROOT):
    """Every function that has built something: its name, file, line and comment. The calls of all bodies get numbers in this list. What a lambda did, its
    function did. Those that build something but no body come last."""
    places = sorted({call[1] for body in bodies for call in body['calls']})
    places += sorted(all_builders(program) - {*places})
    done = subprocess.run(['addr2line', '-f', '-C', '-e', str(program)], input='\n'.join('0x' + place for place in places), capture_output=True, text=True)
    lines, functions, numbers, whole = done.stdout.splitlines(), [], {}, {}
    for at, place in enumerate(places):
        name, where = lines[at * 2], lines[at * 2 + 1].split(' ')[0]
        file, _, line = where.rpartition(':')
        path = (tree / file).resolve() if file and file != '??' else Path()
        short = path.relative_to(tree / 'engine').as_posix() if path.is_relative_to(tree / 'engine') else path.name
        whole[place] = 'lambda' in name
        key = (plain(name), short)
        if key not in numbers or (functions[numbers[key]]['lambda'] and not whole[place]):
            entry = {'name': key[0], 'file': short, 'line': int(line) if line.isdigit() else 0, 'text': told_above(path, int(line)) if line.isdigit() and not whole[place] else '',
                     'builds': bool(TAKES.search(name)), 'lambda': whole[place]}
            if key in numbers:
                functions[numbers[key]] = entry
            else:
                numbers[key] = len(functions)
                functions.append(entry)
        numbers[place] = numbers[key]
    for body in bodies:
        calls, moved = [], {}
        for at, (by, place, _, count, faces) in enumerate(body['calls']):
            number, above = numbers[place], moved.get(by, -1)
            if above >= 0 and calls[above][1] == number:  # a lambda in its function
                moved[at] = above
                continue
            same = next((i for i, call in enumerate(calls) if call[0] == above and call[1] == number), None)
            if same is None:
                same = len(calls)
                calls.append([above, number, 0, 0])
            calls[same][2] += count
            calls[same][3] += faces
            moved[at] = same
        body['calls'], body['moved'] = calls, [moved.get(at, -1) for at in range(len(body['calls']))]
    for function in functions:
        del function['lambda']
    return functions


def of_boxes(functions, tree=ROOT):
    """The function that makes simple bodies of what a table says. It tells nothing of itself, because everything calls it."""
    path = tree / 'engine/view/solids.cpp'
    line = next((number for number, text in enumerate(path.read_text().splitlines(), 1) if re.match(r'void add_solids\(', text)), 0)
    functions.append({'name': 'add_solids', 'file': 'view/solids.cpp', 'line': line, 'text': 'Bodies of what a table says of them: view/forms.cpp, view/pieces.cpp', 'builds': True})
    return len(functions) - 1


# These only look for whoever builds what they are asked for.
ASKED = re.compile(r'PropBuilder::.*|build_at_once|add_(shape|village_thing|still_thing|body|arcade_machine|arcade_furniture|snow_globe)')
# And these say something about a body, or lay snow upon it.
BESIDE = re.compile(r'(is|has|find|space|flora|cover|plant|lean|turn|tint)_.*|const')


def builders_of(body, functions, users):
    """The innermost function that has made nearly all of it in one call, and those that have called it. The one with the fewest `users` comes first, because
    that is about this body more than about others. Or those that have made it together, the one with most of it first."""
    calls, inside = body['calls'], collections.defaultdict(list)
    for at, call in enumerate(calls):
        inside[call[0]].append(at)

    def name(at):
        return functions[calls[at][1]]['name'] if at >= 0 else ''

    def work(at):
        return calls[at][2] * (1 if functions[calls[at][1]]['builds'] else 1e-6) + sum(work(one) for one in inside[at])

    whole, now, best = sum(calls[at][3] for at in inside[-1]), -1, None
    while whole:
        made = sorted((at for at in inside[now] if calls[at][3] > 0.08 * whole and not BESIDE.fullmatch(name(at))), key=lambda at: -calls[at][3])
        if not made:
            break
        asked, most = now < 0 or ASKED.fullmatch(name(now)), calls[made[0]]
        if most[3] < 0.9 * whole and asked:
            return list(dict.fromkeys(calls[at][1] for at in made))[:4]
        if most[3] < 0.9 * whole or not asked and (len(made) > 1 or most[2] > 1):
            break
        now = made[0]
        if best is None or '::' not in name(now) or ASKED.fullmatch(name(best)):
            best = now
    # What is counted where it is finished says nothing about who made it (shape_maker.h, Props). There whoever has worked most did.
    now = -1 if best is None else best
    while now < 0 or ASKED.fullmatch(name(now)):
        quiet = [at for at in inside[now] if not BESIDE.fullmatch(name(at))]
        if not quiet:
            break
        now = max(quiet, key=lambda at: (work(at), '::' not in name(at)))
    if now < 0 or ASKED.fullmatch(name(now)):
        return []
    around, above = [calls[now][1]], calls[now][0]
    while above >= 0:
        if functions[calls[above][1]]['builds'] and '::' not in name(above) and not ASKED.fullmatch(name(above)):
            around.append(calls[above][1])
        above = calls[above][0]
    return list(dict.fromkeys([min(around, key=lambda number: len(users[number])), *reversed(around)]))


# --- The page -------------------------------------------------------------------------------------------------------------

def make_page(told, again=False, take=lambda kind: False, looks=()):
    """Writes index.html and data.js. Gives back the bodies by their names, each with all of its states. With `again` it counts anew where they stand, and
    of those that somebody wants to `take` there are new pictures of the game in these looks."""
    if again or body_places.missing():
        write_page(told, {}, {}, ())
        say(f'{OUT / "index.html"} has all of them now. Where each stands comes when the game has been counted through')
    places = body_places.places(told['bodies'], again)
    kinds = write_page(told, *places)
    wanted = [kind for kind in kinds if kind['at'] and take(kind)] if looks else []
    if wanted:
        say(f'takes pictures of {len(wanted)} bodies in their rooms')
        missing = body_rooms.take(wanted, looks)
        if missing:
            say(f'No pictures of {", ".join(missing)}. The logs in {body_rooms.OUT} say why')
        kinds = write_page(told, *places)
    return kinds


def write_page(told, counts, best, seeds=body_places.SEEDS):
    notes = NOTES / 'notes.json'  # what somebody has written of them: {name: {"today": …, "around": …, "notes": […], "films": […]}}
    notes, seen, kinds = json.loads(notes.read_text()) if notes.exists() else {}, body_rooms.known(), []
    from body_work import slopes  # which asks this file
    groups = by_name(told['bodies'])
    may = slopes([name for name, _ in groups])
    for name, states in groups:
        kind = {'name': name, 'states': states, 'floors': counts.get(name, {}), 'at': best.get(name), 'endless': bool(body_places.ENDLESS.match(states[0]['key'])), **notes.get(name, {}),
                **({'slopes': may[name]} if name in may else {})}
        kinds.append(kind | body_rooms.of(kind, seen))
    save_page('index', 'data', told, {'kinds': kinds, 'seeds': seeds, 'days': body_places.DAYS, 'tent': body_places.TENT})
    return kinds


def by_name(bodies):
    """(name, its states) in the order of the page"""
    groups = {}
    for body in bodies:
        groups.setdefault(body['name'] or body['key'], []).append(body)

    def order(one):
        area = one[0].split('/')[0]
        return AREAS.index(area) if area in AREAS else len(AREAS), one[0]
    return sorted(groups.items(), key=order)


def save_page(page, data, told, more):
    matters = re.findall(r'\bk([A-Z]\w*)', re.search(r'enum Kind[^{]*\{(.*?)\}', (ROOT / 'engine/view/matter.h').read_text(), re.S)[1])
    paints = OUT / f'drawings/{told["paints"]}.png'
    whole = {**{name: told[name] for name in ('functions', 'twins', 'copies', 'lines', 'surfaces', 'plants', 'shapes', 'rules', 'limits')}, 'shown': shown(), 'areas': AREAS, 'matters': matters, 'paints': data_url(paints), 'seeds': (), **more}
    note_down(OUT / f'{data}.js', 'const DATA=' + json.dumps(whole, separators=(',', ':')) + '\n')
    note_down(OUT / f'{page}.html', (ROOT / 'tools/bodies.html').read_text().replace('src="data.js"', f'src="{data}.js"'))


def data_url(path):
    return 'data:image/png;base64,' + base64.b64encode(path.read_bytes()).decode()


def shown():
    """What the page says of itself at its top, so that nobody takes an old one for a new one: when it was made, and the newest state in it of the branch that this one
    follows (fresh.py)"""
    branch = git('branch', '--show-current')
    follows = branch and git('config', f'branch.{branch}.follows'), git('config', 'beyond.common'), 'origin/main', 'main'
    names = [name for name in follows if name and git('rev-parse', '--verify', '--quiet', name)]
    commit = git('merge-base', 'HEAD', names[0]) if names else ''
    said = {'made': int(time.time()), 'own': len(set(git('diff', '--name-only', commit or 'HEAD', '--', 'engine/view', 'game').splitlines()))}
    return said | ({'branch': names[0], 'commit': commit[:9], 'at': int(git('show', '-s', '--format=%ct', commit))} if commit else {})


def forget():
    """Pictures and shapes that no page of the last hours has shown go, because one may still be open, and with them the page of another comparison. If somebody
    draws new ones just now, they do that."""
    if not (free := free_place([OUT / 'bodies1'])):
        return
    with free:
        told = json.loads((OUT / 'bodies.json').read_text())
        used = {told['paints']} | {body.get(part) for body in told['bodies'] for part in ('look', 'shape', 'low', 'picture')} | {name for body in told['bodies'] for name in body.get('drawn', ())}
        for name in ('changed.html', 'changed.js', 'before.json', 'before.txt'):
            (OUT / name).unlink(missing_ok=True)
        for folder in ('pictures', 'shapes', 'drawings'):
            for path in (OUT / folder).iterdir():
                if path.stem.removesuffix('-low') in used:
                    os.utime(path)
                elif time.time() - path.stat().st_mtime > STAYS:
                    path.unlink()


def make_sheets(cells, columns=1, which=range(SIGHTS)):
    """Strips, or only some of their pictures, each below its line, for whoever cannot turn the page. In two columns they have half their size. Gives back the
    files."""
    from PIL import Image, ImageDraw
    for old in OUT.glob('found*.png'):
        old.unlink()
    side, made = WIDE // columns // len(which), []
    wide, high = side * len(which), side + 16
    many = 1700 // high * columns
    for first in range(0, len(cells), many):
        part = cells[first:first + many]
        sheet = Image.new('RGB', (wide * columns, high * -(-len(part) // columns)), (28, 29, 32))
        for at, (line, state) in enumerate(part):
            cell = Image.new('RGB', (wide, high), (28, 29, 32))
            ImageDraw.Draw(cell).text((6, 2), line.replace('–', '-'), fill=(235, 235, 235))
            if state:
                with Image.open(OUT / f'pictures/{state["look"]}.png') as file:
                    strip, size = file.convert('RGB'), file.height
                for across, one in enumerate(which):
                    if one * size < strip.width:  # Older commits have fewer.
                        cell.paste(strip.crop((one * size, 0, (one + 1) * size, size)).resize((side, side)), (across * side, 16))
            sheet.paste(cell, (at % columns * wide, at // columns * high))
        made.append(OUT / f'found{f"-{len(made) + 1}" * bool(made)}.png')
        sheet.save(made[-1])
    return made


def make_overview(kinds):
    """Each body once, small and as the game looks at it: whoever wants to build something sees with one look whether there is such a thing already."""
    from PIL import Image, ImageDraw
    size, below, columns, areas, rows = 116, 16, 18, {}, []
    for kind in kinds:
        area, name = kind['name'].split('/')
        areas.setdefault(area, []).extend((name, state) for state in usual(kind))
    for area, seen in areas.items():
        cells = [(f'{area}, {len(seen)}', None), *seen]
        rows += [cells[at:at + columns] for at in range(0, len(cells), columns)]
    sheet = Image.new('RGB', ((size + 4) * columns, (size + below) * len(rows)), (28, 29, 32))
    draw = ImageDraw.Draw(sheet)
    for down, row in enumerate(rows):
        for across, (name, state) in enumerate(row):
            x, y = across * (size + 4), down * (size + below)
            draw.text((x + 4, y + (size if state else size // 2)), name, fill=(235, 235, 235) if state else (232, 184, 86))
            if state:
                with Image.open(OUT / f'pictures/{state["look"]}.png') as strip:
                    seen = strip.convert('RGB').crop((OF_GAME * strip.height, 0, (OF_GAME + 1) * strip.height, strip.height))
                sheet.paste(seen.resize((size, size)), (x, y))
    sheet.save(OUT / 'all.png')
    return OUT / 'all.png'


def sheets_of(kinds, told):
    """A few with all their states, or many in one state each"""
    cells = [(f'{told_of(kind, state, told)}, {state["key"]}', state) for kind in kinds for state in kind['states'] if state['faces']]
    if len(cells) <= FEW:
        return make_sheets(cells)
    return make_sheets([(f'{told_of(kind, state, told)}, {seen_on(kind)}', state) for kind in kinds for state in usual(kind)], 2)


def sheets_of_pairs(kinds, told):
    """Of a comparison: what is there now, and on its right what it was before"""
    cells = []
    for kind in kinds:
        pairs = {}  # one side of what is new or gone stays empty
        for state in kind['states']:
            if state['faces']:
                pairs.setdefault((state['key'], state['state'].removesuffix('before').strip()), [None, None])[state['state'].endswith('before')] = state
        cells += [(told_of(kind, state, told) if state else '', state) for pair in pairs.values() for state in pair]
    return make_sheets(cells, 2)


def runs(floors):
    """Floors as one says them: 1–3, 7, the tent"""
    found = []
    for floor in sorted({*map(int, floors)} - {body_places.TENT}):
        if found and found[-1][1] == floor - 1:
            found[-1][1] = floor
        else:
            found.append([floor, floor])
    return ', '.join([str(first) if first == last else f'{first}–{last}' for first, last in found] + ['the tent'] * (str(body_places.TENT) in floors))


def wrongs(kind, rules):
    """What a machine finds wrong with one of its states (engine/catalogue/judge.h)"""
    judged = [state['judged'] for state in kind['states'] if state['faces']]
    worst = [max(numbers) for numbers in zip(*judged)]
    return [f'{wrong} ({number:.1f})' for number, (wrong, most, _) in zip(worst, rules) if number > most]


def usual(kind):
    """The state in which one meets it first, or none if it has no body"""
    return [state for state in kind['states'] if state['faces']][:1]


def largest(kind):
    return max(kind['states'], key=lambda state: state['faces'])


def told_of(kind, state, told):
    """One of its states in a line"""
    by = told['functions'][state['by'][0]]
    return (f'{kind["name"]} {state["state"]}'.strip() + f': {state["faces"] * 2} triangles, {state["simple"] * 2} in the smallest quality, '
            f'engine/{by["file"]}:{by["line"]} {by["name"]}')


def seen_on(kind):
    """Where one meets it, and how often"""
    often = sum(sum(each) / len(each) for each in kind['floors'].values())
    return f'floors {runs(kind["floors"])}, {often:.1f}{" rooms" * kind["endless"]} in a game {kind["at"][-1]}'.strip() if kind['floors'] else 'nowhere in three games'


# --- What has changed -----------------------------------------------------------------------------------------------------

def looks_alike(one, other):
    """Whether two bodies do from all sides, near and far. An older library has fewer pictures of each, and drew what the game's camera sees in another order:
    then only the others count."""
    strips = [[OUT / f'pictures/{body["look"]}{end}.png' for body in (one, other)] for end in ('', '-low')]
    if one.get('sights') == other.get('sights'):
        return all(first.read_bytes() == second.read_bytes() for first, second in strips)
    from PIL import Image, ImageChops
    for files, of_game in zip(strips, (OF_GAME, 1)):
        first, second = (Image.open(path).convert('RGB') for path in files)
        side = first.height
        for at in range(min(first.width, second.width) // side):
            box = at * side, 0, (at + 1) * side, side
            if at != of_game and ImageChops.difference(first.crop(box), second.crop(box)).getbbox():
                return False
    return True


def differs(one, other):
    """Whether a body looks different from any side, or has another number of faces. Its corners may have moved so little that nobody sees it."""
    if one['look'] == other['look']:
        return False
    return any(one[number] != other[number] for number in ('faces', 'simple', 'around') if number in one and number in other) or not looks_alike(one, other)


def compare(base, asked):
    """A page of its own with what another commit has built in another way, each body with what it was before."""
    from before import files
    tree = files(base)
    if not (tree / 'engine/catalogue').is_dir():
        raise Problem(f'{tree.name[:9]} is from before there was a list of all bodies, so there is nothing to compare with.')
    now, was = ask(), ask(tree, 'before')
    first, found = len(now['functions']), []
    now['functions'] += was['functions']  # their numbers begin behind ours
    for body in was['bodies']:
        body['by'] = [number + first for number in body['by']]
        body['calls'] = [[by, number + first, *rest] for by, number, *rest in body['calls']]
    old = {(body['key'], body['state']): body for body in was['bodies']}
    for body in now['bodies']:
        before = old.pop((body['key'], body['state']), None)
        if before is None or bool(before['faces']) != bool(body['faces']) or body['faces'] and differs(before, body):
            found += [body, *([before | {'name': body['name'], 'state': f'{body["state"]} before'.strip()}] if before else [])]
    found += [body | {'state': f'{body["state"]} before'.strip()} for body in old.values()]
    kinds = [{'name': name, 'states': states, 'floors': {}, 'at': None} for name, states in by_name(found)]
    kinds = [kind for kind in kinds if asked(kind, now)]
    save_page('changed', 'changed', now, {'kinds': kinds, 'base': git('log', '-1', '--format=%h %s', tree.name)})
    for kind in kinds:
        print(kind['name'], *(f'  {state["state"] or "now"}: {state["faces"] * 2} triangles, {state["simple"] * 2} in the smallest quality' for state in kind['states']), sep='\n')
    print(f'{len(kinds)} bodies are not as in {tree.name[:9]}', *sheets_of_pairs(kinds, now), OUT / 'changed.html', sep='\n')
    return 0


# --------------------------------------------------------------------------------------------------------------------------

def bodies(given):
    import body_work  # which asks this file
    if (done := body_work.main(given)) is not None:
        return done
    words = [word.lower() for word in given.words]

    def asked(kind, told):
        texts = [kind['name'], *(state['key'] for state in kind['states']), *(told['functions'][call[1]][part] for state in kind['states'] for call in state['calls'] for part in ('name', 'file'))]
        return all(any(word in text.lower() for text in texts) for word in words)

    if given.mended or given.renew:
        return body_faults.mended(given.renew)
    if given.base:
        return compare(given.base, asked)
    if given.films and not words:
        raise Problem('Films take long. Say of what: beyond.py bodies weathercock --films')
    told = ask()
    kinds = make_page(told, given.count, lambda kind: asked(kind, told), (*(body_rooms.PICTURES if given.rooms else ()), *(['film'] if given.films else ())))
    forget()
    if words:
        found = [kind for kind in kinds if asked(kind, told)]
        for kind in found:
            print(f'{told_of(kind, largest(kind), told)}, {seen_on(kind)}', *wrongs(kind, told['rules']), sep='\n  ')
        print(f'{len(found)} of {len(kinds)}', *sheets_of(found, told), sep='\n')
    else:
        print('each once, on one picture:', make_overview(kinds))
    print(f'{len(kinds)} bodies in {len(told["bodies"])} states: {OUT / "index.html"}')
    return 0
