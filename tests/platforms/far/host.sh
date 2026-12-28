#!/bin/sh
# host.sh PACKAGE prints the invitation, then writes host.txt in this directory.
set -eu
[ "$#" = 1 ] || { echo 'Expected one package' >&2; exit 1; }
FAR_INVITE=1 exec sh "$(dirname "$0")/guest.sh" "$1"
