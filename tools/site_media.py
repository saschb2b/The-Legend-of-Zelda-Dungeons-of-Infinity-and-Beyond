#!/usr/bin/env python3
"""Takes the films and pictures of the home page from the running game and cuts them for the page.

  tools/site_media.py play [NAME…]   plays the scenes below with the program of build/ and keeps them in build/site
  tools/site_media.py sheet          lays all of them on build/site/sheet.jpg, to look at before anything is cut
  tools/site_media.py cut [PART…]    makes web/media out of them: header, tall, pairs, loops, together, close, year, floors, maps, shots, title

After the looks of the game have changed all of it runs again, from a build with engine/tools/scene.py --build. BEYOND_ORIGINAL names the folder of the
original game, as for scene.py. --draft plays everything four times smaller, and it can be cut as well. Everywhere it is a day in May, whatever the
calendar says: snow, fireworks and parcels belong to other days. Only the film of the year has those.

Everything on the page is the game itself. The first scene of the header is the way from the title into a new adventure, without the name and
without the menu (engine/tools/stage/scripts/NovaStill.gml).
"""
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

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
    'sewers': ('250:514', ROOM, '--at 5:0 --do "201 place 100 128" --input 290:15:520'),
    'village': ('340:604', ROOM, '--at 6:1 --do "201 place 122 252" --input 352:15:610'),
    'mines': ('250:514', ROOM, '--at 10:1 --do "201 place 168 264 1" --input 300:15:490'),
    # What the page shows closely
    'rain': ('300:520', ROOM, '--input 250:12:290'),
    'fall': ('280:500', ROOM, '--at 10:6'),
    'lava': ('300:520', ROOM, '--at 10:1 --do "201 place 262 264 1" --do "202 face right"'),
    'fire': ('280:500', ROOM, '--at 1:7'),
    'leaves': ('340:560', ROOM, '--at 6:1 --do "201 place 398 262"'),
    'metal': ('262', ROOM, '--at 9:6'),
    'stone': ('262', ROOM, '--at 7:6 --do "201 clear"'),
    'cloth': ('262', ROOM, '--at 1:3 --do "201 clear"'),
    # One place on three days, Link stands still. The fireworks of the last one begin at step 590
    'year-day': ('340:650', ROOM, SQUARE),
    'year-winter': ('440:740', ROOM, SQUARE + '--do "1 day 12 20"'),
    'year-evening': ('540:1070', ROOM, SQUARE + '--do "1 day 12 31"'),
    # The floors, from the prologue to Agahnim
    'floor-0': ('336', ROOM, '--do "110 room 1" --do "112 place 168 126" --do "113 face up"'),
    'floor-1': ('340', ROOM, '--at 1:5'),
    'floor-2': ('340', ROOM, '--at 2:1 --do "202 safe" --do "204 place 112 190" --do "206 face up"'),
    'floor-3': ('560', ROOM, '--at 3:boss --do "202 place 128 196" --do "203 face up"'),
    'floor-4': ('340', ROOM, '--at 4:0'),
    'floor-5': ('340', ROOM, '--at 5:7'),
    'floor-6': ('340', ROOM, '--at 6:1 --do "201 place 330 262"'),
    'floor-7': ('930', ROOM, '--at 7:boss --do "202 place 128 190" --do "203 face up"'),
    'floor-8': ('340', ROOM, '--at 8:31 --do "202 place 300 130" --do "204 face left"'),
    'floor-9': ('300', ROOM, '--at 9:5 --do "202 place 200 100"'),
    'floor-10': ('340', ROOM, '--at 10:0'),
    'floor-11': ('760', ROOM, '--at 11:boss --do "202 place 128 190" --do "203 face up" --do "620 set oBoss_Moldorm SpeedIndex 1"'),
    'floor-12': ('340', ROOM, '--at 12:8'),
    'floor-13': ('700', ROOM, '--at 13:boss --do "200 set oCrystalEnd Setup 1" --do "200 set oCrystalEnd AttackTurn 3" '
                 '--do "200 set oCrystalEnd AttackScreenFadeDir -1" --do "202 place 128 170" --do "203 face up" '
                 '--input 400:1:404,440:1:444,500:1:504,540:1:544,600:1:604,640:1:644'),
    # The same floor in three adventures
    'map-1': ('340', SCREEN, MAP + '2'),
    'map-2': ('340', SCREEN, MAP + '4'),
    'map-3': ('340', SCREEN, MAP + '5'),
    # As a player sees it, with hearts and messages
    # Right after the lid has opened. From step 385 on mist hides everything but the chest
    'shot-chest': ('380', SCREEN, '--at 1 --do "200 room 7" --do "202 place 120 98" --do "203 face up" --do "204 set oItem_Treasure ContentsObj 18" '
                   '--input 352:12:366,372:1:376 ' + KNOWN),
    'shot-zelda': ('300', SCREEN, '--at 6 --do "200 room 19" --do "202 beside oVillager_Zelda 20 0" --do "203 face left" --input 215:1:219 ' + KNOWN),
    'shot-arcade': ('300', SCREEN, '--at 6:7 --do "203 place 278 408" --do "204 face up" ' + KNOWN),
    'shot-shop': ('262', SCREEN, '--at 6:14 ' + KNOWN),
    'shot-fairy': ('480', SCREEN, '--at 5 --do "200 room 19" --do "204 call HealthAdd -2.5" --input 206:12:300,420:1:424,520:1:524 ' + KNOWN),
    'shot-armos': ('546', SCREEN, '--at 3:boss --do "199 give Sword 1" --do "202 place 128 170" --do "203 face up" '
                   f'--input {SEEN}480:12:500,508:0:512,540:0:544,570:0:574 ' + KNOWN),
    'shot-ruins': ('262', SCREEN, '--at 8:5 --do "202 place 150 185" --do "203 face up" ' + KNOWN),
    'shot-temple': ('300', SCREEN, '--at 9:6 --do "202 place 100 150" ' + KNOWN),
    'shot-fortress': ('328', SCREEN, '--at 12:8 --do "199 give Sword 2" --do "202 place 128 130" --do "203 face right" '
                      f'--input {SEEN}260:0:264,292:0:296,324:0:328 ' + KNOWN),
}
PAIRS = ('forest', 'village', 'mines')
# Two programs side by side, each with its own hero (engine/tools/two_windows.py). Nothing else heavy should run meanwhile, they talk to each other
TOGETHER = ('392:762', '960x720', '--at 1:8 --seed 1 --do "1 day 5 10" --do "1 safe" --do "372 place 96 90" --do "372 as 1 place 128 90" --do "373 face right" '
            '--do "373 as 1 face down" --do "374 clear" --input 400:15:421,440:1:444,470:15:482,502:1:506,541:13:564,541:1:558,565:14:634,565:1:608 '
            '--friend 610:13:634,650:15:656')
