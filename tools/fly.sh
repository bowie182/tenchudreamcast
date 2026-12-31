#!/bin/bash
# Runs a program in Flycast on its own X server, without a window on the desktop, and
# saves pictures. ~/.config/flycast is not touched.
# usage: fly.sh <program.elf or .cdi> <output prefix> <second>...    (host seconds, ascending)
#   <second>:<key> presses that key then, instead of taking a picture
#   in place of a second, "/text/" waits until the program has printed that, after the last one, and
#   "/text/+2" 2 s more; the picture is then called as its number in the list
#   in place of a second, "+2" is 2 s after the last one
#   LIMIT=110: host seconds for it all
#   HOLD=0.2: seconds that each key is pressed, more if the machine is busy
#   KEYS="Right Up": keys held after the first picture (arrows = D-pad, Return = Start)
set -u
cd "$(dirname "$0")/.."
OUT=$PWD/build/flycast; ELF=$(realpath "$1"); PREFIX=$(realpath -m "$2"); shift 2
FLYCAST=${FLYCAST:-/opt/toolchains/dc/flycast/flycast.AppImage}
mkdir -p "$OUT" "$(dirname "$PREFIX")"
export DISPLAY=:${FLY_DISPLAY:-87} LIBGL_ALWAYS_SOFTWARE=1 LIBGL_DRI3_DISABLE=1
export XDG_CONFIG_HOME=$OUT/cfg XDG_DATA_HOME=$OUT/data
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME"
unset LD_PRELOAD
Xvfb "$DISPLAY" -screen 0 680x520x24 >/dev/null 2>&1 & XVFB=$!
sleep 1
openbox >/dev/null 2>&1 & WM=$!
C=config:Debug.SerialConsoleEnabled=yes,input:device2=9,input:device3=9
C=$C,input:maple_sdl_keyboard=0,config:rend.vsync=no,config:rend.Resolution=480
timeout -k 5 ${LIMIT:-110} stdbuf -oL "$FLYCAST" -config "$C" "$ELF" >"$PREFIX.log" 2>&1 & FLY=$!
trap 'kill $FLY $WM $XVFB 2>/dev/null; wait 2>/dev/null' EXIT
n=0 seen=0
for step; do
  n=$((n + 1)) at=${step%%:*}
  if [ "${at:0:1}" = / ]; then
    text=${at#/} text=${text%/*} more=${at##*/}
    until line=$(tail -n +$((seen + 1)) "$PREFIX.log" | grep -anm1 -- "$text"); do
      kill -0 $FLY 2>/dev/null || { echo "Flycast exited before: $text"; exit 1; }; sleep 0.3; done
    seen=$((seen + ${line%%:*})); sleep "${more:-0}"; name=$n
  elif [ "${at:0:1}" = + ]; then
    kill -0 $FLY 2>/dev/null || { echo "Flycast exited"; exit 1; }
    sleep "${at#+}"; name=$n
  else
    while [ $SECONDS -lt "$at" ]; do kill -0 $FLY 2>/dev/null || { echo "Flycast exited"; exit 1; }; sleep 0.3; done
    name=$at
  fi
  if [ "$step" != "$at" ]; then
    xdotool search --onlyvisible --name Flycast windowfocus >/dev/null 2>&1
    xdotool keydown "${step#*:}"; sleep "${HOLD:-0.2}"; xdotool keyup "${step#*:}"
    continue
  fi
  xwd -root -silent | ffmpeg -loglevel error -y -f xwd_pipe -i - "$PREFIX-$name.png"
  if [ -n "${KEYS:-}" ]; then
    xdotool search --onlyvisible --name Flycast windowfocus >/dev/null 2>&1
    for key in $KEYS; do xdotool keydown "$key"; done; KEYS=
  fi
done
