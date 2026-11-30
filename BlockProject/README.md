# BlockProject

Standalone prototype for the SettleWest block-ground renderer.

It is deliberately separate from the game:

- 32 px block grid
- native C++ top-face mesher
- GPU mesh buffer
- real ground textures borrowed from SettleWest
- fly camera

Run:

    cd BlockProject
    ./build.sh
    ~/.kingpin-buildenv/bin/python3 main.py

`build.sh` compiles `libblockmesher.so` and builds `atlas.png` from the main
game's `world.GroundRenderer` chunks.

Current prototype scope: flat top faces, one chunk, no greedy merging yet.
Next steps are exposed-face meshing, greedy merging, chunk cache, chunk
culling, and fog/render distance.

## Native terrain authority

`terrain.cpp` owns the fBm coastline, ocean/land rule, beach width and biome
material classification in C++.  `libblockterrain.so` exposes it through
`terrain.hpp`.  Python is no longer the authority for coastline shape.

## Standalone C++ app

`blockproject_native` is a C++-only first-person shell using `terrain.cpp` for
the coast/biome materials.  Controls: WASD, mouse look, click to capture,
Space jump, Ctrl crouch, F1 release mouse, Esc quit.

## Single world authority

`world.cpp` is the only owner of coastline, climate, biome weights/colors and
material ids. `game_source.cpp` only queries it, `atlas.cpp` only owns textures,
and `ground_backend.cpp` only draws it.
