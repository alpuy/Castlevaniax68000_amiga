#!/bin/sh
# verif.sh comprobaciones fase...: verif.py de cuatro en cuatro
n=$1; shift; cd "$(dirname "$0")/.."
printf '%s\n' "$@" | xargs -P4 -I{} sh -c "timeout 170 python3 test/verif.py {} $n ${SEM:-1} 2>&1 | tail -1 > build/w{}.txt"
for s in "$@"; do cat build/w$s.txt; done
