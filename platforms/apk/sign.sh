#!/bin/sh
# Signs the app for a release: sign.sh FOLDER, with the -unsigned.apk in it that platforms/build.py makes. ANDROID_KEYSTORE_BASE64 is the
# PKCS12 file with the key `beyond`, ANDROID_KEYSTORE_PASSWORD its password. Needs apksigner of Android's build tools.
set -eu
: "${ANDROID_KEYSTORE_BASE64:?is missing}" "${ANDROID_KEYSTORE_PASSWORD:?is missing}"
# What signed every version so far. Phones take an update with no other one, so an app with another key must never come out.
CERTIFICATE=d5034e6642940212ed20983ced76375bba506fb318b0fc98d343cefb00600909
cd "$1"
app=Dungeons-of-Infinity-and-Beyond-Android
key=$(mktemp)
trap 'rm -f "$key"' EXIT
printf %s "$ANDROID_KEYSTORE_BASE64" | base64 -d > "$key"
unset ANDROID_KEYSTORE_BASE64
rm -f $app.apk $app.apk.sha256
apksigner sign --ks "$key" --ks-key-alias beyond --ks-pass env:ANDROID_KEYSTORE_PASSWORD \
  --v4-signing-enabled false --out signed.apk $app-unsigned.apk
if ! apksigner verify --print-certs signed.apk | grep -q "certificate SHA-256 digest: $CERTIFICATE"; then
  rm signed.apk
  echo 'This is not the key of the versions before, so nobody could install this app over the one they have.' >&2
  exit 1
fi
mv signed.apk $app.apk
sha256sum $app.apk > $app.apk.sha256
rm $app-unsigned.apk
