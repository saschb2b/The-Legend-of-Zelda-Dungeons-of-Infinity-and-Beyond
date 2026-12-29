#!/usr/bin/env python3
"""Takes the films and pictures of the home page from the running game and cuts them for the page.

  tools/site_media.py play [NAME…]   plays the scenes below with the program of build/ and keeps them in build/site
  tools/site_media.py age            lists media older than the last release tag, failing for the header, pairs or gallery
  tools/site_media.py sheet          lays all of them on build/site/sheet.jpg, to look at before anything is cut
  tools/site_media.py cut [PART…]    makes web/media out of them: header, tall, pairs, loops, together, year, maps, world, shots, title

Play and cut know the pictures of the world one by one as well: play world-rain, cut world-rain. Without a name of one, world means all of them.

Play with a build of main. Each recording in build/site keeps the commit it was made from. Cutting only some scenes updates only those entries in
web/media/filmed.json. For pictures taken separately (the Linux catalogue), keep their source commit in that file when replacing them.
The age check needs the release tags and their history.

After the looks of the game have changed all of it runs again, from a build with engine/tools/scene.py --build. BEYOND_ORIGINAL names the folder of the
original game, as for scene.py. --draft plays everything four times smaller, and it can be cut as well. Everywhere it is a day in May, whatever the
calendar says: snow, fireworks and parcels belong to other days. Only the film of the year has those, and one picture of the world.

Everything on the page is the game itself. The first scene of the header is the way from the title into a new adventure, without the name and
without the menu (engine/tools/stage/scripts/NovaStill.gml).
"""
import json
import math
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

# Checking a release needs only Git and the standard library.
try:
    from PIL import Image, ImageDraw
except ModuleNotFoundError:
    if __name__ == '__main__' and sys.argv[1:] != ['age']:
        raise

ROOT = Path(__file__).resolve().parents[1]
KEPT, OUT = ROOT / 'build/site', ROOT / 'web/media'

# Name: the steps of a film or the step of a picture, its size, and how scene.py gets there. "flat-NAME" is the same scene in the flat view. A new
# floor has mist at the edges of the picture until step 330
ROOM, SCREEN = '2048x1536', '1280x960'
# Whoever knows a button sees no hint for it. And the second one opens and closes the status, so a new sword is nothing new there
KNOWN = '--do "210 call NovaKnown_Count STATUS hud" --do "211 call NovaKnown_Count STATUS hud" '
SEEN = '204:11:208,240:11:244,'
SQUARE = '--at 6:1 --do "202 place 232 430" '
MAP = '--at 9 --do "200 give Map" --do "201 give Compass" --input 240:3:244 --seed '
SCENES = {
    'journey': ('700:1230', '1920x1080', '--raw --do "690 page NovaStill_Journey"'),
    'journey-tall': ('700:1230', '1080x1560', '--raw --do "690 page NovaStill_Journey"'),
    'forest': ('250:514', ROOM, '--input 250:12:522,290:15:330'),
    'bridge': ('340:604', ROOM, '--at 6:3 --do "2 hour 17 30" --do "202 place 272 352" --do "203 face up" --input 364:12:518'),
    'road': ('340:634', ROOM, '--at 6:3 --do "2 hour 10 0" --do "150 set global NovaCamera 1" --do "203 place 274 300" --do "204 face up" '
             '--do "300 set global NovaThirdTurn 0" --input 368:12:648'),
    'falls': ('340:604', ROOM, '--at 10:6 --do "202 place 181 130" --do "203 face right" --input 380:15:507,514:13:535'),
    'sewers': ('250:514', ROOM, '--at 5:0 --do "201 place 100 128" --input 290:15:520'),
    'village': ('340:604', ROOM, '--at 6:1 --do "201 place 122 252" --input 352:15:610'),
    'mines': ('250:514', ROOM, '--at 10:1 --do "201 place 168 264 1" --input 300:15:490'),
    # What the page shows closely
    'rain': ('300:520', ROOM, '--input 250:12:290'),
    'fall': ('280:500', ROOM, '--at 10:6'),
    'lava': ('300:520', ROOM, '--at 10:1 --do "201 place 262 264 1" --do "202 face right"'),
    'fire': ('280:500', ROOM, '--at 1:7'),
    'leaves': ('340:560', ROOM, '--at 6:1 --do "201 place 398 262"'),
    # One place on three days, Link stands still. The fireworks of the last one begin at step 590
    'year-day': ('340:650', ROOM, SQUARE),
    'year-winter': ('440:740', ROOM, SQUARE + '--do "1 day 12 20"'),
    'year-evening': ('540:1070', ROOM, SQUARE + '--do "1 day 12 31"'),
    # The same floor in three adventures
    'map-1': ('340', SCREEN, MAP + '2'),
    'map-2': ('340', SCREEN, MAP + '4'),
    'map-3': ('340', SCREEN, MAP + '5'),
    # As a player sees it, with hearts and messages. The page does not show them: they are for README.md and for platforms/site.py
    # Right after the lid has opened. From step 385 on mist hides everything but the chest
    'shot-chest': ('380', SCREEN, '--at 1 --do "200 room 7" --do "202 place 120 98" --do "203 face up" --do "204 set oItem_Treasure ContentsObj 18" '
                   '--input 352:12:366,372:1:376 ' + KNOWN),
    'shot-arcade': ('300', SCREEN, '--at 6:7 --do "203 place 278 408" --do "204 face up" ' + KNOWN),
    'shot-shop': ('262', SCREEN, '--at 6:14 ' + KNOWN),
    'shot-armos': ('546', SCREEN, '--at 3:boss --do "199 give Sword 1" --do "202 place 128 170" --do "203 face up" '
                   f'--input {SEEN}480:12:500,508:0:512,540:0:544,570:0:574 ' + KNOWN),
    'shot-temple': ('300', SCREEN, '--at 9:6 --do "202 place 100 150" ' + KNOWN),
}
# On a phone the title sits over the bottom quarter of the picture. Keep his feet above it.
SCENES['road-tall'] = (SCENES['road'][0], '1080x1560', SCENES['road'][2] + ' --do "301 set global NovaThirdHigh 18"')

