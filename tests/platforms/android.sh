#!/bin/bash
# Plays the trial for Android in an emulator without a window, by touch: first start, first field, away and back, the phone turned and
# held upright, out through the menu, a second start without a network, and one after the app was ended from outside. Leaves pictures, a
# film and log.txt in OUT.
#
#   ANDROID_HOME=SDK ANDROID_AVD_HOME=FOLDER AVD=NAME tests/platforms/android.sh APK ORIGINAL OUT
#
# ORIGINAL is PortMaster's zeldadoi.zip, or - to load it from there. emulator.sh says what the phone NAME has to be. ABI=arm64-v8a takes the
# library for real phones, if the emulator translates it. The graphics are those of this PC: it says nothing about the speed of a phone. Some
# seconds of standstill at the first field are the shaders.
set -e
apk=$1 original=$2 out=$3 app=io.github.saschb2b.beyond.trial
in_app() { s "run-as $app $*"; }
start() { s am start -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -n $app/io.github.saschb2b.beyond.${1:-Game}Activity > /dev/null; }
said() {  # a line in log.txt, which the program writes at once
  for i in $(seq 180); do ! in_app "grep -q '$1' files/log.txt" 2> /dev/null || return 0; sleep 1; done
  echo "log.txt does not say \"$1\"."; exit 1
}
goes_on() { [ "$(s pidof $app)" = "$process" ] || { echo "The game has ended: $1."; exit 1; }; }

mkdir -p "$out"
. "$(dirname "$0")/emulator.sh"
s cmd overlay enable --user 0 com.android.internal.display.cutout.emulation.hole
adb install ${ABI:+--abi "$ABI"} "$apk"
if [ "$original" != - ]; then
  adb push "$original" /data/local/tmp/zeldadoi.zip > /dev/null
  in_app "mkdir -p files; run-as $app cp /data/local/tmp/zeldadoi.zip files/"
fi

start; sleep 5; shot 1-first-start
said 'now drawn'; sleep 8; shot 2-title
for i in 1 2 3 4; do press A; sleep 3; done
said '^Title: '; sleep 15; shot 3-field; process=$(s pidof $app)
s 'screenrecord --time-limit 60 --bit-rate 10000000 /sdcard/film.mp4' & film=$!
sleep 1
for i in 1 2; do press up 1200; press B; press right 600; press B; press up 1500; press left 600; press B; done
sleep 1; s pkill -2 screenrecord; wait $film || true
adb pull /sdcard/film.mp4 "$out" > /dev/null
s input keyevent KEYCODE_HOME; sleep 5; shot 4-away
until s am send-trim-memory $app COMPLETE 2> /dev/null; do sleep 2; done  # not at once, Android says
start; sleep 8; shot 5-back; goes_on 'it was away'
hold turned; sleep 3; shot 6-turned
hold upright; sleep 3; shot 7-upright
hold across; sleep 3; goes_on 'the phone was turned'
s settings put secure theme_customization_overlay_packages "'{\"android.theme.customization.system_palette\":\"B1611C\"}'"; sleep 10
goes_on 'a new wallpaper has brought other colours'
press B; sleep 1; press select; sleep 2; shot 8-pause
press up; sleep 1; press A; sleep 2; press up; sleep 1; press A; sleep 4; shot 9-left
in_app cat files/log.txt | tee "$out/log.txt"
start Log; sleep 8; shot 10-log
s input keyevent KEYCODE_HOME; s cmd connectivity airplane-mode enable; start; sleep 3; said 'now drawn'; sleep 3; shot 11-second-start
s am force-stop $app; start; said 'log-before.txt'; start Log; sleep 8; shot 12-both-logs
adb logcat -d -s AndroidRuntime DEBUG | tail -n +2 > "$out/crashes.txt"
