#!/usr/bin/env python3
"""SettleWest Python menu launcher in front of the native C++ game.

The menu itself is the real menu.py UI -- same backdrop, fonts, colours,
layout, hover states, save page and New Game button.  Only persistence is
redirected: slots are the native C++ .sav files.
"""
import os
import subprocess
import sys
from pathlib import Path

import pygame

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))
import menu
import persist

SAVE_DIR = Path.home() / ".local/share/SettleWest/saves"
GAME = Path(__file__).resolve().parent / "blockproject_native"

class CppSaveBackend:
    SLOTS = 3
    def __init__(self):
        SAVE_DIR.mkdir(parents=True, exist_ok=True)
    def path(self, slot):
        return SAVE_DIR / f"slot{slot + 1}.sav"
    def exists(self, slot):
        return self.path(slot).is_file()
    def summary(self, slot):
        # The C++ save is opaque to the launcher.  Existing/empty is enough
        # for the slot display; the actual values live in the native file.
        return (True, 0, 0) if self.exists(slot) else (False, 0, 0)
    def delete(self, slot):
        p = self.path(slot)
        try:
            p.unlink()
            return True
        except FileNotFoundError:
            return False
    def new_game(self, slot, seed):
        # The C++ process creates the world and writes this file when it
        # starts/exits.  The launcher only reserves the choice.
        return None

class PersistShim:
    SLOTS = 3
    def set_test(self, value):
        self.test = bool(value)
    def set_slot(self, value):
        self.slot = int(value)

def main():
    pygame.init()
    pygame.display.set_caption("SettleWest")
    screen = pygame.display.set_mode((1280, 720))
    clock = pygame.time.Clock()
    backend = CppSaveBackend()
    shim = PersistShim()
    menu.persist = shim
    menu.savemod = backend
    while True:
        choice = menu.run(screen, clock, fullscreen=False)
        if choice is None:
            return 0
        slot, _test = choice
        args = [str(GAME), "--slot", str(slot)]
        args.append("--load" if backend.exists(slot) else "--new")
        # Do not leave the launcher window (and its OS cursor) behind the
        # native game.  Destroy the Pygame display before handing over, then
        # rebuild it when the game exits.  This removes the second cursor and
        # makes clicks go to the C++ window rather than a hidden launcher.
        # Do not cache SDL surfaces across a Pygame shutdown.
        try:
            pygame.mouse.set_visible(False)
            # Full Pygame shutdown, not just display.quit(): pygame-ce can
            # leave the old X window mapped if only the display is quit.
            pygame.quit()
            subprocess.run(args, cwd=str(GAME.parent), check=False)
        except FileNotFoundError:
            print("Could not find native game:", GAME, file=sys.stderr)
            return 1
        # Do not try to revive the old Pygame display in place: after the
        # native window closes that can leave a black launcher.  Re-exec the
        # launcher so the menu comes back with a fresh video/font state.
        os.execv(sys.executable, [sys.executable, os.path.abspath(__file__)])

if __name__ == "__main__":
    raise SystemExit(main())
