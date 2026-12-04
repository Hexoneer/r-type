#!/bin/sh
# Small versions of the original images (kept in assets/originals/, which the game does not load), made once
# (needs ffmpeg). The originals are not touched:
#   monster.png (1340x2400) -> sprites/monster_small.png : cropped to the drawing, 128 px wide
#   player.png  (a 400x400 photo) -> player_round.png : 128x128, cut in a disc
# Run from the folder of the game: sh tools/make_assets.sh
set -e
cd "$(dirname "$0")/../assets"
ffmpeg -y -v error -i originals/monster.png -vf "crop=1236:1575:48:416,scale=128:-1:flags=lanczos" sprites/monster_small.png
ffmpeg -y -v error -i originals/player.png \
    -vf "scale=128:128:flags=lanczos,format=rgba,geq=r='r(X,Y)':g='g(X,Y)':b='b(X,Y)':a='if(lte(hypot(X-63.5,Y-63.5),64),255,0)'" \
    sprites/player_round.png
# The growl of the monsters was very quiet (mean -36 dB): louder copy for the game (original in originals/).
ffmpeg -y -v error -i originals/monster.mp3 -af "loudnorm=I=-14:TP=-1.0:LRA=7" -ar 48000 -b:a 192k sfx/monster.mp3
