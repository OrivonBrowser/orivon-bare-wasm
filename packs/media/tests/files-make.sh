#!/bin/bash
# files-make.sh <folder>: the real files tests/files.sh decodes. Needs an ffmpeg with libx264, libwebp, libvpx and libopus, and Python with Pillow,
# to make them; none of either is linked into anything. The HEIC, AVIF, SVG and EXIF files are the ones bare-media's repository holds
# (MEDIA_FIXTURES names its test/fixtures).
set -eu
D=$1; mkdir -p "$D"; F=${MEDIA_FIXTURES:?names bare-media test/fixtures}
ff() { ffmpeg -hide_banner -loglevel error -y "$@"; }
ff -f lavfi -i testsrc2=size=4000x3000 -frames:v 1 -q:v 3 "$D/big.jpg"
ff -f lavfi -i "testsrc2=size=1024x768,format=rgba,geq=r='r(X,Y)':g='g(X,Y)':b='b(X,Y)':a='255*X/W'" -frames:v 1 "$D/alpha.png"
ff -i "$D/alpha.png" -c:v libwebp -lossless 1 "$D/alpha.webp"
ff -f lavfi -i testsrc2=size=320x240:rate=10 -t 2 "$D/anim.gif"
ff -f lavfi -i testsrc2=size=320x240:rate=10 -t 2 -c:v libwebp_anim -loop 0 "$D/anim.webp"
python3 -c '
import sys
from PIL import Image, ImageDraw
pages=[]
for i in range(4):
    p=Image.new("RGBA",(800,600),(40*i,90,200-40*i,255)); ImageDraw.Draw(p).ellipse((50*i,50,300+50*i,400),fill=(255,200,0,200)); pages.append(p)
pages[0].save(sys.argv[1],save_all=True,append_images=pages[1:],compression="tiff_lzw")' "$D/multi.tiff"
ff -f lavfi -i testsrc2=size=1280x720:rate=30 -f lavfi -i sine=frequency=440:sample_rate=48000 -t 4 -c:v libx264 -pix_fmt yuv420p -c:a aac -b:a 128k -shortest "$D/h264aac.mp4"
ff -f lavfi -i testsrc2=size=1280x720:rate=30 -f lavfi -i sine=frequency=440:sample_rate=48000 -t 4 -c:v libvpx-vp9 -b:v 1M -deadline realtime -cpu-used 5 -pix_fmt yuv420p -c:a libopus -shortest "$D/vp9opus.webm"
for f in sample.heic exif-orientation.heic sample.avif sample.svg exif.jpg; do cp "$F/$f" "$D/$f"; done
