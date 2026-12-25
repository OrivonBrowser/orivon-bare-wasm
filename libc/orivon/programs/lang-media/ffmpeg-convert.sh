#!/bin/bash
# ffmpeg-convert.sh <command that runs ffmpeg and ffprobe, or empty> <folder of the two programs> <work folder>
# Makes a clip, converts it through the codecs a user meets, cuts, scales and reads it back, and prints what ffprobe finds.
run=$1 bin=$2 out=$3; mkdir -p "$out"; cd "$out" || exit 1; rm -f ./*
ff () { $run "$bin/ffmpeg" -cpuflags 0 -hide_banner -nostdin -loglevel error -y "$@" || echo "ffmpeg FAILED $? : $*"; }
probe () { echo "== $1"; $run "$bin/ffprobe" -v error -show_entries stream=codec_name,width,height,sample_rate,channels:format=format_name -of compact "$1"; }
ff -f lavfi -i testsrc=size=320x240:rate=25 -f lavfi -i sine=frequency=440:sample_rate=44100 -t 3 -c:v mpeg4 -c:a aac in.mp4; probe in.mp4
ff -i in.mp4 -vf scale=160:120 -c:v mpeg2video -c:a mp2 out.mpg; probe out.mpg
ff -i in.mp4 -c:v ffv1 -c:a flac -threads 4 -fflags +bitexact out.mkv; probe out.mkv
ff -i in.mp4 -vn -c:a pcm_s16le out.wav; probe out.wav
ff -ss 1 -t 1 -i in.mp4 -c copy cut.mov; probe cut.mov
ff -i in.mp4 -frames:v 5 -f image2 frame%02d.ppm; ls frame*.ppm | wc -l
ff -framerate 25 -i frame%02d.ppm -c:v gif anim.gif; probe anim.gif
# Through pipes, as a program that feeds ffmpeg does.
$run "$bin/ffmpeg" -cpuflags 0 -hide_banner -nostdin -loglevel error -i out.wav -f flac pipe:1 | $run "$bin/ffmpeg" -cpuflags 0 -hide_banner -loglevel error -y -i pipe:0 -f s16le piped.pcm; cmp <(tail -c +45 out.wav) piped.pcm > /dev/null 2>&1; echo "piped bytes $(stat -c %s piped.pcm)"
ff -i in.mp4 -map 0:v -f framemd5 frames.md5; grep -vc '^#' frames.md5
# Without processor extensions (-cpuflags 0) the same FFmpeg should give the same bytes wherever it runs.
md5sum out.wav out.mkv out.mpg frame01.ppm frames.md5
