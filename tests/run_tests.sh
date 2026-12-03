#!/usr/bin/env bash
# Host tests (Linux/macOS/WSL). Needs a C++20 compiler, ffmpeg, and python3 with numpy.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir "$work/fixtures" "$work/run"
gen() { ffmpeg -loglevel error -f lavfi -i "sine=frequency=440:duration=$1" "${@:2}"; }
gen 0.2 -ac 2 -c:a libvorbis "$work/fixtures/stereo.ogg"
gen 7 -c:a libvorbis "$work/fixtures/long.ogg"
gen 0.2 -c:a libopus "$work/fixtures/opus.ogg"
gen 0.2 -ac 6 -c:a libvorbis "$work/fixtures/surround.ogg"
"${CXX:-g++}" -std=c++20 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Iinclude \
    src/core/*.cpp tests/test_core.cpp -o "$work/test_core"
"$work/test_core" sounds "$work/fixtures" "$work/run"
python3 tests/check_sounds.py
