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
room ctr-flat --quality 0
room ctr-raised --quality 1
room ctr-switch --quality 1 --do "250 call NovaOption_Set hd2d 0" --do "270 call NovaOption_Set hd2d 1"
shots=build/scenes
for name in ctr-flat ctr-raised ctr-switch; do
    log="$shots/$name/log.txt"
    grep -q '^3DS map ' "$log"
    grep -q '^\[state\] 279 playing' "$log"
    grep -E '^3DS map |^\[state\]|^\[stage\] 258 chance ' "$log" > "$shots/$name/world.txt"
done
# Checking the picture alone used to miss a tilted view that still told the scripts to draw the flat HUD.
# Trace goes through NovaHD_On and NovaHD_Point, as do the labels attached to figures.
for pair in ctr-flat:000 ctr-raised:111 ctr-switch:101; do
    log="$shots/${pair%:*}/log.txt"
    flags=$(awk '/^\[stage\] [0-9]+ global NovaHDView / { printf "%s", $5 }' "$log")
    test "$flags" = "${pair#*:}"
    projected=$(awk '/^\[at\] (245|260|280) / { printf "%d", ($5 != 1) }' "$log")
    test "$projected" = "${pair#*:}"
done
diff "$shots"/{ctr-flat,ctr-raised}/world.txt
diff "$shots"/{ctr-flat,ctr-switch}/world.txt
if cmp -s "$shots"/{ctr-flat,ctr-raised}/shot_260.png; then
    echo "The 3DS HD-2D switch still draws the flat room" >&2
    exit 1
fi
cmp "$shots"/{ctr-raised,ctr-switch}/shot_245.png
cmp "$shots"/{ctr-flat,ctr-switch}/shot_260.png
cmp "$shots"/{ctr-raised,ctr-switch}/shot_280.png
echo '3DS: switched both ways, identical world, chance and lower-screen pictures'

# Walk up the forest path, then enter the same view cold. The trunk and
# flowers must be in the same place after turning the raised view off and on while walking.
walk() {
    scene "$@" --shots 420,492,540,570,660 --input 455:12:659 --do "570 state" --do "646 chance" -- --every-picture
}
walk ctr-rain --quality 1
walk ctr-walk --quality 0
walk ctr-rejoin --quality 1 --do "475 call NovaOption_Set hd2d 0" --do "548 call NovaOption_Set hd2d 1"
for name in ctr-rain ctr-walk ctr-rejoin; do
    log="$shots/$name/log.txt"
    grep -q '^\[state\] 570 playing.*view at 0,163;' "$log"
    grep -E '^3DS map |^\[state\]|^\[stage\] 646 chance ' "$log" > "$shots/$name/world.txt"
done
diff "$shots"/{ctr-rain,ctr-walk}/world.txt
diff "$shots"/{ctr-rain,ctr-rejoin}/world.txt
cmp "$shots"/{ctr-rain,ctr-rejoin}/shot_420.png
cmp "$shots"/{ctr-walk,ctr-rejoin}/shot_540.png
cmp "$shots"/{ctr-rain,ctr-rejoin}/shot_570.png
cmp "$shots"/{ctr-rain,ctr-rejoin}/shot_660.png
echo '3DS: the moving forest matches a fresh view at the same place'
