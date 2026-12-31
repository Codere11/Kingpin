# Native C++ presentation port

> **Scope:** this is the native presentation port of the **Python** SettleWest
> (`native_host/`, `native_bridge.py`, `native_raster.so`, `glpresent.py`), run
> with `KINGPIN_NATIVE_BRIDGE=1`. BlockProject (the live C++ game) is native
> already — see `HANDOVER.md`.
>
> **Uncommitted work in the tree (2026-12-07):** the C++ host is taking over
> the terrain material grid. `native_bridge.py` writes
> `/dev/shm/settlewest_terrain` (seed, coast edge, `anchor_y`, `anchor_shape`)
> and `native_host/host.cpp` computes `terrain_material()` into the near/far
> grids; the Python grid remains as the fallback when the shm file is absent.
> Not committed yet.

Goal: simulation stays in Python. The window, ground, objects and HUD are
rendered by the native C++ host. No Python final-frame upload when the port is
finished.

## Status

### Step 1 -- native object renderer foundation

- [x] Shared object display list for projected triangles
- [x] C++ colored-triangle renderer
- [x] Shared packed sprite atlas and C++ textured-sprite renderer
- [x] Native mode stops Python drawing object faces/sprites
- [ ] Native object geometry/projection (Python still builds and projects it)
- [ ] Depth-correct interleaving of triangles and sprites
- [ ] Remove object timing regression in tree-heavy scenes

### Step 2 -- native HUD

#### 2A -- font atlas + primitive HUD commands

- [x] Shared HUD command buffer
- [x] C++ rectangle and textured-quad HUD renderer
- [x] Pygame font atlas uploaded to the native host
- [x] Native crosshair moved to C++ command output
- [x] Native `[V] top-down` text moved to C++ command output
- [x] Native crosshair and text render in the native window
- [ ] Full pixel match audit against the Pygame HUD

#### 2B -- bars and hotbar

- [x] Hotbar panel
- [x] Eight slots, selection highlight, slot numbers
- [x] Item icons, counts, quality badges
- [x] Selected-item label
- [x] Action/reload bar
- [x] Stamina bar
- [x] Hunger bar

#### 2C -- overlays and text

- [x] Toast
- [ ] Chat cloud
- [x] Interaction hint
- [ ] Damage vignette
- [ ] Level-up screen effect
- [ ] Persona card
- [ ] Viewmodel / held item

#### 2D -- panels

- [ ] Inventory
- [ ] Build menu
- [ ] Chest / trade / workshop
- [ ] Pause
- [ ] Research / market / board
- [ ] NPC / dialogue / relations / mind
- [ ] Map
- [ ] Smith / artisan panels

### Step 3 -- native presentation ownership

- [ ] Remove the full Python frame upload
- [ ] Native menus and loading
- [ ] Native input hit-testing for all HUD panels
- [ ] Repackage and validate
- [ ] Remove the experimental bridge fallback

## Known visual bugs

- [ ] Animals and trees appear to float above the ground when the camera looks
  up or when they are far away.  This affects both the old Python renderer and
  the native renderer.  Suspect the sprite/shadow vertical anchors
  (`add_sprite` base z vs `add_shadow` z) rather than the camera projection.
- [x] Native mode was receiving no object scene at all, so only the Python
  shadows were visible.  The scene is now handed to the bridge; C++ receives
  object faces again.

## Input fixes

- [x] Native mouse wheel forwarded as `pygame.MOUSEWHEEL`
- [x] Native mouse button transitions forwarded as down/up events
- [x] Native HUD is suppressed while the map is open
- [ ] Verify map zoom, hotbar scrolling and axe clicks in the running window

## Known regressions

- Native tree-heavy scenes are slower because Python still projects object
  geometry before sending it to C++.
- Handing the full object scene to the bridge currently causes a severe frame
  rate drop in the native path; this is under investigation before more HUD
  work.
- The Python HUD is still present for everything not checked above.
- The full 1280x720 Python frame is still copied through shared memory.

### Step 3 -- move scene construction into C++

The current C++ path still consumes screen-space triangles/sprites that Python
already built and projected.  This is the blocking architecture work.

#### 3A -- shared scene descriptor protocol

- [x] Define one versioned world-space descriptor block (`scene_protocol.hpp`, `native_scene_protocol.py`):
  - [ ] trees
  - [ ] animals
  - [ ] NPCs
  - [ ] houses / workplaces / placed blocks
  - [ ] crops / wild plants
  - [ ] projectiles / effects
- [x] Each descriptor carries simulation identity, world x/y/z, facing,
  animation state, species/kind, color/material and LOD fields.
- [ ] Version the protocol and reject mismatched Python/C++ layouts.

#### 3B -- native tree construction

- [ ] Build tree trunk, canopy, branches and hit animation in C++.
- [ ] Use world-space geometry, not Python-projected triangles.
- [ ] Add tree LOD and frustum culling.

#### 3C -- native animal construction

- [ ] Build horse/wolf/rabbit/bison voxel models in C++.
- [ ] Native walk cycle, head bob, tail and hit animation.
- [ ] Ground contact from terrain height, not a fixed z.

#### 3D -- native buildings and plants

- [ ] Houses, workplaces, placed blocks and ships.
- [ ] Crops, wild plants and tilled soil.

#### 3E -- native NPC path

- [ ] NPC bodies, clothing, equipment and name labels.
- [ ] NPC animation and interaction markers.

#### 3F -- remove Python scene construction

- [ ] Delete native object triangle/sprite export from `native_bridge.py`.
- [ ] Stop calling `mesh3d.build_scene` in native mode.
- [ ] Python sends descriptors only.

#### 3G -- validate

- [ ] Verify animals cannot render through trees.
- [ ] Verify all animals touch the ground.
- [ ] Verify crops/plants/buildings appear.
- [ ] Measure native FPS and CPU split.
- [ ] Confirm 60 FPS target before removing the fallback.
