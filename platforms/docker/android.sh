#!/bin/sh
# Brings Google's compiler for Android into /opt/ndk and, into /opt/sdk, the platform and the tools that make an app.
set -e
cd /tmp
get() { # FILE SHA256
  curl -fsSL -o "$1" "https://dl.google.com/android/repository/$1"
  echo "$2  $1" | sha256sum -c -
}
get android-ndk-r28c-linux.zip dfb20d396df28ca02a8c708314b814a4d961dc9074f9a161932746f815aa552f
get platform-36_r02.zip 37607369a28c5b640b3a7998868d45898ebcb777565a0e85f9acf36f29631d2e
get build-tools_r36_linux.zip 5d9ac77fb6ff43d9da518a337b4fcf8f9097113df531d99ccefe80ef7ce8250b
ndk=android-ndk-r28c
unzip -q android-ndk-r28c-linux.zip "$ndk/build/*" "$ndk/meta/*" "$ndk/source.properties" "$ndk/NOTICE*" "$ndk/toolchains/*" "$ndk/sources/android/cpufeatures/*"
unzip -q platform-36_r02.zip "android-36/android.jar"
unzip -q build-tools_r36_linux.zip
mv "$ndk" /opt/ndk
mkdir /opt/sdk
mv android-36/android.jar /opt/sdk
mv android-16 /opt/sdk/tools
rm -r android-36 ./*.zip
# Libraries for processors that the app is not made for.
cd /opt/ndk/toolchains/llvm/prebuilt/linux-x86_64
rm -r sysroot/usr/lib/arm-linux-androideabi sysroot/usr/lib/i686-linux-android sysroot/usr/lib/riscv64-linux-android
