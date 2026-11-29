#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
g++ -O2 -std=c++17 main.cpp -o settlenative $(pkg-config --cflags --libs sdl2 gl)
