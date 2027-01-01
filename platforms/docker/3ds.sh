#!/bin/sh
# Host tools for the HOME Menu banner and installable application. The game builds offline.
set -eu
cd /tmp
git clone -q --depth 1 --branch makerom-v0.19.0 https://github.com/3DSGuy/Project_CTR
test "$(git -C Project_CTR rev-parse HEAD)" = e8f5f529c54ff9b22a2491a480ffa69206bf7b19
# In 0.19.0 the tool's own VER_MINOR shadows the title field of the same name.
# Give the two tool version constants distinct names so -ver 3121 stays 3.3.1.
sed -i -E 's/^#define (VER_MAJOR|VER_MINOR)\b/#define TOOL_\1/' Project_CTR/makerom/src/version.h
sed -i 's/APP_NAME, VER_MAJOR, VER_MINOR,/APP_NAME, TOOL_VER_MAJOR, TOOL_VER_MINOR,/' Project_CTR/makerom/src/user_settings.c
make -C Project_CTR/makerom -j2 deps
make -C Project_CTR/makerom -j2
install -m 755 Project_CTR/makerom/bin/makerom /usr/local/bin/
git clone -q --depth 1 --branch 1.2.0 https://github.com/diasurgical/bannertool
test "$(git -C bannertool rev-parse HEAD)" = 16d8c5a0ce02a5e06e64ab42275132fca57c04a2
git -C bannertool submodule update --init --recursive --depth 1
make -C bannertool -j2
install -m 755 bannertool/output/linux-x86_64/bannertool /usr/local/bin/
rm -rf Project_CTR bannertool
