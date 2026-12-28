#!/bin/bash
# HDR of the app for Android, in an emulator without a window whose display gets light above white for it. Then that light changes as on a real
# phone: a brighter display, the battery saver, a film of the screen, a television beside it, another app, the phone turned, no HDR any more.
# After each of them log.txt has to say so. At the end the game breaks off in its first pictures with HDR, and has to come back without.
# This tells whether the picture finds its way to the display, not how it looks there.
#
#   ANDROID_HOME=SDK ANDROID_AVD_HOME=FOLDER AVD=NAME tests/platforms/android_hdr.sh APK ORIGINAL OUT
#
# APK and ORIGINAL are those of android.sh. emulator.sh says what the phone NAME has to be, and here it needs Android 15 or newer. Leaves pictures,
# the film and log.txt in OUT. Needs Docker, for a few lines of Java: only the system itself may give a display HDR.
set -e
apk=$1 original=$2 out=$3 mistakes=0
mkdir -p "$out/display"
# What a maker writes down for an OLED: white has up to 500 candelas, and what is brighter up to 1200. How many times white that is at most
# depends on the brightness, and without these numbers Android shows no HDR beside anything else.
cat > "$out/display/display.xml" <<'END'
<?xml version="1.0" encoding="utf-8"?>
<displayConfiguration>
  <name>Built-In Display</name>
  <screenBrightnessMap>
    <point><value>0.0</value><nits>2.0</nits></point>
    <point><value>0.5</value><nits>500.0</nits></point>
    <point><value>1.0</value><nits>1200.0</nits></point>
  </screenBrightnessMap>
  <screenBrightnessDefault>0.2</screenBrightnessDefault>
  <highBrightnessMode enabled="true">
    <transitionPoint>0.5</transitionPoint>
    <minimumLux>10000</minimumLux>
    <timing><timeWindowSecs>1800</timeWindowSecs><timeMaxSecs>1800</timeMaxSecs><timeMinSecs>60</timeMinSecs></timing>
    <allowInLowPowerMode>false</allowInLowPowerMode>
    <minimumHdrPercentOfScreen>0.5</minimumHdrPercentOfScreen>
    <sdrHdrRatioMap>
      <point><sdrNits>2.0</sdrNits><hdrRatio>8.0</hdrRatio></point>
      <point><sdrNits>200.0</sdrNits><hdrRatio>5.0</hdrRatio></point>
      <point><sdrNits>500.0</sdrNits><hdrRatio>2.0</hdrRatio></point>
    </sdrHdrRatioMap>
  </highBrightnessMode>
  <quirks><quirk>canSetBrightnessViaHwc</quirk></quirks>
</displayConfiguration>
END
cat > "$out/display/Types.java" <<'END'
/** Tells the display of a phone which kinds of HDR it has, by the numbers of Display.HdrCapabilities, or with none that it has no HDR. */
public final class Types {
    public static void main(String[] words) throws Exception {
        android.os.Looper.prepareMainLooper();
        Class<?> displays = Class.forName("android.hardware.display.DisplayManagerGlobal");
        displays.getMethod("overrideHdrTypes", int.class, int[].class).invoke(displays.getMethod("getInstance").invoke(null), 0,
            java.util.Arrays.stream(words).mapToInt(Integer::parseInt).toArray());
        System.exit(0);
    }
}
END
python3 - "$(dirname "$0")/../.." "$out/display" <<'END'
import sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
from platforms import build
build.in_container('android', Path(sys.argv[2]).resolve(), 'sh', '-ec', '''
  javac --release 8 -Xlint:-options -cp /opt/sdk/android.jar -d /tmp/types /out/Types.java
  PATH=/opt/sdk/tools:$PATH d8 --release --lib /opt/sdk/android.jar --min-api 34 --output /out/types.jar /tmp/types/Types.class''')
END

. "$(dirname "$0")/emulator.sh"
types() { s "CLASSPATH=/data/local/tmp/types.jar app_process /system/bin Types $*"; }
film() { s am startservice --user 0 -n com.android.systemui/.screenrecord.RecordingService -a "com.android.systemui.screenrecord.$1" > /dev/null; }
known=0
expect() { # WHAT PATTERN: within a minute log.txt says so, further down than what was expected before
  local found
  for i in $(seq 60); do
    found=$(s "tail -n +$((known + 1)) $files/log.txt 2> /dev/null | grep -a -n -m 1 -E '$2'" | cut -d : -f 1)
    [ -z "$found" ] || { echo "ok   $1"; known=$((known + found)); return; }
    sleep 1
  done
  echo "BAD  $1. The last word was: $(s "grep -a -E '^(HDR: |The display |The app |The player wants)' $files/log.txt" | tail -n 1)"
  mistakes=$((mistakes + 1))
}
bright='^HDR: (3\.9|4).* times white now'