EVERYTHING = [*SCENES, *(f'flat-{name}' for name in PAIRS), 'title', 'together']

# The header: scenes of a film, how long they are and how far down the wide cut lies in them. The tall one goes along with the hero from there to there
HEADER = [('journey', 480, 0, 0, 0), ('sewers', 240, 230, 640, 1130), ('village', 240, 230, 1024, 1200), ('mines', 240, 190, 1024, 1180)]
FADE = 24
# The year: from which picture of a scene on, and how many
YEAR = [('year-winter', 10, 230), ('year-evening', 0, 470), ('year-day', 0, 200)]
# Pieces of a scene: left, top, width and height in it, width on the page
LOOPS = {'rain': (440, 400, 1180, 700, 1080), 'fall': (880, 130, 1050, 840, 900), 'lava': (660, 330, 1240, 736, 1080), 'fire': (590, 110, 870, 580, 720),
         'leaves': (560, 60, 800, 640, 900)}
CLOSE = {'metal': (1130, 900, 870, 580), 'stone': (1250, 620, 780, 520), 'cloth': (960, 900, 900, 600)}
# Where the strip begins that a floor shows
STRIPS = [170, 250, 440, 470, 200, 330, 400, 340, 100, 330, 380, 480, 240, 260]
PAPER = (205, 30, 990, 930)  # what of a map has rooms


