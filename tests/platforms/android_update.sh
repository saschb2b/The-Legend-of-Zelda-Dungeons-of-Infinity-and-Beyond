#!/bin/bash
# Installs a new app for Android over the published one, as its player does, and looks whether the saves stay, in an emulator without a window.
#
#   ANDROID_HOME=SDK ANDROID_AVD_HOME=FOLDER AVD=NAME tests/platforms/android_update.sh OLD NEW ORIGINAL SAVES OUT [NEXT...]
#
# OLD, NEW and NEXT, the versions after it, are signed with the same key. For a test that can be any key. ORIGINAL is PortMaster's
# zeldadoi.zip, SAVES a folder with saves of the old version and an adventure to go on with. The new app is opened with the icon of the old
# one, and ended in the middle of its first start. emulator.sh says what the phone NAME has to be. It has to allow `adb root`. Leaves
# pictures in OUT to compare the adventures.
set -e
old=$1 new=$2 original=$3 saves=$4 out=$5 app=io.github.saschb2b.beyond
files=/data/data/$app/files mistakes=0

mkdir -p "$out"
. "$(dirname "$0")/emulator.sh"
as_root
start() { s am start -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -n $app/$app.Installer; }
hashes() { s "cd $files/Saves/NovaAdventureStep && sha256sum *" | sort; }
there() { s "ls -d $files/$1" > /dev/null 2>&1; }
check() { # WHAT COMMAND…
  local what=$1
  shift
  if "$@"; then echo "ok   $what"; else echo "BAD  $what"; mistakes=$((mistakes + 1)); fi
}

adventure() { # NAME: a new version goes on with it
  start
  until there zeldadoi.port; do sleep 1; done
  sleep 15; shot "$1-title"
  for i in 1 2 3; do press A; sleep 4; done
  sleep 6; shot "$1-adventure"
  adb pull $files/Saves/NovaAdventureStep "$out/saves-$1" > /dev/null
  check "$1: everything that the players had is there" python3 "$(dirname "$0")/saves.py" "$out/saves-old" "$out/saves-$1"
}

adb uninstall $app > /dev/null || true
adb install "$old"
adb push "$original" /data/local/tmp/port.zip > /dev/null
adb push "$saves/." /data/local/tmp/saves/ > /dev/null
s "mkdir -p $files/Saves/NovaAdventureStep && cp /data/local/tmp/saves/* $files/Saves/NovaAdventureStep/ && mv /data/local/tmp/port.zip $files/ &&
  chown -R \$(stat -c %u:%g /data/data/$app) $files && restorecon -R $files"
start
until there 'game-*/patch-version.txt'; do sleep 1; done
sleep 25; shot 1-old-title
for i in 1 2 3; do press A; sleep 4; done
sleep 6; shot 2-old-adventure
s input keyevent KEYCODE_HOME; sleep 3
s am force-stop $app
s "ls -A $files" > "$out/files-old.txt"
hashes > "$out/saves-old.txt"
adb pull $files/Saves/NovaAdventureStep "$out/saves-old" > /dev/null

adb install -r "$new"
check 'the saves are the same after the installation' diff "$out/saves-old.txt" <(hashes)
start
sleep 2; shot 3-first-start
s am force-stop $app
check 'the saves are the same after a first start that was interrupted' diff "$out/saves-old.txt" <(hashes)
adventure 4-new
s "ls -A $files" | tee "$out/files-new.txt"
check 'nothing is left of the old copy of the game' [ "$(grep -cvE '^(Saves|zeldadoi\.port|data_[dr]\.cache|log(-before)?\.txt)$' "$out/files-new.txt")" = 0 ]
check 'all saves are still there' [ -z "$(grep -vxFf <(hashes | awk '{ print $2 }') <(awk '{ print $2 }' "$out/saves-old.txt"))" ]
for next in "${@:6}"; do
  s input keyevent KEYCODE_HOME; sleep 3
  s am force-stop $app
  hashes > "$out/saves-before.txt"
  adb install -r "$next"
  version=$(s dumpsys package $app | sed -n 's/ *versionName=//p')
  check "$version: the saves are the same after the installation" diff "$out/saves-before.txt" <(hashes)
  adventure "5-$version"
done
s cat $files/log.txt > "$out/log.txt"
check 'the old app does not go over the new one' grep -q VERSION_DOWNGRADE <(adb install -r "$old" 2>&1)
adb logcat -d -s AndroidRuntime DEBUG | tail -n +2 | tee "$out/crashes.txt"
exit $((mistakes > 0))
