#!/bin/sh
# Builds the small audio files used by test_decoders_open.c (issue #222).
# Needs ffmpeg on PATH. Usage: sh src/tests/make_decoder_fixtures.sh [dir]
set -eu

dir="${1:-/tmp/vi-patch-decoder-fixtures}"
mkdir -p "$dir"

tone() { printf 'sine=frequency=440:sample_rate=%s:duration=2' "$1"; }

ffmpeg -hide_banner -loglevel error -y -f lavfi -i "$(tone 44100)" -ac 2 \
    -c:a libmp3lame -b:a 128k "$dir/tone-44100-stereo.mp3"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "$(tone 22050)" -ac 1 \
    -c:a libmp3lame -b:a 96k "$dir/tone-22050-mono.mp3"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "$(tone 48000)" -ac 2 \
    -c:a vorbis -strict -2 -q:a 5 "$dir/tone-48000-stereo.ogg"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "$(tone 48000)" -ac 2 \
    -c:a libopus -b:a 96k "$dir/tone-opus.ogg"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "$(tone 44100)" -ac 2 \
    -c:a aac -b:a 128k -f mp4 "$dir/tone-aac-renamed.mp3"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "$(tone 44100)" -ac 2 \
    -c:a aac -b:a 128k -f adts "$dir/tone-adts-renamed.mp3"

echo "$dir"