def run(*command):
    subprocess.run(['nice', *map(str, command)], check=True)


def play(names, draft):
    KEPT.mkdir(parents=True, exist_ok=True)
    flat_saves = KEPT / 'flat-saves'
    flat_saves.mkdir(exist_ok=True)
    (flat_saves / 'options.ini').write_text('[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="0"\r\nSquarePixels="1"\r\n')
    for name in names or EVERYTHING:
        if name == 'title':
            run(sys.executable, ROOT / 'engine/tools/title_pictures.py', 'wide', KEPT)
            continue
        if name == 'together':
            steps, size, how = TOGETHER
            run(sys.executable, ROOT / 'engine/tools/two_windows.py', 'site-together', *shlex.split(how), '--size', size, '--quality', 4, '--film', steps)
            shutil.copy(ROOT / 'build/scenes/site-together/film.mp4', KEPT / 'together.mp4')
            shutil.rmtree(ROOT / 'build/scenes/site-together')
            continue
        flat = name.startswith('flat-')
        steps, size, how = SCENES[name.removeprefix('flat-')]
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
        run(*call)
        made = ROOT / 'build/scenes' / f'site-{name}'
        shutil.copy(made / ('film.mp4' if ':' in steps else f'shot_{steps}.png'), KEPT / f'{name}.{"mp4" if ":" in steps else "png"}')
        shutil.rmtree(made)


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
    names = [name for name in EVERYTHING if list(KEPT.glob(f'{name}.*'))]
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


def save(image, name, size=None, quality=80):
    OUT.mkdir(parents=True, exist_ok=True)
    if size and image.size != size:
        image = image.resize(size, Image.LANCZOS)
    image.save(OUT / f'{name}.webp', quality=quality, method=6)
    print(f'{name}.webp {(OUT / f"{name}.webp").stat().st_size // 1024} KB')


def make_film(name, inputs, parts, quality, keys):
    """Writes one film for the page out of the [out] of these filters, with a whole picture in it at each of the seconds in `keys`."""
    OUT.mkdir(parents=True, exist_ok=True)
    target = OUT / f'{name}.mp4'
    run('ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', *(word for path in inputs for word in ('-i', path)), '-filter_complex', ';'.join(parts), '-map', '[out]',
        '-r', 60, '-c:v', 'libx264', '-preset', 'slower', '-crf', quality, '-tune', 'animation', '-pix_fmt', 'yuv420p', '-g', 240, '-sc_threshold', 0,
        '-force_key_frames', ','.join(map(str, keys)), '-color_primaries', 'bt709', '-color_trc', 'bt709', '-colorspace', 'bt709', '-color_range', 'tv',
        '-an', '-movflags', '+faststart', target)
    print(f'{name}.mp4 {target.stat().st_size / 1e6:.2f} MB')
    return target


def piece(first, frames, shape):
    return f'trim=start_frame={first}:end_frame={first + frames},setpts=PTS-STARTPTS,fps=60,{shape},format=yuv420p,setsar=1,settb=1/60'


def chain(name, scenes, fade, quality):
    """One film out of pieces of others: a scene, its first picture, how many, and the shape. Every piece fades into the next in its last pictures, the last
    one into the first, so the film can be repeated and each piece begins with a whole picture."""
    inputs, parts, starts = [], [], [0]
    for i, (scene, first, length, shape) in enumerate([*scenes, scenes[0]]):
        inputs.append(KEPT / f'{scene}.mp4')
        parts.append(f'[{i}:v]{piece(first, fade + (length if i < len(scenes) else 0), shape)}[s{i}]')
        starts.append(starts[-1] + length)
    last = 's0'
    for i in range(1, len(scenes) + 1):
        parts.append(f'[{last}][s{i}]xfade=transition=fade:duration={fade / 60}:offset={starts[i] / 60}[x{i}]')
        last = f'x{i}'
    end = starts[len(scenes)]
    parts.append(f'[{last}]trim=start_frame={fade}:end_frame={fade + end},setpts=PTS-STARTPTS[out]')
    film = make_film(name, inputs, parts, quality, [start / 60 for start in starts[:len(scenes)]])
    save(still(film, 0), name, quality=82)


