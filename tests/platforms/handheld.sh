#!/bin/sh
# Starts the package for handhelds as a device does: through its start script and PortMaster's control.txt, on an emulated 64-bit ARM
# processor. The libraries are those of Debian 11, older than on any device. The first start ends when the original is there. The second one
# goes into the first field and ends there. Leaves pictures of the screen and log.txt.
#
#   tests/platforms/handheld.sh PACKAGE ORIGINAL OUT [SIZE [SECONDS]]
#
# ORIGINAL is PortMaster's zeldadoi.zip, or - to load it from there. SIZE is that of the screen, 640x480 if it is not given. Needs Docker.
# The emulated processor also draws, so this says nothing about speed and takes a quarter of an hour, SECONDS at most.
set -e
package=$(realpath "$1") original=$2 size=${4:-640x480} seconds=${5:-1500}
mkdir -p "$3"
out=$(realpath "$3")
[ "$original" = - ] || cp "$original" "$out/zeldadoi.zip"
docker build -q -t doi-beyond-try-handheld - < "$(dirname "$0")/handheld.Dockerfile" > /dev/null
exec docker run --rm --cpus 3 --memory 4g -u "$(id -u):$(id -g)" -v "$package:/package.zip:ro" -v "$out:/out" -e HOME=/tmp -e SIZE="$size" \
    -e SECONDS_LEFT="$seconds" doi-beyond-try-handheld nice bash -ec '
mkdir -p /tmp/roms/ports /tmp/.local/share/PortMaster
cat > /tmp/.local/share/PortMaster/control.txt <<END
directory=tmp/roms
CFW_NAME=Emulator CFW_VERSION=1 DEVICE_NAME=qemu DEVICE_CPU=aarch64 DISPLAY_WIDTH=${SIZE%x*} DISPLAY_HEIGHT=${SIZE#*x}
GPTOKEYB=true
get_controls() { sdl_controllerconfig=; }
pm_platform_helper() { :; }
pm_finish() { echo finished; }
END
cd /tmp/roms/ports
unzip -q /package.zip
start=$(ls ./*.sh)
folder=$(dirname ./*/beyond.aarch64)
mv $folder/beyond.aarch64 $folder/program
cat > $folder/beyond.aarch64 <<END
#!/bin/sh
[ ! -f zeldadoi.port ] || set -- "\$@" --steps 145 --input 40:1:44,65:1:69,90:1:94
exec qemu-aarch64 ./program "\$@"
END
printf "[Display]\r\nHD2D=\"1\"\r\nHD2DQuality=\"1\"\r\n" > $folder/savedata/options.ini
[ ! -f /out/zeldadoi.zip ] || mv /out/zeldadoi.zip $folder
export DISPLAY=:9 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=3
Xvfb :9 -screen 0 ${SIZE}x24 > /dev/null 2>&1 &
sleep 2
openbox &  # without it the window has no focus, and the menus wait
bash "$start" &
until [ -f $folder/zeldadoi.port ]; do kill -0 $!; sleep 1; done
import -window root /out/first-start.png
kill -9 $(pidof qemu-aarch64)
wait $! || :
echo "the original is there after $SECONDS seconds"
bash "$start" &
for ((second = 0; second < SECONDS_LEFT; second += 20)); do
  sleep 20
  kill -0 $! 2> /dev/null || break
  import -window root "/out/after-$((second + 20)).png"
done
cp -r $folder/log.txt $folder/savedata /out
ls -l $folder > /out/files.txt
'
