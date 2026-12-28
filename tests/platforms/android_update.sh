#!/bin/bash
# Installs each new app for Android over the one before, as a player does, and looks whether the saves stay, in an emulator without a window.
#
#   ANDROID_HOME=SDK ANDROID_AVD_HOME=FOLDER AVD=NAME tests/platforms/android_update.sh ORIGINAL SAVES OUT APK...
#
# Each APK is the next version, all with the same signature (sign.py). ORIGINAL is PortMaster's zeldadoi.zip, SAVES a folder savedata with an
# adventure to go on with. The first start of a new version is ended in the middle. emulator.sh says what the phone NAME has to be. Leaves
# pictures in OUT to compare the adventures.
set -e
original=$1 saves=$3/saves out=$3 first=$4 mistakes=0
mkdir -p "$out"
cp -r "$2" "$saves"
. "$(dirname "$0")/emulator.sh"
unasked "$saves"
place() { s "cd $files && ls -d savedata Saves/NovaAdventureStep 2> /dev/null" | head -n 1; }  # the second name is that of 3.0.0-beta.1
hashes() { s "cd $files/$(place) && sha256sum *" | sort; }
check() { # WHAT COMMAND…
  local what=$1
  shift
  if "$@"; then echo "ok   $what"; else echo "BAD  $what"; mistakes=$((mistakes + 1)); fi
}
kept() { # NAME WHEN
  adb pull "$files/$(place)" "$out/saves-$1" > /dev/null
  check "$version: everything that the player had is there $2" python3 "$(dirname "$0")/saves.py" "$saves" "$out/saves-$1"
}
adventure() { # goes on with it
  start
  until s "ls $files/zeldadoi.port" > /dev/null 2>&1; do sleep 1; done
  # After an update every shader is made anew. Versions up to 3.0.0-beta.4 do not say when that is over.
  for i in {1..90}; do s "grep -q '^Now at ' $files/log.txt" && break; sleep 1; done
  sleep 5; shot "$version-title"
  for i in 1 2 3; do press A; sleep 4; done
  sleep 6; shot "$version-adventure"
  s input keyevent KEYCODE_HOME; sleep 3
  s am force-stop $app
  kept "$version" 'after the adventure has gone on'
}

adb uninstall $app > /dev/null || true
for apk in "${@:4}"; do
  adb install -r "$apk"
  version=$(s dumpsys package $app | sed -n 's/ *versionName=//p')
  if [ "$apk" = "$first" ]; then
    give "$original" zeldadoi.zip
    give "$saves" "$([ "$version" = 3.0.0-beta.1 ] && echo Saves/NovaAdventureStep || echo savedata)"
  else
    check "$version: the saves are the same after the installation" diff "$out/hashes.txt" <(hashes)
    start; sleep 2; shot "$version-first-start"
    s am force-stop $app
    kept "$version-first-start" 'after a first start that was interrupted'
  fi
  adventure
  hashes > "$out/hashes.txt"
done
s "ls -A $files" | tee "$out/files.txt"
s cat $files/log.txt > "$out/log.txt"
check 'an older app does not go over a newer one' grep -q VERSION_DOWNGRADE <(adb install -r "$first" 2>&1)
adb logcat -d -s AndroidRuntime DEBUG | tail -n +2 | tee "$out/crashes.txt"
exit $((mistakes > 0))
