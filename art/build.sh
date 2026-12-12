#!/bin/sh
# Redraw the page art into web/art. Needs g++, python3 and ImageMagick.
set -e
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
g++ -O3 -ffast-math -fopenmp render.cpp -o "$tmp/render"
"$tmp/render" "$tmp"
python3 -B icons.py "$tmp"
for f in "$tmp"/*.pam; do magick "$f" -strip "PNG8:../web/art/$(basename "$f" .pam).png"; done
for n in icons icon; do magick -background none "$tmp/$n.svg" -strip "../web/art/$n.png"; done
