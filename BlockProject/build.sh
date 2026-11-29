#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
g++ -O3 -std=c++17 -shared -fPIC mesher.cpp -o libblockmesher.so
~/.kingpin-buildenv/bin/python3 atlas.py
