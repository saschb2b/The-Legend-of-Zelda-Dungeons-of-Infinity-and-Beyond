#!/bin/bash
# Run with tools/beyond.py run --build on Linux. An optional scene name and its arguments take a particular picture instead.
set -eu
out=$(realpath -m "${1:?Give the test build a folder of its own}")
shift
export DO_NOT_TRACK=1
cmake -S engine -B "$out" -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-Os -DNDEBUG" -DCMAKE_CXX_FLAGS='-D__3DS__ -DSDL_MAIN_HANDLED' \
    -DBEYOND_SCRIPTS="$out/stage/game" -DCMAKE_PROJECT_INCLUDE="$PWD/tests/platforms/3ds_view.cmake" \
    -DBEYOND_OFFLINE=ON -DBEYOND_SDL_SURFACE=ON -DBEYOND_SDL_FLAT=ON -DBEYOND_SDL_PAGES_MB=12
python3 -B engine/tools/scene.py --build "$out" --jobs "${JOBS:-3}" --original "$BEYOND_ORIGINAL/game.droid"
python3 -B - "$out" <<'PYTHON'
import runpy
import sys
from pathlib import Path

sys.path.insert(0, 'engine/tools')
out = Path(sys.argv[1])
(out / 'compact').mkdir(exist_ok=True)
runpy.run_path('platforms/3ds/package.py')['pack'](out / 'stage/game', out / 'compact')
PYTHON
scene() {
    python3 -B engine/tools/scene.py --program "$out/beyond" --additions "$out/compact/beyond.pack" \
        --size 400x240 --data "$BEYOND_ORIGINAL" "$@"
}
if [ "$#" -gt 0 ]; then
    scene "$@"
    exit
fi
room() {
    scene "$@" --at 9:5 --shots 245,260,280 --do "240 trace" --do "244 get global NovaHDView" --do "258 chance" \
        --do "259 get global NovaHDView" --do "279 get global NovaHDView" --do "279 state" -- --every-picture
}
# Quality 0 writes the old HD2D="0" preference. Neither it nor a late command should change the view.
room ctr-flat --quality 0
room ctr-raised --quality 1
room ctr-switch --quality 1 --do "250 call NovaOption_Set hd2d 0" --do "270 call NovaOption_Set hd2d 1"
shots=build/scenes
# The trace follows the same projection as the labels attached to figures. Check it as well as the HUD flag.
for name in ctr-flat ctr-raised ctr-switch; do
    log="$shots/$name/log.txt"
    grep -q '^3DS companion ' "$log"
    grep -q '^\[state\] 279 playing' "$log"
    grep -E '^3DS companion |^\[state\]|^\[stage\] 258 chance ' "$log" > "$shots/$name/world.txt"
    flags=$(awk '/^\[stage\] [0-9]+ global NovaHDView / { printf "%s", $5 }' "$log")
    test "$flags" = 111
    projected=$(awk '/^\[at\] (245|260|280) / { printf "%d", ($5 != 1) }' "$log")
    test "$projected" = 111
done
same_view() {
    diff "$shots/$1/world.txt" "$shots/$2/world.txt"
    for picture in "$shots/$1"/shot_*.png; do
        cmp "$picture" "$shots/$2/${picture##*/}"
    done
}
same_view ctr-raised ctr-flat
same_view ctr-raised ctr-switch
grep -Fq 'HD2D="1"' "$shots/ctr-switch/saves/options.ini"
echo '3DS: the HD-2D room, HUD, chance and lower panel agree even with the old flat setting'

# Pause > Options > Display. The first row now changes the pixel shape. Reset the tab and check the file.
scene ctr-display --at 9:5 --quality 0 --input 260:8:262,277:13:279,291:1:293,308:5:310,330:1:332,350:2:352,380:13:382,406:1:408,433:8:435 \
    --do '342 get global NovaSquarePixels' --do '342 get global NovaHDView' --do '421 get global NovaSquarePixels' \
    --do '421 get global NovaHDView' --do '421 get global NovaHDQuality' --do '455 state' --shots 322,342,400,421 -- --every-picture
for field in '342 global NovaSquarePixels 1' '342 global NovaHDView 1' '421 global NovaSquarePixels 0' \
    '421 global NovaHDView 1' '421 global NovaHDQuality 1' '455 playing'; do
    grep -Fq "] $field" "$shots/ctr-display/log.txt"
done
for setting in 'HD2D="0"' 'HD2DQuality="0"' 'HD2DBlur="5"'; do
    grep -Fq "$setting" "$shots/ctr-display/saves/options.ini"
done

