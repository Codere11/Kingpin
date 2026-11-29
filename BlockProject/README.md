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
