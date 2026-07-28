#!/bin/bash

BASEDIR="$(cd "$(dirname "$0")" && pwd)"
cd "$BASEDIR"

if [ -z "$1" ] || [ -z "$2" ]; then
    echo "[ERROR] Missing arguments."
    echo "Usage: ./cstretch.sh <stretch_factor[float]> <ola|sola|pv> <filename.wav>"
    exit 1
fi

# Clean old executable
rm -f cstretch

# Compile
gcc -o cstretch \
    src/cstretch.c \
    src/fft.c \
    src/audio_utility.c \
    src/stretch_functions_offline.c \
    -Isrc/include \
    -Iinclude \
    -I/opt/homebrew/include \
    -L/opt/homebrew/lib \
    -lportaudio -lsndfile -lm

# Only run if compilation succeeded
if [ $? -eq 0 ]; then
    echo "------------------------------------------------------------"
    echo "[INFO] Build succeeded. Running program..."
    echo "------------------------------------------------------------"
    ./cstretch "$1" "$2" "$BASEDIR/audio_source/$3"
else
    echo "------------------------------------------------------------"
    echo "[ERROR] Build failed. Not running program."
fi