# The side panel, lower LCD and open map all use the same paper and area colours.
lcd="$out/companion.rgba"
: > "$lcd"
BEYOND_TEST_LCD="$lcd" scene ctr-sheet --at 6:0 --quality 1 --do '240 call NovaSides_Open 1' --shots 265 -- --every-picture
# CurseEffects.MapNotVisible must blank the existing plan on both LCDs before the next tap.
hidden="$out/hidden.rgba"
: > "$hidden"
BEYOND_TEST_LCD="$hidden" scene ctr-hidden --at 6:0 --quality 1 --do '240 call NovaSides_Open 1' \
    --do '250 set global CurseEffect 11' --do '251 set global Cursed 1' --do '254 get global MapHidden' \
    --input 275:3:277,349:3:351 --shots 254,307,390 -- --every-picture
grep -Fq '[stage] 254 global MapHidden 1' "$shots/ctr-hidden/log.txt"
scene ctr-flat-sheet --at 6:0 --quality 0 --input 275:3:277,349:3:351 --do '310 state' --do '390 state' \
    --shots 265,307,395 -- --every-picture
grep -Fq '[state] 310 map;' "$shots/ctr-flat-sheet/log.txt"
grep -Fq '[state] 390 playing;' "$shots/ctr-flat-sheet/log.txt"

# Press ZL before opening the large page. This route needs the Status sprites and a second alphabet together.
scene ctr-status-ja --at 6:1 --seed 6 --language ja --quality 1 --do '229 safe' \
    --do '299 state' --do '352 state' --do '430 state' --input 274:11:280,330:3:332,395:3:397 \
    --shots 299,352,430 -- --every-picture
grep -Fq '[state] 352 map;' "$shots/ctr-status-ja/log.txt"
grep -Fq '[state] 430 playing;' "$shots/ctr-status-ja/log.txt"

# Android's companion route at the 320 by 240 LCD's own coordinates. No gamepad presses.
scene ctr-stylus --at 6:0 --quality 1 --do '250 give BombBag' --do '251 give Bombs 0 6' --do '252 give Hookshot' \
    --do '314 hand' --do '408 hand' --do '490 hand' --do '555 state' --do '608 state' \
    --shots 265,314,346,405,490,549,608 -- --every-picture \
    --fingers 286:198:135:289,324:198:221:327,348:198:135:351,369:47:230:372,455:131:230:458,523:82:112:526,570:82:112:573
for at in '314 on X: oItem_Hookshot' '408 on X: oItem_Bombs 0, 5 of them' '490 on X: nothing' '555 map;' '608 playing;'; do
    grep -Fq "] $at" "$shots/ctr-stylus/log.txt"
done
# Switching back to the simple map cancels the old companion. A released tap there cannot open the map above.
scene ctr-simple --at 6:0 --quality 1 --do '260 call NovaOption_Set companion 0' --do '300 state' \
    --do '320 call NovaOption_Set companion 1' --do '360 state' --shots 259,280,355 \
    -- --every-picture --fingers 267:82:112:270,336:82:112:339
grep -q '^3DS map ' "$shots/ctr-simple/log.txt"
grep -q '^\[state\] 300 playing;' "$shots/ctr-simple/log.txt"
grep -q '^\[state\] 360 map;' "$shots/ctr-simple/log.txt"
echo '3DS: the stylus equipped, used, dropped, opened the map and returned. The simple map took no input.'

# Try the old switch during a moving forest view as well as in a still room.
walk() {
    scene "$@" --shots 420,492,540,570,660 --input 455:12:659 --do "570 state" --do "646 chance" -- --every-picture
}
walk ctr-rain --quality 1
walk ctr-walk --quality 0
walk ctr-rejoin --quality 1 --do "475 call NovaOption_Set hd2d 0" --do "548 call NovaOption_Set hd2d 1"
for name in ctr-rain ctr-walk ctr-rejoin; do
    log="$shots/$name/log.txt"
    grep -q '^\[state\] 570 playing.*view at 0,163;' "$log"
    grep -E '^3DS companion |^\[state\]|^\[stage\] 646 chance ' "$log" > "$shots/$name/world.txt"
done
same_view ctr-rain ctr-walk
same_view ctr-rain ctr-rejoin
echo '3DS: the moving forest matches a fresh view at the same place'

# Exercise a bomb, the live door states and a sword swing. State alone cannot spot an invisible passage or hit.
scene ctr-breach --quality 1 --seed 6 --do '200 room 1' --do '229 safe' --do '260 place 135 118' --do '261 face up' \
    --do '290 set oBush:x=912 State 5' --do '290 set oBush:x=928 State 5' --do '290 set oBush:x=944 State 5' \
    --do '295 set oBush:x=912 State 5' --do '295 set oBush:x=928 State 5' --do '295 set oBush:x=944 State 5' \
    --do '300 place 168 93' --do '301 face up' --do '302 give Bombs 0 3' --do '303 equip Bombs' \
    --do '305 get oCastleWallDoor Closed' --do '458 get oCastleWallDoor Closed' --do '670 state' \
    --input 325:2:329,344:13:370,510:12:636 --shots 307,417,485,674 -- --every-picture
