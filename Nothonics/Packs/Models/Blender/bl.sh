#!/bin/bash
# Runs a Blender script without a window, a few at a time so that the computer stays usable: bl.sh script.py [arguments]
# BLENDER: the program. SLOTS: how many may run at once. THREADS: of each.
# Waiting starts almost no programs (tests and reads are the shell's own): many waiting jobs must not slow the working ones.
B="${BLENDER:-/c/Program Files/Blender Foundation/Blender 5.3/blender.exe}"; L=/tmp/nt-blender; mkdir -p "$L"; export THREADS="${THREADS:-3}"
free() { rm -f "/tmp/nt-blender/${1:?}/pid"; rmdir "/tmp/nt-blender/${1:?}" 2>/dev/null; }
while :; do for ((i = 1; i <= ${SLOTS:-2}; i++)); do
    if [ ! -d "$L/$i" ] && mkdir "$L/$i" 2>/dev/null; then echo $$ > "$L/$i/pid"; trap 'free $i' EXIT; S="$1"; shift
        nice -n 10 "$B" -b --factory-startup --python-exit-code 1 --python "$S" -- "$@" 2>&1 | grep -vE "^Blender [0-9]|^$|DeprecationWarning|Blender quit|^Fra:|^Saved:|^ *Time:|INFO|Saved: |^[0-9:. ]+\| *(render|gltf|bake)"
        exit "${PIPESTATUS[0]}"
    fi
    p=; { read -r p < "$L/$i/pid"; } 2>/dev/null; [ -n "$p" ] && ! kill -0 "$p" 2>/dev/null && free "$i" # left behind
done; sleep 3; done
