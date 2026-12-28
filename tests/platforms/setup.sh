#!/bin/sh
# Installs the game in Wine with its Setup, replaces it with the Setup of a later version while it is open, and uninstalls it, as its player
# does. Leaves a picture of every window in OUT.
#
#   tests/platforms/setup.sh SETUP NEXT ORIGINAL OUT
#
# ORIGINAL is PortMaster's zeldadoi.zip. Needs Docker.
set -e
mkdir -p "$4"
out=$(realpath "$4")
docker build -q -t doi-beyond-try-setup - > /dev/null <<'END'
FROM debian:bookworm-slim
RUN dpkg --add-architecture i386 && apt-get update && apt-get install -y --no-install-recommends \
    wine wine64 wine32:i386 xvfb xdotool imagemagick procps libgl1-mesa-dri libgnutls30
END
exec docker run --rm --network none --cpus 3 --memory 4g -u "$(id -u):$(id -g)" -v "$(realpath "$1"):/setup.exe:ro" -v "$(realpath "$2"):/next.exe:ro" \
    -v "$(realpath "$3"):/original.zip:ro" -v "$out:/out" -e HOME=/tmp/home -e WINEDEBUG=-all -e DO_NOT_TRACK=1 \
    doi-beyond-try-setup nice bash -ec '
mkdir "$HOME"
cd "$HOME"
export DISPLAY=:9
Xvfb :9 -screen 0 1280x720x24 > /dev/null 2>&1 &
sleep 2
wine wineboot -i > /dev/null 2>&1
home=$(winepath -u "$(wine cmd /c "echo %USERPROFILE%" 2> /dev/null | tr -d "\r")")
name="Dungeons of Infinity and Beyond"
folder="$home/AppData/Local/Programs/$name" data="$home/AppData/Roaming/$name"
links=("$home/Desktop/$name.lnk" "$home/AppData/Roaming/Microsoft/Windows/Start Menu/Programs/$name.lnk")
entry="HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\$name"
picture() { import -window root "/out/$1.png"; }
mistakes=0
check() { # WHAT COMMAND…
  if "${@:2}" > /dev/null 2>&1; then echo "ok   $1"; else echo "BAD  $1"; mistakes=$((mistakes + 1)); picture "bad-$mistakes"; fi
}
soon() { # COMMAND… gets a minute until it is true
  for ((n = 0; n < 240; n++)); do "$@" > /dev/null 2>&1 && return; sleep 0.25; done
  return 1
}
not() { ! "$@"; }
plays() { pgrep -f "$name.exe"; }
version() { wine reg query "$entry" /v DisplayVersion 2> /dev/null | tr -d "\r" | sed -n "s/.*REG_SZ *//p"; }
now() { [ "$(version)" = "$1" ]; }
click() { xdotool mousemove "$@" click 1; }
close_game() { # with a click beside the window that waits, again and again while the game is still loading
  for ((n = 0; n < 200; n++)); do
    plays > /dev/null || return 0
    [ $((n % 20)) != 0 ] || xdotool mousemove 100 600 click 1 sleep 0.5 key alt+F4
    sleep 0.2
  done
}
all_there() { ls "$folder/$name.exe" "$folder/LICENSE.txt" "$folder/Uninstall.exe" "${links[@]}"; }
asks() { import -window root -crop 1x1+800+334 txt:- | grep -qi "#FFFFFF"; } # an empty line of the terms. Everything else in this window is grey there
agree() { # PICTURE A Setup with online play first shows its terms
  for ((n = 0; n < 16; n++)); do
    if asks; then picture "$1"; echo "     The terms are there"; xdotool key alt+a; sleep 1; return; fi
    sleep 0.25
  done
}
nothing_there() { ! ls -d "$folder" "${links[@]}" 2> /dev/null && ! wine reg query "$entry" 2> /dev/null; }

mkdir -p "$data/savedata"
touch "$data/savedata/of the player"
cp /original.zip "$data/zeldadoi.zip"
wine /setup.exe > /dev/null 2>&1 &
sleep 1.5; picture 1-setup
agree 1-terms
check "Setup starts the game, and it finds the original" soon test -f "$data/zeldadoi.port"
sleep 10; picture 2-game
check "The program, its uninstaller and both links are there" all_there
wine reg query "$entry" 2> /dev/null | tr -d "\r" | sed -n "s/^ \+//p"
first=$(version)

echo "The later Setup, while the game is open"
rm "${links[0]}"
code=0; wine /next.exe /S > /dev/null 2>&1 || code=$?
check "Unseen it gives up after a minute" [ $code = 2 ]
check "Nothing has changed" now "$first"
wine /next.exe > /dev/null 2>&1 & setup=$!
agree 3-terms
sleep 3; picture 3-waits
click 872 527
check "Cancel ends it" soon not kill -0 $setup
check "The game is still open" plays
wine /next.exe > /dev/null 2>&1 &
agree 3-terms
sleep 3
close_game
check "It goes on when the game is closed" soon not now "$first"
check "It starts the new one" soon plays
sleep 15; picture 4-next
check "The link that the player has deleted stays away" [ ! -e "${links[0]}" ]
check "The one in the start menu is there" [ -e "${links[1]}" ]
if wine reg query "$entry" /v Terms > /dev/null 2>&1; then
  check "The library of Epic is there with its terms" ls "$folder/EOSSDK-Win64-Shipping.dll" "$folder/licenses/EULA.txt" "$folder/licenses/EOS/ThirdPartySoftwareNotice.txt"
  wine /next.exe > /dev/null 2>&1 & setup=$!
  sleep 4; picture 4-again
  check "Whoever has agreed is not asked again" not asks
  click 872 527
  check "And can still cancel" soon not kill -0 $setup
fi

echo "The uninstaller, while the game is open"
wine "$folder/Uninstall.exe" > /dev/null 2>&1 &
sleep 4; picture 5-question
click 643 388  # No
sleep 3; picture 6-waits
check "It waits" ls "$folder/$name.exe" "${links[1]}"
close_game
check "Nothing is left of the program" soon nothing_there
check "The saves and the original are still there" ls "$data/zeldadoi.port" "$data/savedata/of the player"
wine /setup.exe /S > /dev/null 2>&1
check "Unseen it installs everything again" all_there
check "And does not start the game" not plays
mkdir "$folder/savedata"
touch "$folder/savedata/beside the program" "$folder/log.txt" "$folder/zeldadoi.port"
wine "$folder/Uninstall.exe" > /dev/null 2>&1 &
sleep 4; click 541 388
check "Yes deletes the saves, too" soon not ls "$data"
check "And the program" soon nothing_there

echo "In a folder with other things"
mine="$home/mine"
mkdir -p "$mine/savedata"
others=("$mine/savedata/of another game" "$mine/log-of-mine.txt" "$mine/zeldadoi.backup" "$mine/data_x.cache")
touch "${others[@]}" "$mine/log.txt"
wine /next.exe /S "/D=$(winepath -w "$mine")" > /dev/null 2>&1
check "Setup takes the folder that it is given" ls "$mine/$name.exe" "$mine/Uninstall.exe"
wine "$mine/Uninstall.exe" > /dev/null 2>&1 &
sleep 4; click 541 388
sleep 4; picture 7-other-things
xdotool key Return
check "Yes deletes the program and its log" soon not ls "$mine/$name.exe" "$mine/log.txt"
sleep 2
check "Everything else is still there" ls "${others[@]}"
exit $((mistakes > 0))
' 2>&1