scene ctr-doors --quality 1 --seed 6 --do '16 floor 1' --do '200 room 0' --do '227 safe' \
    --do '269 doors 0' --do '323 doors 1' --do '377 doors 2' --do '431 doors 8' --do '485 doors 9' --do '539 doors 0' \
    --shots 317,371,425,479,533,587 -- --every-picture
scene ctr-hit --quality 1 --seed 6 --do '16 floor 1' --do '200 room 0' --do '232 clear' --do '233 safe' \
    --do '235 face up' --do '238 give Sword 1' --do '242 spawn oEnemy_Popo 0 -21' --do '243 spawn oEnemy_Popo -42 -21' \
    --do '244 get oEnemy_Popo Energy' --do '251 get oEnemy_Popo Energy' --input 246:0:251 --shots 245,251,254,257,260 -- --every-picture

# Walk through a locked door with a key, turn back and then check the other axis in the same starting room.
scene ctr-across --quality 1 --seed 6 --do '16 floor 1' --do '200 room 0' --do '227 safe' --do '238 give Key 0 1' \
    --do '249 doors' --do '252 place 189 134' --do '253 face right' --do '316 doors' --do '390 state' --do '607 state' \
    --input 276:15:358,455:14:578 --shots 265,348,360,372,390,500,512,524,607 -- --every-picture
scene ctr-through --quality 1 --seed 6 --do '16 floor 1' --do '200 room 0' --do '227 safe' --do '252 place 184 70' \
    --do '253 face up' --do '395 state' --do '585 state' --input 276:12:365,440:13:565 \
    --shots 265,328,340,352,364,395,472,484,496,585 -- --every-picture
scene ctr-concealed --quality 1 --seed 6 --do '16 floor 1' --do '200 room 3' --do '229 safe' \
    --do '245 place 128 53' --do '246 face up' --do '260 doors' --do '360 state' --shots 275,360 -- --every-picture

python3 -B - "$shots" "$lcd" "$hidden" <<'PYTHON'
from pathlib import Path
import sys
from PIL import Image

root = Path(sys.argv[1])

def log(scene):
    return (root / scene / 'log.txt').read_text()

def frame(scene, step):
    picture = Image.open(root / scene / f'shot_{step}.png').convert('RGB')
    assert picture.size == (400, 240), (scene, step, picture.size)
    return picture.load()

def samples(picture, left, top, right, bottom):
    for y in range(top, bottom):
        for x in range(left, right):
            yield picture[x, y]

# The missing paper pass left a plain white rectangle. A missing ink pass left blue boxes.
# The two village rooms should be green, with brown paper visible between them.
def sheet(picture, bounds, name, hidden=False):
    pixels = list(samples(picture, *bounds))
    paper = sum(r > g + 10 and g > b + 20 for r, g, b in pixels)
    rooms = sum(g > r and g > b + 15 for r, g, b in pixels)
    assert paper > len(pixels) * .45, (name, paper)
    assert (rooms == 0 if hidden else rooms > len(pixels) * .03), (name, rooms, hidden)

status = log('ctr-status-ja')
assert 'SDL: cannot' not in status and 'out of memory' not in status.lower(), 'Status lost a texture'
sheet(frame('ctr-status-ja', 299), (332, 68, 378, 108), 'Status after ZL')
sheet(frame('ctr-status-ja', 352), (88, 10, 348, 220), 'full map after ZL')
for index, scene, step in [(2, 'ctr-sheet', 265), (3, 'ctr-hidden', 254)]:
    lcd = Path(sys.argv[index])
    with lcd.open('rb') as stream:
        stream.seek(-320 * 240 * 4, 2)
        lower = Image.frombytes('RGBA', (320, 240), stream.read()).convert('RGB')
    lcd.unlink()
    sheet(lower.load(), (44, 18, 168, 188), 'lower LCD', scene == 'ctr-hidden')
    sheet(frame(scene, step), (332, 68, 378, 108), 'status', scene == 'ctr-hidden')
for scene, step in [('ctr-stylus', 549), ('ctr-flat-sheet', 307), ('ctr-hidden', 307)]:
    sheet(frame(scene, step), (88, 10, 348, 220), scene, scene == 'ctr-hidden')
print('3DS: the side map, touch screen and both full pages have paper and ink')

