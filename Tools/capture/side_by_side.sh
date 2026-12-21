#!/bin/bash
# usage: side_by_side.sh out.mp4 slow "label1" a.mp4 "label2" b.mp4 ["label3" c.mp4]
# Puts the clips next to each other in slow motion (slow = 3 means 3x slower) with a label on each.
out="$1"; slow="$2"; shift 2
inputs=(); filt=""; n=0; labels=()
while [ $# -gt 0 ]; do labels+=("$1"); inputs+=(-i "$2"); shift 2; done
cnt=${#labels[@]}; w=$((1920 / cnt)); h=$((w * 9 / 16))
for i in $(seq 0 $((cnt-1))); do
  filt+="[$i:v]setpts=${slow}*PTS,scale=${w}:${h},drawtext=fontfile='C\\:/Windows/Fonts/arialbd.ttf':text='${labels[$i]}':fontcolor=white:fontsize=34:box=1:boxcolor=black@0.6:boxborderw=8:x=14:y=14[v$i];"
done
stack=""; for i in $(seq 0 $((cnt-1))); do stack+="[v$i]"; done
filt+="${stack}hstack=inputs=${cnt}[o]"
ffmpeg -y -loglevel error "${inputs[@]}" -filter_complex "$filt" -map "[o]" -r 30 -c:v libx264 -crf 22 -pix_fmt yuv420p "$out"
