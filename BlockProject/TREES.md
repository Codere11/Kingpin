# Native C++ Tree System

Goal: trees are generated, built and rendered in C++ from World/biome data.
Python is not allowed to construct tree geometry. Trees never spawn in ocean.

## Step 1 — tree data + biome placement

- [x] Single `TreeSystem` owner for tree descriptors
- [x] deterministic jittered tree lattice
- [x] biome species mapping
- [x] ocean/beach rejection through the shared `biomes.cpp` sampler
- [x] species-specific density
- [ ] screenshot validation in every biome

## Step 2 — native tree meshes and renderer

- [x] broadleaf mesh
- [x] conifer mesh
- [x] acacia mesh
- [x] jungle mesh
- [x] palm mesh
- [x] banana/cocoa palm fruit markers
- [x] cactus mesh
- [x] ironwood / blackwood meshes
- [x] depth-sorted native draw
- [ ] LOD/culling tuning

## Step 3 — axe interaction and animation

- [x] player axe hit test against native tree
- [x] three-hit felling (six for ironwood)
- [x] whole-tree hit shake
- [x] stump
- [x] placing a block on a stump removes the stump and suppresses regrowth
- [x] natural 180-second stump regrowth timer
- [x] placing a block on a stump permanently prevents regrowth

## Step 4 — drops

- [x] wood / tropical_wood / ironwood
- [x] banana palm -> bananas
- [x] cocoa palm -> cocoa
- [x] add drops to inventory IDs
- [x] wood / tropical / ironwood / banana / cocoa icons

## Step 5 — validation

- [x] no trees in ocean
- [ ] all biome species visible
- [ ] hit animation only on hit
- [ ] tool drops correct
- [ ] performance measured
