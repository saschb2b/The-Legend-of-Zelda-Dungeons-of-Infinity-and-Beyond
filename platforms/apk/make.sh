#!/bin/sh
# Puts the app together out of what platforms/build.py leaves in /out: lib/ABI/*.so, assets/ and res/. It runs in the image of
# platforms/docker/android.Dockerfile. Nobody has signed the result yet, /out/app.apk.
#
#   make.sh VERSION CODE
set -e
cd /out
here=/source/platforms/apk
android=/opt/sdk/android.jar
PATH="/opt/sdk/tools:$PATH"
rm -rf classes java ./*.apk assets/recompa.json
mkdir classes
cp -r /opt/sdl2/arm64-v8a/java java
cp /source/engine/android/*.java java
cp $here/recompa.json assets
aapt2 compile --dir $here/res -o res.zip
aapt2 compile --dir res -o languages.zip
aapt2 link res.zip languages.zip --version-name $1 --version-code $2 --manifest $here/AndroidManifest.xml -I $android -A assets -0 pack -o whole.apk
javac --release 8 -nowarn -Xlint:-options -encoding UTF-8 -cp $android -d classes $(find java -name '*.java')
d8 --release --lib $android --min-api 24 --output . $(find classes -name '*.class')
touch -d 2026-01-01T00:00:00Z classes.dex lib/*/*.so
TZ=UTC zip -q -X -9 whole.apk classes.dex lib/*/*.so
zipalign -P 16 -f 4 whole.apk app.apk
