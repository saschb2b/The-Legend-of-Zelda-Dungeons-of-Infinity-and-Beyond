#!/usr/bin/env python3
"""The one door to the tools of the game. Playing the game fetches the original if it is not there, builds what has changed, and waits for
its turn, because others may work on the same PC.

  tools/beyond.py COMMAND …            COMMAND --help says more about one

See the game
  shot NAME --at 6 --do "…"            plays a scene without a window and takes pictures of it
  film NAME 240:480 --at 6             a film of it, its pictures side by side, and where it jumps or flickers
  gallery 5 8                          every room of these floors, as sheets of twelve
  world                                one room of every area on one sheet, and what sticks out: is it one world?
  tell 11                              which things one sees less well than in the flat view, or too well?
  bodies barrel                        every body that the view builds, from all sides, with its file, its triangles and its rooms
  find oPot 1 2                        the rooms of these floors that have a thing, or are of a kind: find dark 7
  tour players pause                   goes through the menus with a gamepad, --pictures takes pictures of the pages
  play 9:15                            opens the game in a window for a person, on this floor and in this room

Check a change
  check                                everything that this change needs, in a few lines
  tests view_wind                      the small tests of the engine, or some of them
  same                                 does the view leave the game alone?
  twice                                is a picture the same when it is taken again?
  cost 1 6                             what a picture asks of a weak graphics chip, beside the limits
  mali 6:2                             estimate shader steps on a Mali-G31, optional Mesa build
  strict                               the compilers of GitHub, Clang 18 and GCC 13 in Docker

The words of the game
  text                                 its languages: what is missing, old or wrong. `text new it` begins one, `text find bombs` finds a text

Other work
  assets [NAME]                        where pictures and sounds come from, without downloading the game. --csv lists each source
  model out THING                      export a catalogue model such as village/cabinet for Blender
  model proof THING                    compare each state and eight pictures of its room with a commit
  model check THING                    compare the file with its builder
  build                                build/beyond, or the targets that are named
  run COMMAND …                        something else that is heavy, in its turn
  release plan 3.0.0                   the steps from a state of the game to a version that its players find, --help names them
  fresh                                is this checkout on the newest state of all who work on it? merge brings it in
  pr look                              check committed changes and the description before sending a request
  requests                             all open requests in one look: what went in, what is red, what meets main, what nobody has armed
  clean                                what of earlier work can go, --remove removes it

Results are in build/ of this checkout. What all checkouts share is in .build/shared of the main one."""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import shared
from shared import BUILD, ROOT, Problem

SCENE = ROOT / 'engine/tools/scene.py'


def own(words):
    """The words before a --. Those behind it are for the program."""
    return words[:words.index('--')] if '--' in words else words


def taken(words, option, value=False):
    """Takes an option out of the words. Gives back whether it was there, or the word behind it."""
    if option not in own(words):
        return None if value else False
    at = words.index(option)
    words.pop(at)
    if not value:
        return True
    if at == len(words):
        raise Problem(f'{option} needs a value.')
    return words.pop(at)


def misled(folder):
    """What went wrong in a scene that was played to its end: a command of the stage that could not do its work."""
    log = folder / 'log.txt'
    return [line for line in log.read_text(errors='replace').splitlines() if re.match(r'\[stage\] \d+ error', line)] if log.exists() else []


def older(since=None):
    """The folder with the program as it was before the changes of this checkout, or at another commit."""
    from before import program
    from changes import behind
    tree = program(since)
    before, now = (shared.git('log', '-1', '--format=%h %s', commit) for commit in (tree.name, 'HEAD'))
    open_work = ', and what is not committed yet' if shared.git('status', '--porcelain') else ''
    print(f'before: {before}', f'now: {now}{open_work}', *filter(None, [behind(shared.git('rev-parse', tree.name))]), sep='\n', flush=True)
    return tree


