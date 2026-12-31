#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
g++ -O3 -std=c++17 -shared -fPIC mesher.cpp -o libblockmesher.so
g++ -O3 -std=c++17 -shared -fPIC terrain.cpp -o libblockterrain.so
g++ -O3 -std=c++17 terrain_probe.cpp terrain.cpp -o terrain_probe
~/.kingpin-buildenv/bin/python3 atlas.py

# Standalone pixel-art editors (C++/SDL2/libpng)
g++ -O2 -std=c++17 banana_editor.cpp -o banana_editor $(pkg-config --cflags --libs sdl2) -lpng
g++ -O2 -std=c++17 pixel_editor.cpp -o pixel_editor $(pkg-config --cflags --libs sdl2) -lpng

# Standalone C++ BlockProject app
g++ -O3 -std=c++17 native_app.cpp world.cpp atlas.cpp ground_backend.cpp biomes.cpp hand.cpp trees.cpp blocks.cpp plants.cpp workbench.cpp chest.cpp settlements.cpp map.cpp farming.cpp npc.cpp weapons.cpp delivery.cpp horse.cpp pigeon.cpp ship.cpp stones.cpp -o blockproject_native $(pkg-config --cflags --libs sdl2)

~/.kingpin-buildenv/bin/python3 - <<'PY'
import pygame
pygame.init()
im=pygame.image.load("atlas.png")
pygame.image.save(im,"atlas.bmp")
for i in range(5):
    im=pygame.image.load(f"atlas_{i}.png")
    pygame.image.save(im,f"atlas_{i}.bmp")
PY
