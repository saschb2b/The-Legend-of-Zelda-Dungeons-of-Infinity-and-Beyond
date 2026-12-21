#!/bin/bash
# Keep the release and the unsigned CI test on the same Android toolchain.
set -euo pipefail
version=28.2.13676358
if [[ -f "$ANDROID_HOME/ndk/$version/build/cmake/android.toolchain.cmake" ]]; then
    echo "ANDROID_NDK_HOME=$ANDROID_HOME/ndk/$version" >> "$GITHUB_ENV"
else
    cd "$RUNNER_TEMP"
    curl --fail --location --retry 3 --silent --show-error \
        https://dl.google.com/android/repository/android-ndk-r28c-linux.zip -o ndk.zip
    echo 'dfb20d396df28ca02a8c708314b814a4d961dc9074f9a161932746f815aa552f  ndk.zip' | sha256sum -c -
    unzip -q ndk.zip
    echo "ANDROID_NDK_HOME=$RUNNER_TEMP/android-ndk-r28c" >> "$GITHUB_ENV"
fi
