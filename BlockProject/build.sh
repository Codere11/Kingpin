#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
g++ -O3 -std=c++17 -shared -fPIC mesher.cpp -o libblockmesher.so
g++ -O3 -std=c++17 -shared -fPIC terrain.cpp -o libblockterrain.so
g++ -O3 -std=c++17 terrain_probe.cpp terrain.cpp -o terrain_probe
~/.kingpin-buildenv/bin/python3 atlas.py
