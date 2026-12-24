# An emulated phone without a window, for the scripts beside this file, which read it. They set `out`, the folder for pictures.
#
# Needs ANDROID_HOME, the SDK with the emulator, ANDROID_AVD_HOME and AVD, the name of a phone in it with Android 12 or newer. What happens
# in it is forgotten, and it has a port and an adb server of its own.
export ANDROID_ADB_SERVER_PORT=5047 ANDROID_HOME ANDROID_AVD_HOME
: "${ANDROID_HOME:?}" "${ANDROID_AVD_HOME:?}" "${AVD:?}"
adb() { "$ANDROID_HOME/platform-tools/adb" -s emulator-5580 "$@"; }
s() { adb shell "$@"; }
shot() { adb exec-out screencap -p > "$out/$1.png"; }
# How the phone is held. Its player has locked the rotation upright, and the game goes along with the hand all the same.
hold() {
  local down
  case $1 in across) down=9.8:0:0 ;; turned) down=-9.8:0:0 ;; upright) down=0:9.8:0 ;; esac
  adb emu sensor set acceleration $down > /dev/null
}
# The places of the buttons on a screen of 1600x720 with 280 dots in an inch
press() { # BUTTON [MILLISECONDS]
  local at
  case $1 in A) at='1509 551' ;; B) at='1415 646' ;; select) at='655 658' ;; up) at='280 470' ;; left) at='195 551' ;; right) at='365 551' ;; esac
  s "input swipe $at $at ${2:-80}"
}
"$ANDROID_HOME/emulator/emulator" -avd "$AVD" -read-only -no-window -no-audio -no-boot-anim -no-snapshot -no-metrics -gpu host -memory 3072 \
  -port 5580 > "$out/emulator.txt" 2>&1 &
trap 'adb emu kill; "$ANDROID_HOME/platform-tools/adb" kill-server' EXIT
trap 'exit 1' INT TERM
until [ "$(timeout 5 "$ANDROID_HOME/platform-tools/adb" -s emulator-5580 shell getprop sys.boot_completed 2> /dev/null)" = 1 ]; do
  kill -0 $! 2> /dev/null || { cat "$out/emulator.txt"; exit 1; }
  sleep 2
done
# The emulator frees the rotation and changes the time until the screen goes off, a moment after it says so.
until grep -q 'screen off timeout' "$out/emulator.txt"; do sleep 1; done
sleep 5
# In its first moments the connection can break off.
until s 'wm size 720x1600; wm density 280; cmd window user-rotation lock 0; settings put system screen_off_timeout 1800000'; do sleep 5; done
hold across
as_root() { # `adb root` ends the connection as well
  for i in 1 2 3 4 5 6; do
    adb root || true
    sleep 5
    [ "$(timeout 30 "$ANDROID_HOME/platform-tools/adb" -s emulator-5580 shell id -u)" != 0 ] || return 0
    adb reconnect offline || true
  done
  echo 'The phone does not let us in as root.'; exit 1
}
