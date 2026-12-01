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

- [ ] player axe hit test against native tree
- [ ] three-hit felling (six for ironwood)
- [ ] whole-tree hit shake
- [ ] stump and regrowth

## Step 4 — drops

- [ ] wood / tropical_wood / ironwood
- [ ] banana palm -> bananas
- [ ] cocoa palm -> cocoa
- [ ] add drops to inventory

## Step 5 — validation

- [ ] no trees in ocean
- [ ] all biome species visible
- [ ] hit animation only on hit
- [ ] tool drops correct
- [ ] performance measured
