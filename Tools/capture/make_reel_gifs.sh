#!/bin/bash
# Rebuilds the reel GIFs (docs/reel) from Saved/Capture frames. Usage: make_reel_gifs.sh  (run from repo root)
# name:first_frame:width:fps
for spec in combo:1:420:10 charge:1:420:10 dodge:1:480:12 parry:1:480:12 block:1:480:12 move_parry:1:480:12 move_block:1:420:10 move_hurt:1:420:10 move_dodge:1:420:10 fight:1:420:10 devils:1:480:12 boss:1:420:10 phase2:45:420:10 doors:1:480:12 hub:1:480:12 school:10:420:10 roof:10:420:10 menu:1:480:12; do
  IFS=: read n s w f <<< "$spec"
  ffmpeg -y -loglevel error -framerate 30 -start_number $s -i "Saved/Capture/$n/f%05d.png" -vf "fps=$f,scale=$w:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=56[p];[b][p]paletteuse=dither=bayer:bayer_scale=5" "docs/reel/$n.gif"
done
du -sh docs/reel
