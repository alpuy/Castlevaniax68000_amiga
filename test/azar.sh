#!/bin/sh
# azar.sh segundos fase...: cuatro a la vez
n=$1; shift; cd "$(dirname "$0")/.."; printf '%s\n' "$@" | xargs -P4 -I{} python3 test/azar.py $n {}