id=$(s dumpsys SurfaceFlinger --display-id | sed -n 's/^Display \([0-9]*\) .*/\1/p' | head -n 1)
s 'mkdir -p /data/system/displayconfig; settings put global hide_error_dialogs 1'  # of the system, which starts anew here
adb push "$out/display/display.xml" "/data/system/displayconfig/display_id_$id.xml" > /dev/null
adb push "$out/display/types.jar" /data/local/tmp/types.jar > /dev/null
s 'chown -R system:system /data/system/displayconfig; restorecon -R /data/system/displayconfig; setprop sys.boot_completed 0; stop; sleep 1; start'
until [ "$(s getprop sys.boot_completed)" = 1 ]; do sleep 2; done
sleep 12
types 2 3 4
s 'cmd window user-rotation lock 0; settings put system screen_off_timeout 1800000; settings put system screen_brightness_mode 0
  settings put system screen_brightness 52; cmd connectivity airplane-mode enable'

adb logcat -c || true
adb uninstall $app > /dev/null || true
adb install "$apk"
[ "$original" = - ] || give "$original" zeldadoi.zip
mkdir "$out/savedata"; unasked "$out/savedata"; printf '[Display]\r\nHDR="1"\r\n' >> "$out/savedata/options.ini"; give "$out/savedata" savedata
start
for i in $(seq 120); do ! s "grep -q 'now drawn' $files/log.txt" 2> /dev/null || break; sleep 1; done
sleep 10
expect 'four times white in a room' "$bright"; shot 1-start; process=$(s pidof $app)
s settings put system screen_brightness 255; expect 'twice white at full brightness' '^HDR: (1\.9|2).* times white now'
s settings put system screen_brightness 52; expect 'four times again' "$bright"
# It takes a moment until the system believes that nothing charges it, and before that it refuses to save.
s 'cmd battery unplug; cmd battery set level 40
  for i in $(seq 30); do cmd power set-mode 1; [ "$(settings get global low_power)" != 1 ] || break; sleep 1; done'
expect 'nothing above white while the phone saves its battery' '^HDR: 1 times .* battery saver on'
s 'cmd power set-mode 0; cmd battery reset'; expect 'and afterwards as before' "$bright"
film START; expect 'nothing above white in a film' '^HDR: 1 times .* or in a film'
film STOP; expect 'and afterwards as before' "$bright"
for i in $(seq 60); do  # until the system has written it. On a busy PC its recorder sometimes gives up, which says nothing about the game.
  film=$(s 'ls /data/media/0/Movies/*.mp4' 2> /dev/null | tail -n 1); [ -z "$film" ] || break; sleep 1
done
[ -n "$film" ] && adb pull "$film" "$out/film.mp4" > /dev/null || echo 'The system has left no film to look at.'
s settings put global overlay_display_devices 1280x720/213
expect 'nothing above white on two displays' '^HDR: 1 times .* on another screen'; shot 2-two-displays
s settings delete global overlay_display_devices; expect 'and afterwards as before' "$bright"
s input keyevent KEYCODE_HOME; expect 'another app' '^The app is in the background'
start; expect 'and back' '^The display shows HDR'; expect 'as bright as before' "$bright"; shot 3-back
hold turned; sleep 6; shot 4-turned  # Nothing else changes with that, so the log is silent.
hold upright; expect 'upright' '^HDR: (3\.9|4).* turned by 0'; shot 5-upright
hold across; expect 'across' '^HDR: (3\.9|4).* turned by 90'
types; expect 'a display without HDR' '^The display shows no HDR any more'; sleep 2; shot 6-without
types 2 3 4; expect 'and with it' "$bright"
[ "$(s pidof $app)" = "$process" ] || { echo 'BAD  The game has ended.'; mistakes=$((mistakes + 1)); }
s cat $files/log.txt > "$out/log.txt"
adb logcat -d -s AndroidRuntime:E DEBUG | tail -n +2 | tee "$out/crashes.txt"
s "am force-stop $app; rm $files/log.txt"; known=0
start; expect 'a new start' '^HDR begins'
s "kill -SEGV \$(pidof $app)"; while s pidof $app > /dev/null; do sleep 1; done; known=0
start; expect 'without HDR after one that broke off there' '^It ended in its first pictures with HDR'; sleep 10; shot 7-after-it
exit $((mistakes > 0))
