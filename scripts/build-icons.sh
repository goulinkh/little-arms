#!/bin/sh
# Build the Rex Community icons in packaging/icons from Rex's own app icon.
#
# The artwork is Rexie, Rex's default icon, taken from its App Store listing.
# To set this client apart, the colourful tile is turned near-black and the
# original rainbow only shows as a halo behind Rexie and a thin rim around the
# tile. Rexie's head, eye and mouth keep their colours.
#
#   sh scripts/build-icons.sh            # download the artwork, then build
#   sh scripts/build-icons.sh FILE.png   # build from a 1024 px copy you have
#
# Needs ImageMagick 7 (magick), plus curl and python3 to download.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
out="$root/packaging/icons"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"

if [ $# -ge 1 ]; then
    cp "$1" src.png
else
    # Rex's App Store id. The lookup gives a 512 px URL; the store serves any size.
    url=$(curl -fsSL "https://itunes.apple.com/lookup?id=6813649254" |
        python3 -c 'import json, sys; print(json.load(sys.stdin)["results"][0]["artworkUrl512"])')
    curl -fsSL -o src.png "$(echo "$url" | sed -E 's#/[0-9]+x[0-9]+[a-z]*\.(png|jpg)$#/1024x1024bb.png#')"
fi

# The store image is a full square (iOS rounds it itself). Give it a rounded
# tile with GNOME's margins: 448 of 512 px, corner radius 100.
magick -size 1024x1024 xc:none -fill white -draw "roundrectangle 64,64 959,959 200,200" tile.png
magick \( src.png -resize 896x896 -gravity center -background none -extent 1024x1024 \) tile.png \
    -alpha off -compose CopyOpacity -composite base.png
magick base.png -alpha extract alpha.png

# Masks. The tile is vivid (saturation above ~55%) and the glassy head pale
# (below ~40%), so saturation picks out the tile without a hard edge. The eye
# and mouth are the only dark parts. The head's silhouette is the pale area
# away from the tile's pale rim, with the eye and mouth filled in.
magick base.png -alpha off -colorspace HSB -channel G -separate +channel -level 38%,58% -blur 0x2 tile-mask.png
magick base.png -alpha off -colorspace HSB -channel B -separate +channel -threshold 72% -negate \
    -morphology Close Disk:4 -morphology Dilate Disk:3 -blur 0x1.5 face-mask.png
magick -size 1024x1024 xc:black -fill white -draw "roundrectangle 110,110 913,913 160,160" inner.png
magick base.png -alpha off -colorspace HSB -channel G -separate +channel -threshold 46% -negate \
    inner.png -compose Multiply -composite -morphology Open Disk:4 pale.png
magick pale.png -morphology Close Disk:10 -negate -fill black -draw "color 0,0 floodfill" holes.png
magick pale.png -morphology Close Disk:10 holes.png -compose Lighten -composite head.png
magick head.png -morphology Dilate Disk:30 -blur 0x45 -level 0,85% halo.png
magick -size 1024x1024 xc:white -fill black -draw "roundrectangle 92,92 931,931 172,172" -alpha off -blur 0x10 \
    \( alpha.png -alpha off \) -compose Multiply -composite -alpha off rim.png
magick halo.png rim.png -alpha off -compose Lighten -composite accents.png

# Near-black tile, then the original back through the halo, the rim and the face.
magick base.png -alpha off -colorspace gray -colorspace sRGB -modulate 25 dark.png
magick base.png dark.png tile-mask.png -composite black.png
magick black.png base.png accents.png -composite base.png face-mask.png -composite \
    alpha.png -compose CopyOpacity -composite icon.png

magick icon.png -resize 512x512 -strip "$out/rex-community.png"
for size in 16 24 32 48 64 128 256; do
    magick icon.png -resize "${size}x${size}" -strip "$out/rex-community-$size.png"
done
chmod 644 "$out"/rex-community*.png
echo "Wrote $out/rex-community.png and sizes 16 to 256"
