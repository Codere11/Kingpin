# Native C++ presentation port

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

- [ ] Hotbar panel
- [ ] Eight slots, selection highlight, slot numbers
- [ ] Item icons, counts, quality badges
- [ ] Selected-item label
- [ ] Action/reload bar
- [ ] Stamina bar
- [ ] Hunger bar

#### 2C -- overlays and text

- [ ] Toast
- [ ] Chat cloud
- [ ] Interaction hint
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

## Known regressions

- Native tree-heavy scenes are slower because Python still projects object
  geometry before sending it to C++.
- The Python HUD is still present for everything not checked above.
- The full 1280x720 Python frame is still copied through shared memory.