# The crack has torches on both sides. A hole replaces it after the explosion, with no second build of the same room.
castle = log('ctr-breach')
assert '305 oCastleWallDoor Closed 1' in castle and '458 oCastleWallDoor Closed 0' in castle, 'the bomb did not open the castle'
assert '670 playing; floor 1 room 0 ' in castle and castle.count('BUILT 0:1 ') == 1, 'expected one exterior build and a successful crossing'
before, after = (frame('ctr-breach', step) for step in (417, 485))
for shot in (before, after):
    # Look for the joints in the masonry left of the torches, away from the bomb, HUD and bushes.
    edges = sum(max(abs(a - b) for a, b in zip(shot[x, y], shot[x + 1, y])) > 20
                for y in range(5, 56) for x in range(90, 198))
    assert edges > 165, 'missing castle wall'
    for left in (210, 277):
        assert sum(r > 160 and r > 1.4 * g and g > 1.3 * b for r, g, b in samples(shot, left, 0, left + 20, 20)) > 15, f'missing torch at {left}'
def dark(shot):
    return sum(max(rgb) < 16 for rgb in samples(shot, 240, 25, 264, 49))
assert dark(after) > dark(before) + 200, 'the breach should replace the crack'

assert log('ctr-doors').count('BUILT 1:0 ') == 1, 'a door change rebuilt the room'
def changed(first, second):
    return sum(max(abs(a - b) for a, b in zip(p, q)) > 40 for p, q in zip(first, second))

doors = [frame('ctr-doors', step) for step in (317, 371, 425, 479, 533, 587)]
for bounds in [(238, 16, 294, 60), (302, 87, 348, 143), (175, 206, 228, 240)]:
    opened, closed, locked, secret, found, again = [list(samples(shot, *bounds)) for shot in doors]
    assert opened == again, f'door did not return to open at {bounds}'
    for name, other in [('shut', closed), ('locked', locked), ('hidden', secret)]:
        assert changed(opened, other) > 35, f'{name} looks open at {bounds}'
    assert changed(closed, locked) > 8, f'missing lock at {bounds}'
    assert changed(secret, found) > 8, f'discovered passage stayed hidden at {bounds}'

# Stand against a secret entrance long enough to finish the room if it were eligible.
hidden = log('ctr-concealed')
assert any('260 ' in line and 'Top status 8 ' in line and 'to 7' in line for line in hidden.splitlines())
assert '360 playing; floor 1 room 3 ' in hidden and 'BUILT 1:7 ' not in hidden

# The game wakes the figures in the next room early. Watch the floor *under* them throughout the pan.
across = log('ctr-across')
assert any('249 ' in line and 'Right status 2 ' in line for line in across.splitlines())
assert any('316 ' in line and 'Right status 0 ' in line for line in across.splitlines())
for scene, entered, room, returned in [('ctr-across', 390, 1, 607), ('ctr-through', 395, 3, 585)]:
    events = log(scene)
    assert f'{entered} playing; floor 1 room {room} ' in events and f'{returned} playing; floor 1 room 0 ' in events
    assert events.count('BUILT 1:0 ') == 1, f'{scene} rebuilt the starting room on return'

# A stretched edge can still have lots of detail in the direction perpendicular to travel.
for scene, steps, bounds, dx, dy in [
    ('ctr-across', (348, 360, 372), (242, 50, 341, 190), 1, 0),
    ('ctr-across', (500, 512, 524), (58, 50, 160, 190), 1, 0),
    ('ctr-through', (328, 340, 352, 364), (70, 10, 330, 75), 0, 1),
    ('ctr-through', (472, 484, 496), (70, 157, 330, 220), 0, 1),
]:
    for step in steps:
        pixels = frame(scene, step)
        left, top, right, bottom = bounds
        contrast = sum(abs(pixels[x, y][1] - pixels[x + dx, y + dy][1]) > 12
                       for y in range(top, bottom - 1) for x in range(left, right - 1))
        assert contrast > 600, f'{scene} step {step} has no approaching room'

# Both targets use the same atlas. Only the one struck should flash.
hit = log('ctr-hit')
assert '244 oEnemy_Popo Energy 4 4' in hit and '251 oEnemy_Popo Energy 2.67 4' in hit
def bright(shot, left, channel):
    return sum(rgb[channel] > 150 and rgb[channel] > 1.5 * max(rgb[1], rgb[2 - channel])
               for rgb in samples(shot, left, 54, left + 24, 116))

plain = frame('ctr-hit', 245)
for step, channel in [(251, 0), (257, 2)]:
    struck = frame('ctr-hit', step)
    assert bright(struck, 188, channel) > bright(plain, 188, channel) + 50, f'missing hit colour at step {step}'
    assert bright(struck, 136, channel) <= bright(plain, 136, channel) + 10, f'unhurt enemy flashed at step {step}'
print('The 3DS blast, door states, four crossings and sword flashes passed')
PYTHON
