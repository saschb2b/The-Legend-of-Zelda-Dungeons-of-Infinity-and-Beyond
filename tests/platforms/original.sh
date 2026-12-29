#!/bin/sh
# original.sh FILE: loads PortMaster's zeldadoi.port out of its release, for tests in Chrome on a machine that shares its address with others, as those of
# GitHub do. The page reads it from raw.githubusercontent.com, because no website may read a release, and that server counts how often an address asks.
set -e
zip=$(mktemp)
trap 'rm -f "$zip"' EXIT
curl -fsSL --retry 5 --retry-all-errors -o "$zip" https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip
echo "cf13009f3f8f5578a17ca4a45de051ea1315280037f01434c187ebc9d9e91353  $zip" | sha256sum -c - > /dev/null
unzip -p "$zip" zeldadoi/zeldadoi.port > "$1"
echo "df37214a5b1dd7e91050a4df686103ade56b53c935792ada0f96766c4413cade  $1" | sha256sum -c -
