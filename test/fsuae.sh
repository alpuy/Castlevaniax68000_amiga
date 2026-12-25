#!/bin/sh
# fsuae.sh carpeta segundos salida.png [opciones fs-uae]: arranca una A1200 con esa carpeta de disco duro y captura la pantalla
D=$(realpath "$1"); S=$2; O=$3; shift 3; T=$(mktemp -d); N=$((90+$$%400))
Xvfb :$N -screen 0 800x640x24 >/dev/null 2>&1 & X=$!; sleep 1
DISPLAY=:$N SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 HOME=$T fs-uae --amiga_model=A1200 --kickstart_file="$(realpath "$(dirname "$0")/../build/sys/kick40068.A1200")" --fast_memory=8192 --hard_drive_0="$D" --hard_drive_0_label=DH0 --window_width=752 --window_height=572 --automatic_input_grab=0 --base_dir=$T "$@" >$T/log 2>&1 & F=$!
sleep $S; DISPLAY=:$N import -window root "$O"; [ -n "$HOOK" ] && DISPLAY=:$N sh -c "$HOOK"
kill $F; sleep 1; kill $X; tail -${LOG:-0} $T/log; rm -rf $T
