#!/bin/sh
# Puts the app together out of what platforms/build.py leaves in /out: lib/ABI/*.so and assets/. It runs in the image of
# platforms/docker/android.Dockerfile. Nobody has signed the result yet, /out/app.apk.
#
#   make.sh VERSION CODE [trial]
#
# A trial has another name and lies beside the app itself. It measures how fast it is (--time), has a second icon that hands that on
# (trial/LogActivity.java), and adb may look into its folder.
set -e
cd /out
here=/source/platforms/apk
android=/opt/sdk/android.jar
PATH="/opt/sdk/tools:$PATH"
rm -rf classes java ./*.apk assets/recompa.json
mkdir classes
cp -r /opt/sdl2/arm64-v8a/java java
cp /source/engine/android/*.java $here/App.java java
cp $here/AndroidManifest.xml .
link="--version-name $1 --version-code $2"
aapt2 compile --dir $here/res -o res.zip
if [ "$3" = trial ]; then
  aapt2 compile --dir $here/trial/res -o trial.zip
  link="$link -R trial.zip --auto-add-overlay --rename-manifest-package io.github.saschb2b.beyond.trial --debug-mode"
  sed -i "/<\/application>/e cat $here/trial/application.xml" AndroidManifest.xml
  cp $here/trial/LogActivity.java java
else
  cp $here/recompa.json assets
fi
aapt2 link res.zip $link --manifest AndroidManifest.xml -I $android -A assets -0 pack -o whole.apk
javac --release 8 -nowarn -Xlint:-options -encoding UTF-8 -cp $android -d classes $(find java -name '*.java')
d8 --release --lib $android --min-api 24 --output . $(find classes -name '*.class')
touch -d 2026-01-01T00:00:00Z classes.dex lib/*/*.so
TZ=UTC zip -q -X -9 whole.apk classes.dex lib/*/*.so
zipalign -P 16 -f 4 whole.apk app.apk
