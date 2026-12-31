# BUGS

State as of commit `73ed332` (2026-12-07). Two codebases: **BlockProject**
(C++, the live game) and **Python SettleWest** (top-down, frozen). Each item
says which tree it is in.

---

## B0. `BlockProject/build.sh` — FIXED (2026-12-19)

The link line was missing `delivery.cpp horse.cpp pigeon.cpp ship.cpp
stones.cpp`, so `./build.sh` failed with undefined `DeliverySystem::*`,
`HorseSystem::*`, `ShipSystem::*`. All five are now in `build.sh` and the full
build was verified (atlas + editors + `blockproject_native`).

## B1. PLACED BLOCK ROWS SHOWED "TEETH" (code fixed, not confirmed in a run)

**His words:** a row of placed planks/hides formed like **teeth** — every block
separated by a line — when it should be one solid wall: "I see the row fine,
but not anything behind it."

**Fixed in both renderers, staged over several commits:**

* Python `block.py` — faces are drawn first, then only the **exposed** sides
  get a bevel/shadow (`_edges` skips any side with a neighbour); the build grid
  now draws **under** the blocks (`render.py`).
* BlockProject C++ (`blocks.cpp`, 2026-12-06):
  * `aa0fe17` — skip hidden faces between adjacent placed blocks (coplanar
    internal faces caused flickering seams).
  * `97173bd` — one full quad per face (`SUB = 8` → `SUB = 1`) and the plank
    board seams moved off the texture edges, so adjacent planks form a solid
    wall.

**Still open:** confirm on the current native build that the teeth are gone; if
any remain, capture one real frame and sample the seam pixels (block draw →
scale → mask/night pass).

---

## Open — Python SettleWest only

* **Freeze on breaking into a house** — instrumented with a hang watchdog
  (`playerutil.watchdog`, started in `main.py`); the next freeze writes every
  thread stack to `saves/hang.log`. Read that file instead of guessing.
* **`E` with the body/folder panel open** — `engine.py` has `elif
  g.folder_open:` / `elif g.body_open:` branches that swallow `E`/`Esc`
  (`FolderPanel.handle_event` returns True on E), but this has not been
  re-verified in a run.
* **Selling to one man can bankrupt him** — **fixed**: `trade.py` caps daily
  sales per buyer with `daily_left()` / `record_sale()`; numbers in `NEEDS.md`.
* **A guard is too easy to kill** (design question) — 40 hp villager with no
  gun vs an armed player. Logged, not changed.