def scene(words, before, since):
    """Plays a scene with scene.py, and with `before` or `since` once more with the older program. Gives back its exit code and the folder of
    the older pictures."""
    name = words[0]
    if not re.fullmatch(r'[\w.-]+', name):
        raise Problem(f'A scene has a name of letters and numbers first, not "{name}".')
    try:
        shared.build()
    except Problem as problem:
        raise Problem(f'{problem}\nWhat lies in build/scenes/{name} is older than that.' if (BUILD / 'scenes' / name).exists() else str(problem)) from None
    code = shared.heavy([sys.executable, '-B', SCENE, *words]).returncode
    wrong = misled(BUILD / 'scenes' / name)
    if wrong:
        print('A command of the stage failed, so this does not show what was meant:', *wrong, sep='\n  ')
    if not (before or since) or code or wrong:
        return code or bool(wrong), None
    tree = older(since)
    label = f'{ROOT.name}-{name}'
    played = shared.heavy([sys.executable, '-B', tree / 'engine/tools/scene.py', label, *words[1:]], capture=True)
    folder = BUILD / f'scenes/{name}_before'
    shutil.rmtree(folder, ignore_errors=True)
    (tree / 'build/scenes' / label).rename(folder)
    if played.returncode or misled(folder):
        print('The program before the change could not play this, so there is nothing to compare with:', *played.stdout.splitlines()[-6:], sep='\n  ')
        return code, None
    return code, folder


def pair_of(name, kind):
    """Where the pictures side by side lie. Not with the scene, whose folder is emptied whenever it is played."""
    (BUILD / 'pairs').mkdir(parents=True, exist_ok=True)
    return BUILD / 'pairs' / f'{name}.{kind}'


def shot(words):
    """shot NAME [OPTIONS]: plays a scene without a window and takes pictures of it, build/scenes/NAME/sheet.png and shot_STEP.png.

--shots 260 is taken if nothing is said. --before plays the scene once more with the program as it was before the changes of this checkout:
build/pairs/NAME.png shows both, the older one on the left, and stays when the scene is played again. --base COMMIT does the same with another
older one, like origin/main. --again plays it with the options of the last time. docs/GUIDE.md, section "stage", has the commands for --do and
examples. The options:
"""
    if not words or {'-h', '--help'} & set(words):
        print(shot.__doc__, flush=True)
        return subprocess.run([sys.executable, '-B', str(SCENE), '--help']).returncode
    before, since = taken(words, '--before'), taken(words, '--base', True)
    if not {'--shots', '--again'} & {word.split('=')[0] for word in own(words)}:
        words[1:1] = ['--shots', '260']
    code, was = scene(words, before, since)
    if was:
        from scene import sheet
        from PIL import Image
        folder, both = BUILD / 'scenes' / words[0], []
        for picture in sorted(folder.glob('shot_*.png'), key=lambda path: int(re.search(r'\d+', path.name)[0])):
            if (was / picture.name).exists() and ('_cut' in picture.name) == any('--crop' in word for word in own(words)):
                both += [was / picture.name, picture]
        if both:
            sheet(both, 2, min(Image.open(both[0]).width, 4000 if len(both) < 3 else 1280 if len(both) < 7 else 800), pair_of(words[0], 'png'))
    return code


