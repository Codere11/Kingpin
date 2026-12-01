#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
g++ -O3 -std=c++17 -shared -fPIC mesher.cpp -o libblockmesher.so
g++ -O3 -std=c++17 -shared -fPIC terrain.cpp -o libblockterrain.so
g++ -O3 -std=c++17 terrain_probe.cpp terrain.cpp -o terrain_probe
~/.kingpin-buildenv/bin/python3 atlas.py

# Standalone C++ BlockProject app
g++ -O3 -std=c++17 native_app.cpp world.cpp game_source.cpp atlas.cpp ground_backend.cpp biomes.cpp hand.cpp trees.cpp -o blockproject_native $(pkg-config --cflags --libs sdl2)

~/.kingpin-buildenv/bin/python3 - <<'PY'
import pygame
pygame.init()
im=pygame.image.load("atlas.png")
pygame.image.save(im,"atlas.bmp")
for i in range(5):
    im=pygame.image.load(f"atlas_{i}.png")
    pygame.image.save(im,f"atlas_{i}.bmp")
PY