# The world in the order of one day, from a rainy midnight to the next night. Each picture is a whole one of the game in the shape of its place, so many
# columns and rows of a mosaic with twelve columns. One step is a picture. Two are a film that can be repeated, and its first picture stands on the page
# before it moves. Beside each of them lies the same moment in the flat view, and an upright one for phones if it is as wide as the page
WORLD = {
    'rain': (12, 5, '540:780', '--do "62 place 128 376" --do "64 face up" --do "66 set oIntro alarm.1 4000"'),  # no lightning, a film would repeat it
    'hall': (5, 6, '320', '--at 1:4 --do "203 place 128 132" --do "204 face up"'),
    'carpet': (3, 6, '320', '--at 1:1 --seed 12'),
    'cellar': (4, 3, '320', '--at 2:9'),
    'pool': (4, 3, '320', '--at 5:11 --seed 12'),
    'street': (12, 5, '420', '--at 6:1 --do "203 near 256 250"'),
    'sand': (3, 6, '320', '--at 7:2 --do "203 near 128 300" --do "204 face up"'),
    'ruins': (9, 6, '320', '--at 8:31 --do "202 place 300 130" --do "204 face left"'),
    'lake': (12, 4, '1110:1350', '--at 9:15 --seed 31'),  # what swam by behind its windows is gone by then
    'forge': (9, 5, '810:1260', '--at 10:0'),  # one round of the miners. The first one comes a little early
    'spring': (3, 5, '560', '--at 9:30 --input 300:1:304,360:1:364'),
    'snow': (4, 7, '500:740', '--at 6:4 --do "1 day 12 20"'),
    'evening': (8, 4, '420', '--at 6:0 --do "1 day 5 10" --do "2 hour 21 0"'),
    'books': (4, 3, '320', '--at 6:15 --do "1 day 5 10" --do "2 hour 22 0"'),
    'hearth': (4, 3, '320', '--at 6:8 --do "1 day 5 10" --do "2 hour 22 0"'),
    'night': (12, 6, '2100:2340', '--at 6:0 --do "1 day 5 10" --do "1 set global NovaCamera 1" --do "2 hour 23 0" --do "203 near 290 204" '
              '--do "300 set global NovaThirdTurn 108"'),
}
# Where Link is in the flat view of a picture whose camera comes down behind him: left, top, width and height. The page also gets that view without him, as he
# would lie on the ground there while it does. He stands up instead
STANDS = {'night': (120, 114, 16, 21)}
OUTDOORS = ('rain', 'snow')  # the world goes on behind the edge of the room there, in our picture as well
UNLIT = (4, 11, 16)  # what is around a drawing
FADE = 24