def film(words):
    """film NAME FROM:TO[:EVERY] [OPTIONS]: a film of these steps, 60 in a second: build/scenes/NAME/film.mp4, and sheet.png with twelve of its
pictures. It also says whether a step is missing and where the picture jumps or flickers.

--crop X:Y:WIDTH:HEIGHT[:FACTOR] looks at this piece of the picture only, and puts it on strip.png in 24 moments, to see how something moves.
film NAME --crop … does that with the film that is there already: look at sheet.png first, and then choose the piece.
--before makes build/pairs/NAME.mp4: on the left the program as it was before the changes of this checkout. All other options are those of
shot."""
    if not words or {'-h', '--help'} & set(words):
        print(film.__doc__)
        return 0
    import films
    shared.needs('ffmpeg', why='Making films')
    before, since, crop = taken(words, '--before'), taken(words, '--base', True), taken(words, '--crop', True)
    folder = BUILD / 'scenes' / words[0]
    made, notes, was = folder / 'film.mp4', folder / 'scene.json', None
    if len(words) > 1:
        if not re.fullmatch(r'\d+:\d+(:\d+)?', words[1]):
            raise Problem(f'The second word says from which step to which, like 240:480, not "{words[1]}".')
        code, was = scene([words[0], '--film', words[1], *words[2:]], before, since)
        if code:
            return code
    elif not crop or not made.exists():
        raise Problem('film NAME FROM:TO makes one.' if not made.exists() else 'film NAME --crop X:Y:WIDTH:HEIGHT cuts a piece out of it.')
    first, last, every = (list(map(int, json.loads(notes.read_text())['film'].split(':'))) + [1])[:3]
    try:
        pictures = films.pictures(made, crop)[::every]
    except films.NoPiece as reason:
        raise Problem(str(reason)) from None
    wanted = len(range(first, last, every))
    print('every step is in it' if len(pictures) == wanted else f'{len(pictures)} pictures for {wanted} steps, so do not trust this film')
    print(*films.judge(pictures, first, every, whole=not crop), sep='\n')
    if crop:
        each = films.strip(made, crop, folder / 'strip.png', len(pictures) * every)
        print(f'{folder / "strip.png"}, from step {first} on, a picture every {each} steps')
    if was and (was / 'film.mp4').exists():
        pair = pair_of(words[0], 'mp4')
        subprocess.run(['nice', 'ffmpeg', '-loglevel', 'error', '-y', '-i', str(was / 'film.mp4'), '-i', str(made), '-filter_complex', 'hstack', '-crf', '18', str(pair)], check=True)
        print(pair)
    return 0


def gallery(given):
    import rooms
    out, against = (given.out or BUILD / 'gallery').resolve(), given.against
    shared.build()
    options = {'quality': given.quality, 'seed': given.seed, 'size': given.size, 'clear': given.clear, 'hud': given.hud, 'kinds': given.kinds}
    told = []
    if given.before or given.base:
        against = BUILD / 'gallery-before'
        told = [f'before: {line}' for line in rooms.unfinished(rooms.gallery(given.floors, against, tree=older(given.base), **options))]
    told += rooms.gallery(given.floors, out, against=against and against.resolve(), **options)
    print(*told, *(sheet for floor in given.floors or rooms.FLOORS for sheet in sorted(out.glob(f'sheet-{floor}-*.png'))), sep='\n')
    return bool(rooms.unfinished(told))


def world(given):
    import world as whole
    shared.build()
    lines, pictures, wrong = whole.make(older(given.base) if given.before or given.base else None)
    print(*lines, *pictures, *wrong, sep='\n')
    return bool(wrong)


def tell(given):
    import tell as telling
    shared.build()
    lines, pictures, wrong = telling.main(given.floors, older(given.base) if given.before or given.base else None)
    print(*lines, *pictures, *wrong, sep='\n')
    return bool(wrong)


def model(given):
    import model as models
    return models.command(given)


def bodies(given):
    import bodies as catalogue
    return catalogue.bodies(given)


def find(given):
    import rooms
    shared.build()
    print(*rooms.find(given.object, given.floors, given.seed), sep='\n')


def tour(words):
    script = ROOT / 'engine/tools/tour.py'
    if only_says := {'-h', '--help', '--list'} & {*words}:
        return subprocess.run([sys.executable, '-B', str(script), *only_says]).returncode
    shared.build()
    code = shared.heavy([sys.executable, '-B', script, *words], limit=7200, kind='long').returncode
    if '--pictures' in words:
        print(*sorted((BUILD / 'tour').glob('*/sheet.png')), sep='\n')
    return code


def text(words):
    sys.path.append(str(ROOT / 'engine/tools'))
    if words[:1] == ['move']:
        sys.path.append(str(ROOT / 'tools/words'))
        import move
        import written_texts
        print(*move.main('--try' not in words), sep='\n')
        still = written_texts.look()  # what no table knows: a text that is new on this branch
        print(*still, sep='\n', end='\n' if still else '')
        return bool(still)
    import po
    import translations
    try:
        return translations.main(words)
    except po.Mistake as mistake:
        raise Problem(str(mistake)) from None


