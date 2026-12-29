#!/bin/sh
# original.sh FILE: loads PortMaster's zeldadoi.port out of its release, for tests in Chrome on a machine that shares its address with others, as those of
# GitHub do. The page reads it from raw.githubusercontent.com, because no website may read a release, and that server counts how often an address asks.
# A release can refuse such a machine as well, for minutes (403). Then the two halves that the page reads are the second way.
set -e
files=$(mktemp -d)
trap 'rm -rf "$files"' EXIT
load() { curl -fsSL --retry 5 --retry-all-errors -o "$files/$1" "$2"; }
from=PortsMaster-MV/PortMaster-MV-New
if load zip https://github.com/$from/releases/download/2024-12-03_1532/zeldadoi.zip; then
  echo "cf13009f3f8f5578a17ca4a45de051ea1315280037f01434c187ebc9d9e91353  $files/zip" | sha256sum -c - > /dev/null
  unzip -p "$files/zip" zeldadoi/zeldadoi.port > "$1"
else
  for half in 001 002; do load $half https://raw.githubusercontent.com/$from/1ad33356c0f94a7949a4ad46eb670d3387e7078c/ports/zeldadoi/zeldadoi/zeldadoi.port.part.$half; done
  cat "$files/001" "$files/002" > "$1"
fi
echo "df37214a5b1dd7e91050a4df686103ade56b53c935792ada0f96766c4413cade  $1" | sha256sum -c -
