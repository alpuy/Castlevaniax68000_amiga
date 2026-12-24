#!/bin/sh
# fases.sh tics fase...: fase.py de cuatro en cuatro
n=$1; shift; cd "$(dirname "$0")/.."
printf '%s\n' "$@" | xargs -P4 -I{} sh -c "timeout 300 python3 test/fase.py {} $n 2>&1 | grep -v 'retro_vfs\|^FILES\|^READ\|^IOCS' > build/f{}.txt"
for s in "$@"; do cat build/f$s.txt; done