def play(given):
    shared.build()
    place, _, room = given.place.partition(':')
    saves = shared.shared() / ('saves-try' if place else 'saves')
    if place:
        shutil.rmtree(saves, ignore_errors=True)
    saves.mkdir(parents=True, exist_ok=True)
    commands = shared.start_of(int(place)) + ([f'200 room {room}'] if room else []) if place else []
    (saves / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    print(f'The adventures of this game are in {saves}, and no others are touched.')
    window = ['--window'] if given.window else []
    return subprocess.run([str(part) for part in (BUILD / 'beyond', '--additions', BUILD / 'stage/beyond.pack', '--saves', saves, *window, shared.original())]).returncode


def check(given):
    import changes
    unknown = [name for name in given.names if name not in changes.CHECKS]
    if unknown:
        raise Problem(f'There is no check {", ".join(unknown)}, only {", ".join(changes.CHECKS)}.')
    return changes.main(given.names, given.base, given.again, given.all)


NEEDS_MORE = 'Not run: {}. That needs recordings or words of its own (engine/docs/TESTS.md). `check cases` compares with the recordings.'


def told(right, lines, text=''):
    print(*lines, sep='\n')
    return 0 if right else 1


def tests(given):
    import changes
    if unknown := [name for name in given.names if not any(changes.tests_there([name]))]:
        raise Problem(f'No test begins with {" or ".join(unknown)}.')
    alone, with_game, others = changes.tests_there(given.names)
    if not alone and not with_game:
        raise Problem(NEEDS_MORE.format(', '.join(others)))
    shared.build((changes.targets_for([*alone, *with_game]) or ['beyond']) if given.names else ['all'])
    right, text = changes.small_tests(given.names)
    print(text.strip())
    if others:
        print(NEEDS_MORE.format(', '.join(others)))
    return not right


def same(given):
    import rooms
    shared.build()
    count, wrong = rooms.same(given.floors, given.steps, [int(word) for word in given.qualities.split(',')], given.doors, given.day)
    print(*wrong, f'{count} games, {len(wrong)} wrong', sep='\n')
    return bool(wrong)


def twice(given):
    import rooms
    shared.build()
    count, wrong = rooms.twice(given.floors, given.quality)
    print(*wrong, f'{count} pictures, {len(wrong)} wrong', sep='\n')
    return bool(wrong)


def cost(given):
    import rooms
    lines, above, more = rooms.cost(given.floors, given.shaders, older(given.base) if given.before or given.base else None)
    print(*lines, *above, *more, f'The limits are {", ".join(f"{limit} reads in the quality {name}" for name, limit in rooms.LIMITS.items())}.', sep='\n')
    return bool(above)


def mali(given):
    import mali as counter
    return counter.main(given)


def strict(given):
    import changes
    try:
        return told(*changes.check_strict(None, given.targets))
    except changes.LeftOut as reason:
        raise Problem(f'This cannot run here: {reason}.') from None


def build(given):
    import changes
    shared.build(given.targets, given.jobs)
    print('built')
    if shutil.which('clang++'):
        right, lines, _ = changes.check_clang(None)
        if not right:
            print('Clang refuses this, and so will GitHub:', *lines, sep='\n  ')


def fresh(given):
    import fresh as newest
    return newest.main(given.what, given.until, given.reason)


def pr(given):
    import request
    return request.main(given.action)


def requests(given):
    import open_requests
    return open_requests.main(given.since)


def clean(given):
    import clean as cleaning
    return cleaning.main(given.remove)


def release(given):
    import release as releasing
    return releasing.main(given)


def run(words):
    limit, kind = int(os.environ.get('LIMIT', 0)), {'--build': 'work', '--phone': 'phone'}.get(words[0] if words else '')
    if kind:
        words, limit = words[1:], limit or 3600
    if not words:
        return 'run [--build | --phone] COMMAND …\n--build is for a long build, in Docker for example, --phone for the emulator of one. LIMIT=SECONDS ends it later than usual.'
    return shared.heavy(words, limit=limit or 900, kind=kind or ('long' if limit > 900 else 'short')).returncode


def parser():
    """What reads the words of all other commands, and the names of these."""
    whole = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, usage=argparse.SUPPRESS, add_help=False)
    commands = whole.add_subparsers(dest='command')

    def add(name, work, text, *places, **options):
        one = commands.add_parser(name, description=text, formatter_class=argparse.RawDescriptionHelpFormatter)
        one.set_defaults(work=work)
        for place, settings in places:
            one.add_argument(place, **settings)
        for option, settings in options.items():
            one.add_argument(f'--{option}', **settings)

    import assets
    from bodies import HELP as BODIES
    from release import HELP as RELEASING
    from tell import HELP as TELLING
    from world import HELP
    floors = ('floors', {'nargs': '*', 'type': int, 'help': '0 to 13, all if left out. 0 is the night before the castle, 6 the village'})
    yes, seed = {'action': 'store_true'}, {'type': int, 'default': 6, 'help': 'which dungeon'}
    since = {'metavar': 'COMMIT', 'help': 'the same with the program of this commit or branch, like origin/main'}
    add('assets', assets.command, assets.__doc__, ('name', {'nargs': '?', 'default': '', 'help': 'part of a name or file, e.g. rain'}),
        csv={**yes, 'help': 'all matching sources, with frame or tile numbers and evidence'},
        origin={'choices': assets.ORIGINS, 'help': 'show only sources with this creative origin'})
    add('gallery', gallery, 'A picture of every room, build/gallery/FLOOR-ROOM.png, and sheets of twelve. A floor takes 5 to 40 seconds.', floors,
        quality={'type': int, 'default': 3, 'help': '0 flat view, 1 smallest, 2 light, 3 full, 4 best'}, seed=seed, size={'default': '1280x960'},
        clear={**yes, 'help': 'without enemies'}, hud={**yes, 'help': 'with the status display'}, out={'type': Path},
        kinds={**yes, 'help': 'also what everything on them is, build/gallery/kinds, which engine/tools/kinds.py measures'},
        against={'type': Path, 'help': 'an older gallery that is shown to the left of each room'},
        before={**yes, 'help': 'the same with the program as it was before the changes of this checkout'}, base=since)
    add('world', world, 'One room of every area on one sheet, build/world/world.png, in the order of play and with the colours of the whole area. The numbers are of the area, too:\n'
        f'{HELP}\nIt takes a picture of every room of the game, some minutes, and only once as long as nothing changes.',
        before={**yes, 'help': 'above it the program as it was before the changes of this checkout, build/pairs/world.png'}, base=since)
    add('tell', tell, 'Does this view tell a player as much as the flat one, and no more? It measures everything that lies or stands in the rooms, and their doors, in both, names what differs most, '
        f'and shows it on build/tell/tell.jpg: flat, and as it is now.\n{TELLING}\nWithout floors it takes the pictures of `world`.', floors,
        before={**yes, 'help': 'only what is worse than in the program before the changes of this checkout, build/pairs/tell.jpg: flat, before, now'}, base=since)
    add('model', model, 'Export a catalogue state into build/models or check its GLB against the game in both views and all four qualities.',
        ('action', {'choices': ['out', 'check', 'proof']}), ('thing', {'help': 'area/name, for example village/cabinet'}),
        base={**since, 'default': 'origin/main'}, state={'type': int, 'default': 1, 'help': 'state in catalogue order, starting at 1'})
    add('bodies', bodies, f'A page with every body that the view builds, build/bodies/index.html. It opens from the disk and stays there, because it shows the game\'s drawings.\n{BODIES}',
        ('words', {'nargs': '*'}), rooms={**yes, 'help': 'takes new pictures of them in their rooms, or of those that the WORDS name: flat, as it is today, and in the smallest quality'},
        films={**yes, 'help': 'also two seconds of what the WORDS name, as it moves in its room'},
        count={**yes, 'help': 'goes through the rooms of three adventures again to count them. It has done that once'},
        mended={**yes, 'help': 'takes what is right now off the lists of known faults, engine/tests/known_bodies.h and known_meshes.h'},
        renew={**yes, 'help': 'for whoever has merged the work of several people: writes both lists as the bodies are now, and says what has risen. Each of these needs a reason'},
        base={'metavar': 'COMMIT', 'help': 'only those that are not as they were in this commit, now and before beside each other, on build/bodies/changed.html'},
        # Work on one of them, in the order in which it goes: engine/docs/BODIES.md
        order={'type': int, 'nargs': '?', 'const': 40, 'metavar': 'N', 'help': 'work on a body, engine/docs/BODIES.md: which ones first: those of which parts are missing behind Link, and then the heavy ones, each by how often one meets it'},
        leaning={**yes, 'help': 'those that do not stand upright, or those of them that the WORDS name, the worst first, with pictures from the side. NAME --because "why": it slopes by nature, like a stair'},
        learned={**yes, 'help': 'what others have found out'}, plan={**yes, 'help': 'NAME: the sheet with which work on it begins, build/mesh/plans/NAME.md'},
        mesh={**yes, 'help': 'NAME: one round of it. Compiles, measures both levels, and shows on build/mesh/NAME.png what it was (before, or in the COMMIT of --base) and what it is'},
        form={**yes, 'help': 'NAME --today: its form was right and is given, only its surface is made anew. If it was wrong, --because "what" measures what one sees against this one from now on'},
        today={**yes, 'help': argparse.SUPPRESS},
        blind={**yes, 'help': 'NAME: a sheet for somebody else, who compares and does not know which one is new'},
        answer={**yes, 'help': 'NAME A|B|same A|B|same "why" --by WHO: what they say, of the game and of the view from behind Link'}, by={'default': '', 'help': argparse.SUPPRESS},
        done={**yes, 'help': 'NAME "what the next one should know": what is still missing, or an entry in engine/tests/bodies_learned.jsonl. With --because "why" also if something is'},
        because={'default': '', 'help': argparse.SUPPRESS}, score={**yes, 'help': 'seven bodies that stand for all, before and now: how good a model or a rule makes them'})
    add('find', find, 'The rooms that have an object of the game, and how many of them, or that are of a kind. --at FLOOR:ROOM of `shot` goes there.',
        ('object', {'help': 'its name, like oPot (game/names.json has all), or a kind of room: dark, shop, fairy, gem, treasure, rupees, boss, start, exit, locked, hidden'}),
        floors, seed=seed)
    add('play', play, 'Opens the game for a person, with sound, on the full screen. Agents take `shot` and `film`.', ('place', {'nargs': '?', 'default': '', 'help': 'FLOOR or FLOOR:ROOM: a new adventure that begins there'}),
        window={**yes, 'help': 'not on the full screen'})
    add('check', check, 'Looks at what has changed in this checkout, runs what the table in docs/GUIDE.md asks for ("checks"), and says what is right, wrong or was left out.\n'
        'What was right is not run again as long as nothing changes. Don\'t change files while it runs.', ('names', {'nargs': '*', 'help': 'only these checks'}),
        base={'help': 'compare with this commit or branch, not with the place where the work here began'}, again={**yes, 'help': 'run also what was right before'}, all={**yes, 'help': 'every check'})
    add('tests', tests, 'The small tests of the engine, and those that need nothing but the original game.', ('names', {'nargs': '*', 'help': 'how their names begin, like view_wind'}))
    add('same', same, 'The view must never change the game. Plays the floors with random buttons in the flat view and in each quality, and compares what the game says about itself.\n'
        'On floor 1 and in the village fingers play on a phone as well, and the forest and the village are also played on the last evening of the year.', floors,
        steps={'type': int, 'default': 1200}, qualities={'default': '1,2,3'},
        doors={'type': int, 'default': 4, 'help': 'doors to cross before the random buttons, 0 to stay in the first room'},
        day={'help': 'month, day and optional hour in quotes, for example "12 31 20", instead of the usual dates'})
    add('twice', twice, 'Takes the pictures of the first rooms of some floors two times. They are the same to the last pixel, or something reads a value that nobody has set.',
        ('floors', {'nargs': '*', 'type': int, 'help': '0, 1, 3, 6, 7 and 10 if left out'}),
        quality={'type': int, 'default': 3})
    add('cost', cost, 'What a picture asks of a graphics chip at 640x480, on the mean of every room of a floor, and whether that is below the limits.', ('floors', {'nargs': '*', 'help': 'title, 0, 1, 6 and 10 if left out'}),
        shaders={**yes, 'help': 'a line for every canvas and shader'}, before={**yes, 'help': 'and how much of it the changes of this checkout have added'}, base=since)
    add('mali', mali, 'Estimate the work of a two-core Mali-G31 at 640x480. With no Mesa build this prints the setup command and stops.',
        ('places', {'nargs': '*', 'help': 'floor, floor:room, title or flight. Defaults to 1, 6 and 10'}),
        setup={**yes, 'help': 'build the optional Mesa driver in Docker on Linux, once'},
        quality={'type': int, 'default': 1, 'choices': range(5)}, two={**yes, 'help': 'two pixels across in the smallest quality'},
        shaders={**yes, 'help': 'one line per shader'}, keep={'metavar': 'NAME', 'help': 'save these numbers'},
        against={'metavar': 'NAME', 'help': 'include the earlier numbers'})
    add('strict', strict, 'Builds everything with Clang 18 and with GCC 13 in Docker and runs the small tests there, as GitHub does it. The first time takes some twenty minutes.', ('targets', {'nargs': '*', 'help': 'only these, like test_core. Those that are small tests run, too'}))
    add('build', build, 'Builds build/beyond, with the staging object in the game.', ('targets', {'nargs': '*', 'help': 'or these, like test_view_wind'}), jobs={'type': int, 'default': 3})
    add('fresh', fresh, 'What the newest main on GitHub has that is missing here. `merge` brings it in, `stamp` is one line for below a picture.',
        ('what', {'nargs': '?', 'default': '', 'choices': ['', 'merge', 'stamp', 'hold', 'free']}),
        ('until', {'nargs': '?', 'help': 'for hold, a local time today, HH:MM'}), ('reason', {'nargs': '?', 'help': 'what you are comparing, in quotes'}))
    add('pr', pr, 'For a clean AREA/topic branch. Read the diff first. push sends it and build/request.md, opening a draft if needed.\n'
        'ready checks the published description and arms exactly the pushed commit. For forks see CONTRIBUTING.md.',
        ('action', {'choices': ['look', 'push', 'ready']}))
    add('requests', requests, 'The open requests on GitHub: what merges by itself, what is red or cannot be joined, what is finished and not armed. A ! stands before each that needs somebody.',
        since={'default': 'midnight', 'metavar': 'WHEN', 'help': 'what has gone in since then, like 05:10 or yesterday'})
    add('clean', clean, 'What earlier work has left that a command makes again: old scenes, programs before a change, checkouts whose work is in origin/main and in which nothing else lies.\n'
        'It only says so. Recordings, saves, notes and what no tool has made stay.', remove={**yes, 'help': 'and removes it'})
    folder = {'default': '', 'metavar': 'FOLDER'}
    add('release', release, RELEASING, ('step', {'help': 'one of these, or several with commas'}), ('version', {'help': 'like 3.0.0 or 3.0.0-beta.6'}),
        ('names', {'nargs': '*', 'help': 'request numbers for ahead, names for pictures and try'}), publish={**yes, 'help': 'does also what others can see'},
        state={'default': '', 'metavar': 'COMMIT', 'help': 'the state of the game, or what `tag` tags. What is checked out here if left out'},
        before={**folder, 'help': 'the files of the version before. They come from GitHub if left out'}, media={**folder, 'help': 'a checkout of the branch pr-media, .build/pr-media if left out'},
        saves={**folder, 'help': 'a folder savedata to go on with. The version before begins an adventure if there is none'},
        switch={**folder, 'help': 'the emulator Ryubing, .build/release/switch if left out'})
    return whole, [*commands.choices]


WORDS = {'shot': shot, 'film': film, 'tour': tour, 'text': text, 'run': run}  # these pass their words on


def main(words):
    if not words or words[0] in ('-h', '--help', 'help'):
        print(__doc__)
        return 0
    try:
        if words[0] in WORDS:
            return WORDS[words[0]](words[1:])
        whole, others = parser()
        if words[0] not in others:
            raise Problem(f'There is no command {words[0]}, only {", ".join([*WORDS, *others])}.')
        given = whole.parse_args(words)
        return given.work(given)
    except Problem as problem:
        return str(problem)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