def shape(columns, rows, wide, high):
    """The largest picture for this place that is no wider and no higher. The gaps of the mosaic are a 144th of the page, also those around it."""
    width, height = columns * 143 / 12 - 1, rows * 143 / 12 - 1
    part = min(wide / width, high / height)
    return round(width * part / 2) * 2, round(height * part / 2) * 2


# The largest sizes of a picture that fills a window, of one in its place by its columns, and of a film
LARGE, MOVING = (2548, 1436), (1600, 1280)
FILMS = {'rain': (650, 330), 'lake': (399, 170), 'forge': (560,), 'snow': (321,), 'night': (368, 157)}  # how many KB each may have, the upright one last
SMALL = {12: (1600, 900), 9: (1400, 940), 8: (1300, 900), 5: (1000, 1210), 4: (960, 1240), 3: (720, 1240)}


def upright(name):
    """How a phone shows what is as wide as the page. The lake has only dark water above and below its hall."""
    return (1080, 864) if name == 'lake' else (1080, 1350)


for name, (columns, rows, steps, how) in WORLD.items():
    first, _, last = steps.partition(':')
    # Everything twice as large as the page shows it
    for kind, of_page, of_film in [('', shape(columns, rows, *LARGE), shape(columns, rows, *MOVING))] + [
            ('-phone', upright(name), tuple(side * 2 // 3 for side in upright(name)))] * (columns == 12):
        SCENES[f'world-{name}{kind}'] = (first, '{}x{}'.format(*(2 * side for side in of_page)), how)
        if last:
            SCENES[f'world-{name}{kind}-film'] = (f'{int(first) - FADE}:{last}', '{}x{}'.format(*(2 * side for side in of_film)), how)
PAIRS = ('forest', 'village', 'mines')
# Two programs side by side, each with its own hero (engine/tools/two_windows.py). Nothing else heavy should run meanwhile, they talk to each other
TOGETHER = ('392:762', '960x720', '--at 1:8 --seed 1 --do "1 day 5 10" --do "1 safe" --do "372 place 96 90" --do "372 as 1 place 128 90" --do "373 face right" '
            '--do "373 as 1 face down" --do "374 clear" --input 400:15:421,440:1:444,470:15:482,502:1:506,541:13:564,541:1:558,565:14:634,565:1:608 '
            '--friend 610:13:634,650:15:656')
EVERYTHING = [*SCENES, *(f'flat-{name}' for name in PAIRS), *(f'flat-world-{name}' for name in WORLD), *(f'flat-world-{name}-under' for name in STANDS), 'title', 'together']

# The header: scenes of a film, how long they are and how far down the wide cut lies in them. The tall one goes along with the hero from there to there
HEADER = [('journey', 480, 0, 0, 0), ('sewers', 180, 230, 760, 1130), ('bridge', 180, 168, 1024, 1024),
          ('road', 270, 334, 1024, 1024), ('falls', 240, 80, 1320, 960)]
# The year: from which picture of a scene on, and how many
YEAR = [('year-winter', 10, 230), ('year-evening', 0, 470), ('year-day', 0, 200)]
# Pieces of a scene: left, top, width and height in it, width on the page
LOOPS = {'rain': (440, 400, 1180, 700, 1080), 'fall': (880, 130, 1050, 840, 900), 'lava': (660, 330, 1240, 736, 1080), 'fire': (590, 110, 870, 580, 720),
         'leaves': (560, 60, 800, 640, 900)}
PAPER = (205, 30, 990, 930)  # what of a map has rooms


def run(*command):
    subprocess.run(['nice', *map(str, command)], check=True)


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()


def main_commit():
    # In a worktree HEAD also has the changes to the page. Record the game those changes started from.
    for ref in ('origin/main', 'main'):
        if subprocess.run(['git', 'rev-parse', '--verify', '--quiet', ref], cwd=ROOT, stdout=subprocess.DEVNULL).returncode == 0:
            return git('merge-base', 'HEAD', ref)
    return git('rev-parse', 'HEAD')


def media():
    return {path.relative_to(OUT).as_posix() for path in OUT.rglob('*') if path.is_file() and path != OUT / 'filmed.json'}


def receipts():
    path = OUT / 'filmed.json'
    return json.loads(path.read_text()) if path.exists() else {}


def filmed(sources, *files):
    """The date belongs to the recording, even when it is cut much later."""
    commits = {(KEPT / f'{name}.commit').read_text().strip() for name in sources}
    if len(commits) != 1:
        raise ValueError(f'Play {", ".join(sources)} together before cutting them')
    commit = commits.pop()
    found = receipts()
    found.update(dict.fromkeys(files, commit))
    (OUT / 'filmed.json').write_text(json.dumps(found, indent=2, sort_keys=True) + '\n')


def age():
    tag = git('describe', '--tags', '--abbrev=0', '--first-parent', '--match', 'v*', 'HEAD')
    current = set(git('rev-list', '--ancestry-path', f'{tag}..HEAD').splitlines())
    current.add(git('rev-parse', f'{tag}^{{commit}}'))
    found, files = receipts(), media()
    failed = False
    for name in sorted(files | found.keys()):
        commit = found.get(name, 'unrecorded') if name in files else 'missing'
        if commit in current:
            continue
        print(f'{name}  {commit}  (last tag {tag})')
        if name.startswith(('header', 'both-', 'world/')) or name.endswith(('-deep.webp', '-flat.png')):
            failed = True
    return int(failed)


def play(names, draft):
    KEPT.mkdir(parents=True, exist_ok=True)
    flat_saves = KEPT / 'flat-saves'
    flat_saves.mkdir(exist_ok=True)
    (flat_saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\nSquarePixels="1"\r\n')
    commit = main_commit()
    for name in scenes(names):
        stamp = KEPT / f'{name}.commit'
        stamp.unlink(missing_ok=True)
        record(name, draft, flat_saves)
        stamp.write_text(commit + '\n')


def scenes(names):
    for name in names or EVERYTHING:
        if name == 'world':
            yield from (known for known in EVERYTHING if known.removeprefix('flat-').startswith('world-'))
        else:
            yield name


def record(name, draft, flat_saves):
    if name == 'title':
        run(sys.executable, ROOT / 'engine/tools/title_pictures.py', 'wide', KEPT)
        return
    if name == 'together':
        steps, size, how = TOGETHER
        run(sys.executable, ROOT / 'engine/tools/two_windows.py', 'site-together', *shlex.split(how), '--size', size, '--quality', 4, '--film', steps)
        shutil.copy(ROOT / 'build/scenes/site-together/film.mp4', KEPT / 'together.mp4')
        shutil.rmtree(ROOT / 'build/scenes/site-together')
        return
    flat = name.startswith('flat-')
    steps, size, how = SCENES[name.removeprefix('flat-').removesuffix('-under')]
    width, height = map(int, size.split('x'))
    if flat:
        width, height = 256 * 4, 224 * 4
    elif draft:
        width, height = width // 4, height // 4
    call = [sys.executable, ROOT / 'engine/tools/scene.py', f'site-{name}', *shlex.split(how), '--size', f'{width}x{height}',
            '--quality', 0 if flat else 3 if draft else 4, '--film' if ':' in steps else '--shots', steps, '--lines', 2]
    if flat:
        call += ['--saves', flat_saves]
    if ' day ' not in how:
        call += ['--do', '1 day 5 10']
    if '--raw' not in how:
        call += ['--do', '1 safe', *([] if name.startswith(('shot-', 'map-')) else ['--bare'])]
    if 'world-' in name:
        call += ['--do', '201 clear']
    if name.endswith('-under'):
        call += [word for step in (int(steps) - 1, steps) for word in ('--do', f'{step} set oLink sprite_index -1')]
    if name.startswith('flat-world-'):
        drawing(name, call, int(steps)).save(KEPT / f'{name}.png')
        return
    run(*call)
    made = ROOT / 'build/scenes' / f'site-{name}'
    shutil.copy(made / ('film.mp4' if ':' in steps else f'shot_{steps}.png'), KEPT / f'{name}.{"mp4" if ":" in steps else "png"}')
    shutil.rmtree(made)


def room_bounds(told):
    # A door in the Doors array can have its own x and y before the room's coordinates.
    room = re.sub(r'\[[^]]*\]', '', re.search('CurrentRoom .*', told)[0])
    return tuple(float(re.search(rf'\b{word}\s*:\s*(-?[\d.]+)', room)[1]) for word in ('x', 'y', 'width', 'height'))


def drawing(name, call, step):
    """All the flat view draws of a room. It shows 256 x 224 pixels, our pictures of the world far more. So the same moment is played again with the old camera beside, above and
    below that place, and what it draws there is put together. The usual view is in the middle, and what does not belong to the room is clear."""
    made, whole = ROOT / 'build/scenes' / f'site-{name}', Image.new('RGBA', (768, 672))

    def play_part(column, row, *orders):
        run(*call, *(word for order in orders for word in ('--do', order)))
        whole.paste(Image.open(made / f'shot_{step}.png').convert('RGB').resize((256, 224), Image.BOX), (256 * column, 224 * row))
        told = (made / 'log.txt').read_text(errors='replace')
        shutil.rmtree(made)
        return told

    told = play_part(1, 1, *(f'{step - 1} get {what}' for what in ('global CurrentRoom', 'oCamera X', 'oCamera Y')))
    x, y = (float(re.search(rf'oCamera {side} (\S+)', told)[1]) for side in 'XY')
    left, top, width, height = room_bounds(told)
    left, top = round(256 + left - x), round(224 + top - y)
    box = max(0, left), max(0, top), min(768, left + round(width)), min(672, top + round(height) - 16)  # what is below that the game never shows
    if name.removeprefix('flat-world-') in OUTDOORS:
        box = 0, 0, 768, 672
    for column in range(box[0] // 256, -(-box[2] // 256)):
        for row in range(box[1] // 224, -(-box[3] // 224)):
            if (column, row) != (1, 1):
                there = 'Override 1', f'X {x + 256 * (column - 1)}', f'Y {y + 224 * (row - 1)}'
                play_part(column, row, *(f'{when} set oCamera {what}' for when in (step - 1, step) for what in there))
    room = Image.new('RGBA', whole.size)
    room.paste(whole.crop(box), box)
    return room


def frame(name, number=0):
    """A picture of a scene. Of a film the one with this number."""
    if (KEPT / f'{name}.png').exists():
        return Image.open(KEPT / f'{name}.png').convert('RGB')
    return still(KEPT / f'{name}.mp4', number)


def still(film, number):
    picture = KEPT / 'still.png'
    run('ffmpeg', '-loglevel', 'error', '-y', '-i', film, '-vf', f'select=eq(n\\,{number}),scale=in_color_matrix=bt709', '-frames:v', 1, picture)
    image = Image.open(picture).convert('RGB')
    picture.unlink()
    return image


def sheet():
    names = [name for name in EVERYTHING if any((KEPT / f'{name}.{ext}').exists() for ext in ('mp4', 'png'))]
    whole = Image.new('RGB', (5 * 384, -(-len(names) // 5) * 288), (40, 0, 40))
    for i, name in enumerate(names):
        image = frame(name, 120)
        image.thumbnail((380, 284), Image.LANCZOS)
        whole.paste(image, (i % 5 * 384, i // 5 * 288))
        ImageDraw.Draw(whole).text((i % 5 * 384 + 6, i // 5 * 288 + 4), name, fill=(255, 230, 90))
    whole.save(KEPT / 'sheet.jpg', quality=90)
    print(KEPT / 'sheet.jpg')


# ---- Cutting. All places in a scene are given for its full size, so a draft can be cut as well

def crop(image, left, top, width, height, full=2048):
    part = image.width / full
    return image.crop(tuple(round(value * part) for value in (left, top, left + width, top + height)))


H264 = ('-c:v', 'libx264', '-preset', 'slower', '-tune', 'animation', '-pix_fmt', 'yuv420p', '-g', 240, '-sc_threshold', 0)
DARK = (*H264, '-preset', 'veryslow', '-aq-mode', 3)  # keeps more of what is dark, and that is most of the world
AV1 = ('-c:v', 'libsvtav1', '-preset', 4, '-svtav1-params', 'tune=0:keyint=600', '-pix_fmt', 'yuv420p10le')


def save(image, name, size=None, quality=80):
    OUT.mkdir(parents=True, exist_ok=True)
    if size and image.size != size:
        image = image.resize(size, Image.LANCZOS)
    image.save(OUT / f'{name}.webp', quality=quality, method=6)
    print(f'{name}.webp {(OUT / f"{name}.webp").stat().st_size // 1024} KB')


def make_film(name, inputs, parts, quality, keys, codec=H264, rate=60):
    """Writes one film for the page out of the [out] of these filters, with a whole picture in it at each of the seconds in `keys`."""
    OUT.mkdir(parents=True, exist_ok=True)
    target = OUT / f'{name}.mp4'
    run('ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', *(word for path in inputs for word in ('-i', path)), '-filter_complex', ';'.join(parts), '-map', '[out]',
        '-r', rate, *codec, '-crf', quality, '-force_key_frames', ','.join(map(str, keys)),
        '-color_primaries', 'bt709', '-color_trc', 'bt709', '-colorspace', 'bt709', '-color_range', 'tv', '-an', '-movflags', '+faststart', target)
    print(f'{name}.mp4 {target.stat().st_size / 1e6:.2f} MB')
    return target


def piece(first, frames, shape):
    """These pictures of a scene in this shape. A fade of 8 bits rounds down, so each repeat would begin with a small jump in the light. One of 16 does not."""
    return f'trim=start_frame={first}:end_frame={first + frames},setpts=PTS-STARTPTS,fps=60,{shape},format=yuv420p16le,setsar=1,settb=1/60'


def chain(name, scenes, fade, quality, cuts=()):
    """One film out of pieces of others: a scene, its first picture, how many, and the shape. Each piece fades into the next, except where we cut to another angle. The last
    fades into the first, so the film can be repeated and each piece begins with a whole picture."""
    inputs, parts, starts = [], [], [0]
    for i, (scene, first, length, shape) in enumerate([*scenes, scenes[0]]):
        inputs.append(KEPT / f'{scene}.mp4')
        skip = fade if scene in cuts else 0
        count = (length if i < len(scenes) else 0) + fade - skip
        parts.append(f'[{i}:v]{piece(first + skip, count, shape)}[s{i}]')
        starts.append(starts[-1] + length)
    last = 's0'
    for i in range(1, len(scenes) + 1):
        if i < len(scenes) and scenes[i][0] in cuts:
            parts.append(f'[{last}][s{i}]concat=n=2:v=1:a=0,fps=60,settb=1/60[x{i}]')
        else:
            parts.append(f'[{last}][s{i}]xfade=transition=fade:duration={fade / 60}:offset={starts[i] / 60}[x{i}]')
        last = f'x{i}'
    end = starts[len(scenes)]
    parts.append(f'[{last}]trim=start_frame={fade}:end_frame={fade + end},setpts=PTS-STARTPTS[out]')
    film = make_film(name, inputs, parts, quality, [start / 60 for start in starts[:len(scenes)]])
    save(still(film, 0), name, quality=82)
    filmed([scene[0] for scene in scenes], f'{name}.mp4', f'{name}.webp')


def header(tall):
    scenes = []
    for scene, length, down, left, right in HEADER:
        if tall and scene in ('journey', 'road'):
            scene, shape = f'{scene}-tall', 'scale=720:1040:flags=lanczos'
        elif scene == 'journey':
            shape = 'scale=1600:900:flags=lanczos'
        elif tall:
            # Twice as large while it moves, or it would jump from pixel to pixel
            move = f'(1-cos(PI*min(1,max(0,(n-40)/{length - 60}))))/2'
            shape = f"scale=4096:3072:flags=bicubic,crop=2128:3072:x='2*({left}-532+({right - left})*{move})':y=0:exact=1,scale=720:1040:flags=lanczos"
        else:
            shape = f'scale=2048:1536:flags=lanczos,crop=2048:1152:0:{down},scale=1600:900:flags=lanczos'
        scenes.append((scene, 42 if scene == 'sewers' else 0, length, shape))
    chain('header-tall' if tall else 'header', scenes, FADE, 31, cuts=('road-tall' if tall else 'road',))


def year():
    """The same square in December, on the last evening of the year and in May. It takes its time to change."""
    chain('year', [(*part, 'scale=2048:1536:flags=lanczos,crop=2048:1024:0:130,scale=1440:720:flags=lanczos') for part in YEAR], 2 * FADE, 28)


def repeat(length, fade):
    """The last pictures of a film fade into those before its first one, so it can be repeated."""
    return [f'[a]trim=start_frame={fade},setpts=PTS-STARTPTS[late]', f'[b]trim=end_frame={fade},setpts=PTS-STARTPTS[early]',
            f'[late][early]xfade=transition=fade:duration={fade / 60}:offset={(length - fade) / 60}[out]']


def pairs():
    """The same steps in both views in one film: HD-2D on the left, the flat picture with twice its pixels on the right."""
    for name in PAIRS:
        both = [KEPT / f'{name}.mp4', KEPT / f'flat-{name}.mp4']
        length = 240
        film = make_film(f'both-{name}', both, [
            f'[0:v]{piece(0, length + FADE, "scale=1120:840:flags=lanczos")}[deep]',
            f'[1:v]{piece(0, length + FADE, "scale=256:224:flags=area,format=yuv444p,scale=512:448:flags=neighbor")},pad=512:840[flat]',
            '[deep][flat]hstack=inputs=2,split[a][b]', *repeat(length, FADE)], 28, [0])
        save(frame(name, FADE), f'{name}-deep', (1280, 960), 78)
        flat = frame(f'flat-{name}', FADE).resize((256, 224), Image.BOX).quantize(160, dither=Image.Dither.NONE)
        flat.save(OUT / f'{name}-flat.png', optimize=True)
        filmed([name, f'flat-{name}'], film.name, f'{name}-deep.webp', f'{name}-flat.png')
        print(film.name, 'and its first pictures')


def loops():
    for name, (left, top, width, height, wide) in LOOPS.items():
        shape = f'scale=2048:1536:flags=lanczos,crop={width}:{height}:{left}:{top},scale={wide}:{round(wide * height / width / 2) * 2}:flags=lanczos'
        film = make_film(name, [KEPT / f'{name}.mp4'], [f'[0:v]{piece(0, 210, shape)},split[a][b]', *repeat(180, 30)], 27, [0])
        save(still(film, 0), name, quality=78)
        filmed([name], film.name, f'{name}.webp')


def together():
    """Two windows side by side, with the narrow gap that is between them."""
    film = make_film('together', [KEPT / 'together.mp4'], [f'[0:v]{piece(0, 366, "scale=1440:540:flags=lanczos")},split[a][b]', *repeat(336, 30)], 27, [0])
    save(still(film, 110), 'together', quality=80)
    filmed(['together'], film.name, 'together.webp')


def maps():
    for number in (1, 2, 3):
        left, top, right, bottom = PAPER
        save(crop(frame(f'map-{number}'), left, top, right - left, bottom - top, 1280), f'map-{number}', (right - left, bottom - top), 82)
        filmed([f'map-{number}'], f'map-{number}.webp')


def save_within(image, name, size, limit):
    """As good as so many KB allow it"""
    image = image.resize(size, Image.LANCZOS)
    target = OUT / f'{name}.webp'
    for quality in range(84, 50, -4):
        image.save(target, quality=quality, method=6)
        if target.stat().st_size <= limit * 1000:
            break
    print(f'{target.name} {size[0]}x{size[1]} {target.stat().st_size // 1000} KB, quality {quality}')


def loop_within(name, film, steps, size, limit, codec):
    """A film that can be repeated, as good as so many KB allow it. Thirty pictures a second are enough for rain and weeds, and each of them is twice as good."""
    parts = [f'[0:v]{piece(0, steps + FADE, "scale={}:{}:flags=lanczos".format(*size))},split[a][b]', *repeat(steps, FADE)]
    parts[-1] = parts[-1].replace('[out]', ',framestep=2[out]')
    heavy, fits, quality = (27, 64, 46) if codec is AV1 else (18, 52, 30)
    while True:
        kept = make_film(name, [film], parts, quality, [0], codec, 30).stat().st_size / 1000
        if kept > limit:
            heavy = quality
        elif kept > 0.88 * limit or quality == heavy + 1:
            break
        else:
            fits = quality
        # One step better takes an eighth more or so
        quality = max(heavy + 1, min(fits - 1, quality - round(math.log(limit * 0.94 / kept) / math.log(1.125))))


def drawings(name):
    """The flat drawing under a picture of the world, as far as the page shows it: `across` and `down` from its middle, and some more while it leans back."""
    columns, rows = WORLD[name][:2]
    places = [wide / high * 3 / 4 for wide, high in [shape(columns, rows, *LARGE)] + [upright(name)] * (columns == 12)]
    across, down, more = 128 * max(1, *places), 112 / min(1, *places), 9 if name in STANDS else 1.35
    for kind, scene in [('old', '')] + [('under', '-under')] * (name in STANDS):
        flat = Image.open(KEPT / f'flat-world-{name}{scene}.png')
        left, top, right, bottom = flat.getbbox()
        # Where a place shows that the room ends, it gets dark there, tile by tile
        ends = 384 - left < across - 8, 336 - top < down - 8, right - 384 < across - 8, bottom - 336 < down - 8
        lit = Image.new('L', flat.size)
        for tiles, light in enumerate((40, 90, 150, 210, 255)):
            inner = [side + (8 if i < 2 else -8) * tiles * seen for i, (side, seen) in enumerate(zip((left, top, right - 1, bottom - 1), ends))]
            ImageDraw.Draw(lit).rectangle(inner, fill=light)
        ImageDraw.Draw(lit).rectangle((0, 336 + math.ceil(down) if name not in STANDS else 672, 768, 672), fill=0)  # leaning back shows more of the sides and of what is above
        beside, above = min(across * more, max(384 - left, right - 384)), min(down * more, max(336 - top, bottom - 336))
        flat = Image.composite(flat.convert('RGB'), Image.new('RGB', flat.size, UNLIT), lit).crop((384 - int(beside), 336 - int(above), 384 + int(beside), 336 + int(above)))
        if not flat.getcolors(1000):  # the light of the lava has made thousands out of few
            flat = flat.quantize(160, dither=Image.Dither.NONE).convert('RGB')
        flat.save(OUT / f'world/{name}-{kind}.webp', lossless=True, quality=100, method=6)
        filmed([f'flat-world-{name}{scene}'], f'world/{name}-{kind}.webp')


def world(names=()):
    """The pictures of the world: one that fills a large window, a small one for a place of the mosaic, an upright one for phones, the flat drawing, and the
    films of those that move. Not every browser knows AV1, but the others show a better picture with it."""
    (OUT / 'world').mkdir(parents=True, exist_ok=True)
    for name, (columns, rows, steps, _) in WORLD.items():
        if names and name not in names:
            continue
        whole, target, wide = frame(f'world-{name}'), f'world/{name}', columns == 12
        save_within(whole, target, shape(columns, rows, *LARGE), 270 if wide else 210 if columns > 5 else 145)
        save_within(whole, f'{target}-small', shape(columns, rows, *SMALL[columns]), 210 if wide else 170 if columns > 5 else 118)
        filmed([f'world-{name}'], f'{target}.webp', f'{target}-small.webp')
        drawings(name)
        films = [('', shape(columns, rows, *MOVING))]
        if wide:
            save_within(frame(f'world-{name}-phone'), f'{target}-phone', upright(name), 180)
            filmed([f'world-{name}-phone'], f'{target}-phone.webp')
            films.append(('-phone', tuple(side * 2 // 3 for side in upright(name))))
        first, _, last = steps.partition(':')
        for (kind, size), limit in zip(films, FILMS[name]) if last else []:
            for codec, ending in ((DARK, ''), (AV1, '-av1')):
                loop_within(f'{target}{kind}{ending}', KEPT / f'world-{name}{kind}-film.mp4', int(last) - int(first), size, limit, codec)
                filmed([f'world-{name}{kind}-film'], f'{target}{kind}{ending}.mp4')


def shots():
    for name in SCENES:
        if name.startswith('shot-'):
            save(frame(name), name, (1280, 960))
            filmed([name], f'{name}.webp')


def title():
    """The place of the title: the end of the page, the picture beside a link to it, and our logo."""
    save(Image.open(KEPT / 'title-place.png').convert('RGB'), 'end', (1920, 1080), 74)
    shared = Image.open(KEPT / 'title-with-logo.png').convert('RGB')
    crop(shared, 0, 0, 2560, 1344, 2560).resize((1200, 630), Image.LANCZOS).save(OUT / 'share.jpg', quality=88, optimize=True, progressive=True)
    logo = Image.open(ROOT / 'game/pictures/sNovaLogo.png').convert('RGBA')
    logo = logo.crop(logo.getbbox())
    logo.resize((1200, round(1200 * logo.height / logo.width)), Image.LANCZOS).save(OUT / 'logo.webp', quality=86, method=6)
    filmed(['title'], 'end.webp', 'share.jpg', 'logo.webp')


PARTS = {'header': lambda: header(False), 'tall': lambda: header(True), 'pairs': pairs, 'loops': loops, 'together': together, 'year': year, 'maps': maps, 'world': world,
         'shots': shots, 'title': title}

if __name__ == '__main__':
    words = [word for word in sys.argv[1:] if word != '--draft']
    if words[:1] == ['play']:
        play(words[1:], '--draft' in sys.argv)
    elif words == ['age']:
        sys.exit(age())
    elif words == ['sheet']:
        sheet()
    elif words[:1] == ['cut']:
        for part in words[1:] or PARTS:
            world([part.removeprefix('world-')]) if part.startswith('world-') else PARTS[part]()
    else:
        sys.exit(__doc__)