def header(tall):
    scenes = []
    for scene, length, down, left, right in HEADER:
        if scene == 'journey':
            scene, shape = 'journey-tall' if tall else 'journey', 'scale=720:1040:flags=lanczos' if tall else 'scale=1600:900:flags=lanczos'
        elif tall:
            # Twice as large while it moves, or it would jump from pixel to pixel
            move = f'(1-cos(PI*min(1,max(0,(n-40)/{length - 60}))))/2'
            shape = f"scale=4096:3072:flags=bicubic,crop=2128:3072:x='2*({left}-532+({right - left})*{move})':y=0:exact=1,scale=720:1040:flags=lanczos"
        else:
            shape = f'scale=2048:1536:flags=lanczos,crop=2048:1152:0:{down},scale=1600:900:flags=lanczos'
        scenes.append((scene, 0, length, shape))
    chain('header-tall' if tall else 'header', scenes, FADE, 30)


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
        print(film.name, 'and its first pictures')


def loops():
    for name, (left, top, width, height, wide) in LOOPS.items():
        shape = f'scale=2048:1536:flags=lanczos,crop={width}:{height}:{left}:{top},scale={wide}:{round(wide * height / width / 2) * 2}:flags=lanczos'
        film = make_film(name, [KEPT / f'{name}.mp4'], [f'[0:v]{piece(0, 210, shape)},split[a][b]', *repeat(180, 30)], 27, [0])
        save(still(film, 0), name, quality=78)


def together():
    """Two windows side by side, with the narrow gap that is between them."""
    film = make_film('together', [KEPT / 'together.mp4'], [f'[0:v]{piece(0, 366, "scale=1440:540:flags=lanczos")},split[a][b]', *repeat(336, 30)], 27, [0])
    save(still(film, 110), 'together', quality=80)


def close():
    for name, place in CLOSE.items():
        save(crop(frame(name), *place), name, (720, 480))


def floors():
    for floor, top in enumerate(STRIPS):
        if not (KEPT / f'floor-{floor}.png').exists():
            print(f'floor-{floor} was not played, its picture stays')
            continue
        save(crop(frame(f'floor-{floor}'), 0, top, 2048, 768), f'floor-{floor}', (1920, 720), 74)


def maps():
    for number in (1, 2, 3):
        left, top, right, bottom = PAPER
        save(crop(frame(f'map-{number}'), left, top, right - left, bottom - top, 1280), f'map-{number}', (right - left, bottom - top), 82)


def shots():
    for name in SCENES:
        if name.startswith('shot-'):
            save(frame(name), name, (1280, 960))


def title():
    """The place of the title: the end of the page, the picture beside a link to it, and our logo."""
    save(Image.open(KEPT / 'title-place.png').convert('RGB'), 'end', (1920, 1080), 74)
    shared = Image.open(KEPT / 'title-with-logo.png').convert('RGB')
    crop(shared, 0, 0, 2560, 1344, 2560).resize((1200, 630), Image.LANCZOS).save(OUT / 'share.jpg', quality=88, optimize=True, progressive=True)
    logo = Image.open(ROOT / 'game/pictures/sNovaLogo.png').convert('RGBA')
    logo = logo.crop(logo.getbbox())
    logo.resize((1200, round(1200 * logo.height / logo.width)), Image.LANCZOS).save(OUT / 'logo.webp', quality=86, method=6)


PARTS = {'header': lambda: header(False), 'tall': lambda: header(True), 'pairs': pairs, 'loops': loops, 'together': together, 'close': close, 'year': year, 'floors': floors, 'maps': maps, 'shots': shots,
         'title': title}

if __name__ == '__main__':
    words = [word for word in sys.argv[1:] if word != '--draft']
    if words[:1] == ['play']:
        play(words[1:], '--draft' in sys.argv)
    elif words == ['sheet']:
        sheet()
    elif words[:1] == ['cut']:
        for part in words[1:] or PARTS:
            PARTS[part]()
    else:
        sys.exit(__doc__)
