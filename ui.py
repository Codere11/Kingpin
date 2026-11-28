"""HUD -- the bottom inventory bar.

Slots are all visible. The mouse wheel moves the *selection* through the items
(wrapping around); it does not scroll the bar.
"""

from __future__ import annotations

import math

import pygame

import items
import plog
import quality
import sound
from inventory import Inventory, ItemStack
from quality import GRADES, merge as _qmerge

PANEL = (18, 18, 22, 205)
SLOT = (46, 46, 52)
SLOT_SEL = (68, 64, 52)
BORDER = (72, 72, 80)
ACCENT = (222, 176, 88)
TEXT = (216, 216, 222)
DIM = (138, 138, 148)


def stack_label(stack) -> str:
    if stack is None:
        return ""
    try:
        import cropgenetics
        name = cropgenetics.display_name(stack)
    except Exception:
        name = stack.defn.name
    if stack.defn.quality and stack.quality is not None:
        return f"{name} ({GRADES[stack.quality]})"
    return name


def _draw_quality(screen, rect, stack, font) -> None:
    if stack is None or not stack.defn.quality or stack.quality is None:
        return
    text = font.render(GRADES[stack.quality], True, (255, 232, 140))
    screen.blit(text, (rect.right - text.get_width() - 3, rect.top + 2))


class Hotbar:
    def __init__(self, inventory: Inventory, slot: int = 58, pad: int = 8,
                 margin: int = 16, visible: int = 8) -> None:
        self.inv = inventory
        self.slot = slot
        self.pad = pad
        self.margin = margin
        self.visible = visible
        self.font_name = pygame.font.SysFont("dejavusans", 16, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 12, bold=True)
        self.font_tiny = pygame.font.SysFont("dejavusans", 11)
        self._cache_sig = None
        self._cache_surf = None

    # -- selection ----------------------------------------------------------
    def cycle(self, delta: int) -> None:
        """Move the selection one slot, wrapping around (empty hands included)."""
        limit = min(self.visible, self.inv.capacity)
        if limit <= 0:
            return
        self.inv.select((self.inv.selected + delta) % limit)

    def first_empty(self) -> int | None:
        """Index of the first empty visible slot (an empty hand), if any."""
        limit = min(self.visible, self.inv.capacity)
        for i in range(limit):
            if self.inv.slots[i] is None:
                return i
        return None

    def select_visible(self, index: int) -> None:
        self.inv.select(index)

    # -- geometry -----------------------------------------------------------
    def _layout(self, sw: int, sh: int):
        n = min(self.visible, self.inv.capacity)
        slot, pad = self.slot, self.pad
        panel_w = n * slot + (n + 1) * pad
        panel_h = slot + 2 * pad
        x0 = (sw - panel_w) // 2
        y0 = sh - panel_h - self.margin
        rects = [pygame.Rect(x0 + pad + i * (slot + pad), y0 + pad, slot, slot)
                 for i in range(n)]
        return pygame.Rect(x0, y0, panel_w, panel_h), rects

    def slot_at(self, pos) -> int | None:
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        _, rects = self._layout(*surface.get_size())
        for i, rect in enumerate(rects):
            if rect.collidepoint(pos):
                return i
        return None

    # -- events -------------------------------------------------------------
    def handle_event(self, event) -> bool:
        if event.type == pygame.MOUSEWHEEL:
            # One notch = one step. (pygame also emits legacy button 4/5
            # events for the same notch, so those are deliberately ignored.)
            self.cycle(-event.y)
            return True
        if event.type == pygame.MOUSEBUTTONDOWN:
            if event.button == 1:
                index = self.slot_at(event.pos)
                if index is not None:
                    self.inv.select(index)
                    return True
        return False

    # -- drawing ------------------------------------------------------------
    def draw(self, screen: pygame.Surface) -> None:
        # The slot art and labels only change when the inventory or selection
        # changes.  Re-rendering eight icons, count labels and quality badges
        # every frame was several milliseconds of HUD work for a picture that
        # was already on screen.
        sw, sh = screen.get_size()
        limit = min(self.visible, self.inv.capacity)
        sig = [sw, sh, self.inv.selected]
        for i in range(limit):
            st = self.inv.slots[i]
            sig.append(None if st is None else
                       (id(st), st.defn.id, st.count, getattr(st, "quality", None)))
        sig = tuple(sig)
        if self._cache_sig == sig and self._cache_surf is not None:
            screen.blit(self._cache_surf, (0, 0))
            return
        surf = pygame.Surface((sw, sh), pygame.SRCALPHA)
        self._draw_hotbar(surf)
        self._cache_sig = sig
        self._cache_surf = surf
        screen.blit(surf, (0, 0))

    def _draw_hotbar(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, rects = self._layout(sw, sh)

        defn = self.inv.selected_stack()
        if defn is not None:
            label = self.font_name.render(stack_label(defn), True, TEXT)
            lx = panel.centerx - label.get_width() // 2
            ly = panel.top - 26
            plate = pygame.Surface((label.get_width() + 20, 24), pygame.SRCALPHA)
            pygame.draw.rect(plate, (18, 18, 22, 185), plate.get_rect(), border_radius=6)
            screen.blit(plate, (lx - 10, ly))
            screen.blit(label, (lx, ly + 1))

        tab = self.font_tiny.render("INVENTORY", True, DIM)
        tab_rect = pygame.Rect(panel.left, panel.top - 20, tab.get_width() + 20, 20)
        pygame.draw.rect(screen, (18, 18, 22), tab_rect,
                         border_top_left_radius=7, border_top_right_radius=7)
        screen.blit(tab, (tab_rect.left + 10, tab_rect.top + 4))

        panel_surf = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(panel_surf, PANEL, panel_surf.get_rect(), border_radius=12)
        pygame.draw.rect(panel_surf, BORDER, panel_surf.get_rect(), width=1, border_radius=12)
        screen.blit(panel_surf, panel.topleft)

        for i, rect in enumerate(rects):
            stack = self.inv.slots[i]
            selected = (i == self.inv.selected)
            pygame.draw.rect(screen, SLOT_SEL if selected else SLOT, rect, border_radius=8)
            pygame.draw.rect(screen, ACCENT if selected else BORDER, rect,
                             width=2, border_radius=8)
            if stack is not None:
                ic = items.icon_for(stack, self.slot - 14)
                screen.blit(ic, (rect.centerx - ic.get_width() // 2,
                                 rect.centery - ic.get_height() // 2))
                if stack.defn.stackable and stack.count > 1:
                    count = self.font_small.render(str(stack.count), True, TEXT)
                    screen.blit(count, (rect.right - count.get_width() - 5,
                                        rect.bottom - count.get_height() - 2))
                _draw_quality(screen, rect, stack, self.font_tiny)
            number = self.font_tiny.render(str(i + 1), True, DIM)
            screen.blit(number, (rect.left + 5, rect.top + 3))

    def draw_stamina(self, screen: pygame.Surface, ratio: float,
                     exhausted: bool) -> None:
        sw, sh = screen.get_size()
        panel, _ = self._layout(sw, sh)
        bar_w, bar_h = 210, 8
        x = panel.centerx - bar_w // 2
        y = panel.top - 64
        pygame.draw.rect(screen, (22, 22, 26),
                         (x - 1, y - 1, bar_w + 2, bar_h + 2), border_radius=3)
        fill = int(bar_w * max(0.0, min(1.0, ratio)))
        color = (196, 64, 52) if exhausted else (86, 156, 214)
        if fill > 0:
            pygame.draw.rect(screen, color, (x, y, fill, bar_h), border_radius=3)
        pygame.draw.rect(screen, (70, 70, 78), (x, y, bar_w, bar_h), 1, border_radius=3)

    def draw_swing(self, screen: pygame.Surface, ratio: float,
                   ready: bool = False) -> None:
        """The axe recharge, same width as stamina, one row above it."""
        sw, sh = screen.get_size()
        panel, _ = self._layout(sw, sh)
        bar_w, bar_h = 210, 8
        x = panel.centerx - bar_w // 2
        y = panel.top - 76
        pygame.draw.rect(screen, (22, 22, 26),
                         (x - 1, y - 1, bar_w + 2, bar_h + 2), border_radius=3)
        fill = int(bar_w * max(0.0, min(1.0, ratio)))
        color = (112, 190, 100) if ready else (198, 112, 54)
        if fill > 0:
            pygame.draw.rect(screen, color, (x, y, fill, bar_h), border_radius=3)
            pygame.draw.rect(screen, (250, 214, 138), (x, y, fill, 2),
                             border_radius=3)
        pygame.draw.rect(screen, (70, 70, 78), (x, y, bar_w, bar_h), 1,
                         border_radius=3)

    def draw_action(self, screen: pygame.Surface, player) -> None:
        """The top action bar: reloading first, otherwise the axe cooldown.

        Guns and the axe share the exact same bar, so a reload reads as one
        more wind-up in the same place instead of a second HUD element.
        """
        try:
            reloading = max(0.0, float(getattr(player, "reloading", 0.0)))
            reload_total = max(0.0, float(getattr(player, "reload_total", 0.0)))
        except Exception:
            reloading, reload_total = 0.0, 0.0
        if reloading > 0.0 and reload_total > 0.0:
            ratio = 1.0 - reloading / reload_total
            self.draw_swing(screen, ratio, False)
            return
        try:
            cd = max(0.0, float(getattr(player, "swing_cd", 0.0)))
            total = max(0.001, float(getattr(player, "skill_axe_cd", 1.0)))
        except Exception:
            cd, total = 0.0, 1.0
        self.draw_swing(screen, 1.0 - min(1.0, cd / total), cd <= 0.001)

    def draw_hunger(self, screen: pygame.Surface, ratio: float) -> None:
        sw, sh = screen.get_size()
        panel, _ = self._layout(sw, sh)
        bar_w, bar_h = 210, 8
        x = panel.centerx - bar_w // 2
        y = panel.top - 52
        pygame.draw.rect(screen, (22, 22, 26),
                         (x - 1, y - 1, bar_w + 2, bar_h + 2), border_radius=3)
        fill = int(bar_w * max(0.0, min(1.0, ratio)))
        color = (214, 138, 60) if ratio > 0.25 else (196, 64, 52)
        if fill > 0:
            pygame.draw.rect(screen, color, (x, y, fill, bar_h), border_radius=3)
        pygame.draw.rect(screen, (70, 70, 78), (x, y, bar_w, bar_h), 1, border_radius=3)


ROWS = 4
COLS = 8


class InventoryPanel:
    """Full inventory screen: 8 columns x 4 rows, opened with E.

    Click an item to pick it up, click a slot to drop or swap it. Right-click
    splits a stack in half. State lives in the Inventory, so it persists.
    """

    def __init__(self, inventory: Inventory, slot: int = 54, pad: int = 8) -> None:
        self.inv = inventory
        self.player = None              # set by the frame, for the armor slot
        self.slot = slot
        self.pad = pad
        self.left_margin = 0           # shifts the grid right for the persona card
        self.held: ItemStack | None = None
        self.held_from = None
        self._press = None
        self.hover = -1
        self.font_title = pygame.font.SysFont("dejavusans", 20, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 13, bold=True)
        self.font_tiny = pygame.font.SysFont("dejavusans", 11)

    def count(self) -> int:
        return min(ROWS * COLS, self.inv.capacity)

    def _layout(self, sw: int, sh: int):
        slot, pad = self.slot, self.pad
        rows = ROWS
        grid_w = COLS * slot + (COLS + 1) * pad
        grid_h = rows * slot + (rows + 1) * pad
        panel_w = grid_w
        panel_h = grid_h + 34 + 30 + slot + 16     # room for the armor slot
        x0 = self.left_margin + (sw - panel_w) // 2
        y0 = (sh - panel_h) // 2
        rects = []
        for r in range(rows):
            for c in range(COLS):
                i = r * COLS + c
                if i >= self.count():
                    break
                rects.append(pygame.Rect(x0 + pad + c * (slot + pad),
                                         y0 + 34 + pad + r * (slot + pad),
                                         slot, slot))
        return pygame.Rect(x0, y0, panel_w, panel_h), rects

    def slot_at(self, pos) -> int | None:
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        _, rects = self._layout(*surface.get_size())
        for i, rect in enumerate(rects):
            if rect.collidepoint(pos):
                return i
        return None

    def _armor_rect(self, sw: int, sh: int):
        """The single armor slot, centred below the grid."""
        panel, rects = self._layout(sw, sh)
        if rects:
            ay = rects[-1].bottom + self.pad
        else:
            ay = panel.top + 34 + self.pad
        return pygame.Rect(panel.centerx - self.slot // 2, ay, self.slot, self.slot)

    def _armor_click(self, event) -> bool:
        """Equip hide armor by clicking it into the slot; click again to take
        it off. Returns True if the click was the armor slot."""
        surface = pygame.display.get_surface()
        if surface is None or self.player is None:
            return False
        ar = self._armor_rect(*surface.get_size())
        if not ar.collidepoint(event.pos):
            return False
        if event.button == 1:
            if self.held is not None and self.held.defn.id in ("hide_armor", "reinforced_armor"):
                self.player.equip_armor(self.held.defn.id)
                self.held = None
                self.held_from = None
                return True
            if self.held is None and getattr(self.player, "armor", None):
                old = self.player.unequip_armor()
                if old:
                    self.held = ItemStack(items.get(old), 1, None)
                    self.held_from = None
                return True
        return False

    # -- interaction --------------------------------------------------------
    def handle_event(self, event) -> None:
        if event.type == pygame.MOUSEMOTION:
            index = self.slot_at(event.pos)
            self.hover = index if index is not None else -1
        elif event.type == pygame.MOUSEBUTTONDOWN:
            if self._armor_click(event):
                return
            index = self.slot_at(event.pos)
            if index is None:
                return
            self._press = event.pos
            if event.button == 1:
                was_empty = self.held is None
                self._left(index)
                if was_empty and self.held is not None:
                    self.held_from = index      # remember where it came from
            elif event.button == 3:
                self._right(index)
        elif event.type == pygame.MOUSEBUTTONUP and event.button == 1:
            press, self._press = self._press, None
            if self.held is None or press is None:
                return
            moved = math.hypot(event.pos[0] - press[0], event.pos[1] - press[1])
            if moved < 6.0:
                return                          # a plain click: keep carrying it
            index = self.slot_at(event.pos)
            if index is not None:
                self._left(index)               # dropped on a slot
            else:
                self.held = None                # dragged out of the panel: discarded
                self.held_from = None

    def return_held(self) -> None:
        """Put the carried stack somewhere safe -- never silently discard it."""
        if self.held is None:
            return
        src = self.held_from
        if src is not None and 0 <= src < self.inv.capacity and self.inv.slots[src] is None:
            self.inv.slots[src] = self.held
        else:
            slot = self.inv._first_empty()
            if slot is not None:
                self.inv.slots[slot] = self.held
            elif self.inv.add_stack(self.held, owner=getattr(self, "player", None)) is None:
                return                          # inventory full: keep holding it
        self.held = None
        self.held_from = None

    def _left(self, index: int) -> None:
        self.held, self.inv.slots[index] = _place_left(self.held, self.inv.slots[index])

    def _right(self, index: int) -> None:
        self.held, self.inv.slots[index] = _place_right(self.held, self.inv.slots[index])

    def close(self) -> None:
        """Put anything still held back into the inventory."""
        self.return_held()
        self.hover = -1

    # -- drawing ------------------------------------------------------------
    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, rects = self._layout(sw, sh)

        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 150))
        screen.blit(shade, (0, 0))

        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (20, 20, 24, 240), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)

        title = self.font_title.render("INVENTORY", True, TEXT)
        screen.blit(title, (panel.centerx - title.get_width() // 2, panel.top + 7))

        # THE ARMOR SLOT, one slot below the grid.
        if self.player is not None:
            ar = self._armor_rect(sw, sh)
            pygame.draw.rect(screen, SLOT, ar, border_radius=8)
            pygame.draw.rect(screen, BORDER, ar, width=2, border_radius=8)
            armor = getattr(self.player, "armor", None)
            if armor:
                ic = items.icon(armor, self.slot - 14)
                screen.blit(ic, (ar.centerx - ic.get_width() // 2,
                                 ar.centery - ic.get_height() // 2))
            lab = self.font_tiny.render("ARMOR", True, DIM)
            screen.blit(lab, (ar.right + 8, ar.centery - lab.get_height() // 2))

        for i, rect in enumerate(rects):
            stack = self.inv.slots[i]
            hovered = (i == self.hover)
            pygame.draw.rect(screen, SLOT, rect, border_radius=8)
            pygame.draw.rect(screen, ACCENT if hovered else BORDER, rect,
                             width=2, border_radius=8)
            if stack is not None:
                ic = items.icon_for(stack, self.slot - 14)
                screen.blit(ic, (rect.centerx - ic.get_width() // 2,
                                 rect.centery - ic.get_height() // 2))
                if stack.defn.stackable and stack.count > 1:
                    c = self.font_small.render(str(stack.count), True, TEXT)
                    screen.blit(c, (rect.right - c.get_width() - 5,
                                    rect.bottom - c.get_height() - 2))
                _draw_quality(screen, rect, stack, self.font_tiny)

        if 0 <= self.hover < len(rects) and self.inv.slots[self.hover] is not None:
            text = stack_label(self.inv.slots[self.hover])
        else:
            text = "click to move   ·   right-click to split   ·   E to close"
        label = self.font_tiny.render(text, True, DIM if self.hover < 0 else TEXT)
        screen.blit(label, (panel.centerx - label.get_width() // 2, panel.bottom - 22))
        if 0 <= self.hover < len(rects):
            try:
                import itemstory
                itemstory.draw_tooltip(screen, self.inv.slots[self.hover],
                                        pygame.mouse.get_pos(), self.font_tiny)
            except Exception:
                pass

        if self.held is not None:
            mx, my = pygame.mouse.get_pos()
            ic = items.icon_for(self.held, self.slot - 14)
            screen.blit(ic, (mx - ic.get_width() // 2, my - ic.get_height() // 2))
            if self.held.defn.stackable and self.held.count > 1:
                c = self.font_small.render(str(self.held.count), True, TEXT)
                screen.blit(c, (mx + 8, my + 6))


def _merge_quality(other, held, take) -> None:
    if other.defn.quality and held.quality is not None and take > 0:
        base = other.quality if other.quality is not None else held.quality
        other.quality = _qmerge(base, other.count, held.quality, take)


def _place_left(held, other):
    """Left-click drop: pick up, merge or swap. Returns (held, slot)."""
    if held is None:
        return other, None
    if other is not None and other.defn.id == held.defn.id and other.defn.stackable:
        room = other.defn.max_stack - other.count
        if room > 0:
            take = min(room, held.count)
            _merge_quality(other, held, take)
            # A local crop strain that touches a different lot becomes
            # ordinary.  This is the same rule as Inventory.add.
            if getattr(held, "genetics", None) != getattr(other, "genetics", None):
                other.genetics = None
            other.count += take
            held.count -= take
            if held.count <= 0:
                held = None
        return held, other
    return other, held


def _place_right(held, other):
    """Right-click: split in half, or drop one. Returns (held, slot)."""
    if held is None:
        if other is not None and other.count > 1:
            take = other.count // 2
            other.count -= take
            new = ItemStack(other.defn, take, other.quality)
            new.plant_kind = getattr(other, "plant_kind", None)
            new.genetics = getattr(other, "genetics", None)
            return new, other
        return None, other
    if other is None:
        held.count -= 1
        return (held if held.count > 0 else None), ItemStack(held.defn, 1, held.quality)
    if other.defn.id == held.defn.id and other.count < other.defn.max_stack:
        _merge_quality(other, held, 1)
        other.count += 1
        held.count -= 1
        return (held if held.count > 0 else None), other
    return held, other


class ChestPanel:
    """Chest storage (8x8 = 64, double the player's 32) above the player bag."""

    COLS = 8
    CHEST_ROWS = 8
    PLAYER_ROWS = 4

    def __init__(self, player_inv: Inventory, chest_inv: Inventory,
                 slot: int = 40, pad: int = 5, top_rows: int | None = None,
                 top_label: str = "CHEST", filter_owner=None,
                 filter_items=None) -> None:
        self.player = player_inv
        self.chest = chest_inv
        # THE OTHER CONTAINER IS NOT ALWAYS A CHEST. A hired man's pack holds
        # exactly what the player's does -- 32 slots -- so the same panel
        # opens on it, drawn at his size and under his name.
        self.top_rows = int(top_rows) if top_rows else self.CHEST_ROWS
        self.top_label = top_label
        # A CHEST HE BUILT CARRIES A FILTER: only the item shown on the lid may
        # go in ('Any' means everything). A man's pack and the market have
        # none, so filter_owner stays None for them.
        self.filter_owner = filter_owner
        # WHAT THE LID MAY BE TURNED TO, for a settlement chest: Any, this
        # biome's food, leaf and product, and wood -- never the whole registry.
        self.filter_items = filter_items
        self.slot = slot
        self.pad = pad
        self.left_margin = 0           # shifts the grid right for the persona card
        self.held: ItemStack | None = None
        self.held_from = None
        self._press = None
        self.hover = None
        self.font_title = pygame.font.SysFont("dejavusans", 16, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 12, bold=True)
        self.font_tiny = pygame.font.SysFont("dejavusans", 11)

    def _layout(self, sw: int, sh: int):
        slot, pad, cols = self.slot, self.pad, self.COLS
        board_w = cols * slot + (cols + 1) * pad
        chest_h = self.top_rows * slot + (self.top_rows + 1) * pad
        player_h = self.PLAYER_ROWS * slot + (self.PLAYER_ROWS + 1) * pad
        title, gap = 22, 12
        # A CHEST HE BUILT SHOWS ITS LID FILTER ABOVE THE GRID: 'Any' and two
        # arrows. Everything else stacks from the top as before.
        filter_h = 26 if self.filter_owner is not None else 0
        panel_h = title + filter_h + chest_h + gap + title + player_h + 14
        x0 = self.left_margin + (sw - board_w) // 2
        y0 = (sh - panel_h) // 2

        chest_rects = []
        for r in range(self.top_rows):
            for c in range(cols):
                chest_rects.append(pygame.Rect(x0 + pad + c * (slot + pad),
                                               y0 + title + filter_h + pad + r * (slot + pad),
                                               slot, slot))
        py = y0 + title + filter_h + chest_h + gap + title
        player_rects = []
        for r in range(self.PLAYER_ROWS):
            for c in range(cols):
                player_rects.append(pygame.Rect(x0 + pad + c * (slot + pad),
                                                py + pad + r * (slot + pad),
                                                slot, slot))
        return pygame.Rect(x0, y0, board_w, panel_h), chest_rects, player_rects

    def _slot_at(self, pos):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        _, chest_rects, player_rects = self._layout(*surface.get_size())
        for i, rect in enumerate(chest_rects):
            if rect.collidepoint(pos):
                return ("chest", i)
        for i, rect in enumerate(player_rects):
            if rect.collidepoint(pos):
                return ("player", i)
        return None

    def _filter_list(self):
        if self.filter_items is not None:
            return list(self.filter_items)
        return [None] + list(items.REGISTRY.keys())

    def _filter_index(self) -> int:
        try:
            return self._filter_list().index(getattr(self.filter_owner, "filter", None))
        except ValueError:
            return 0

    def _filter_rects(self, sw: int, sh: int):
        panel, _, _ = self._layout(sw, sh)
        cx = panel.centerx
        cy = panel.top + 22 + 13
        return (pygame.Rect(cx - 60, cy - 9, 22, 22),
                pygame.Rect(cx + 38, cy - 9, 22, 22),
                pygame.Rect(cx - 34, cy - 11, 68, 24))

    def _chest_allows(self, stack) -> bool:
        """Whether a stack may be put INTO the chest under its current filter."""
        if self.filter_owner is None or stack is None:
            return True
        f = getattr(self.filter_owner, "filter", None)
        return f is None or stack.defn.id == f

    def _handle_filter_click(self, event) -> bool:
        """Left/right arrows next to the lid filter. True if consumed."""
        if self.filter_owner is None or event.type != pygame.MOUSEBUTTONDOWN \
                or event.button != 1:
            return False
        surface = pygame.display.get_surface()
        if surface is None:
            return False
        left, right, _ = self._filter_rects(*surface.get_size())
        lst = self._filter_list()
        i = self._filter_index()
        if left.collidepoint(event.pos):
            self.filter_owner.filter = lst[(i - 1) % len(lst)]
            return True
        if right.collidepoint(event.pos):
            self.filter_owner.filter = lst[(i + 1) % len(lst)]
            return True
        return False

    def handle_event(self, event) -> None:
        if event.type == pygame.MOUSEMOTION:
            self.hover = self._slot_at(event.pos)
        elif event.type == pygame.MOUSEBUTTONDOWN:
            if self._handle_filter_click(event):
                return
            hit = self._slot_at(event.pos)
            if hit is None:
                return
            which, index = hit
            self._press = event.pos
            inv = self.chest if which == "chest" else self.player
            if event.button == 1:
                if which == "chest" and not self._chest_allows(self.held):
                    return
                was_empty = self.held is None
                self.held, inv.slots[index] = _place_left(self.held, inv.slots[index])
                if was_empty and self.held is not None:
                    self.held_from = hit
            elif event.button == 3:
                if which == "chest" and not self._chest_allows(self.held):
                    return
                self.held, inv.slots[index] = _place_right(self.held, inv.slots[index])
        elif event.type == pygame.MOUSEBUTTONUP and event.button == 1:
            press, self._press = self._press, None
            if self.held is None or press is None:
                return
            moved = math.hypot(event.pos[0] - press[0], event.pos[1] - press[1])
            if moved < 6.0:
                return
            hit = self._slot_at(event.pos)
            if hit is not None:
                which, index = hit
                inv = self.chest if which == "chest" else self.player
                if which == "chest" and not self._chest_allows(self.held):
                    return
                self.held, inv.slots[index] = _place_left(self.held, inv.slots[index])
            else:
                # DRAGGED OFF THE PANEL: PUT IT BACK, never into the void.
                # A 300-stack picked up and let go over the black lost 218
                # because this line silently threw it away.
                self.return_held()

    def return_held(self) -> None:
        """Put the carried stack somewhere safe -- never silently discard it."""
        if self.held is None:
            return
        if self.held_from is not None:
            which, index = self.held_from
            inv = self.chest if which == "chest" else self.player
            if 0 <= index < inv.capacity and inv.slots[index] is None:
                inv.slots[index] = self.held
                self.held = None
                self.held_from = None
                return
        for inv in (self.player, self.chest):
            slot = inv._first_empty()
            if slot is not None:
                inv.slots[slot] = self.held
                self.held = None
                self.held_from = None
                return
        if self.player.add(self.held.defn.id, self.held.count,
                           self.held.quality) is not None:
            self.held = None
            self.held_from = None

    def close(self) -> None:
        self.return_held()
        self.hover = None

    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, chest_rects, player_rects = self._layout(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 150))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (22, 20, 18, 242), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)

        ct = self.font_title.render(self.top_label.upper(), True, (226, 200, 150))
        screen.blit(ct, (panel.centerx - ct.get_width() // 2, panel.top + 5))
        # THE LID FILTER: what this chest will accept, with two arrows to turn
        # it. 'Any' means everything may go in.
        if self.filter_owner is not None:
            left, right, mid = self._filter_rects(sw, sh)
            f = getattr(self.filter_owner, "filter", None)
            label = "ANY" if f is None else f.upper()
            txt = self.font_small.render(label, True, (238, 224, 190))
            screen.blit(txt, (mid.centerx - txt.get_width() // 2,
                              mid.centery - txt.get_height() // 2))
            for rr in (left, right):
                pygame.draw.rect(screen, (70, 60, 44), rr, border_radius=4)
                pygame.draw.rect(screen, BORDER, rr, width=1, border_radius=4)
            for rr, sym in ((left, "<"), (right, ">")):
                s = self.font_small.render(sym, True, (226, 200, 150))
                screen.blit(s, (rr.centerx - s.get_width() // 2,
                                rr.centery - s.get_height() // 2))
        # player title sits just above the player grid
        pt = self.font_title.render("INVENTORY", True, TEXT)
        player_top = player_rects[0].top - self.pad - 22 if player_rects else panel.centery
        screen.blit(pt, (panel.centerx - pt.get_width() // 2, player_top))

        for which, rects, inv in (("chest", chest_rects, self.chest),
                                  ("player", player_rects, self.player)):
            for i, rect in enumerate(rects):
                stack = inv.slots[i] if i < inv.capacity else None
                hovered = self.hover == (which, i)
                pygame.draw.rect(screen, SLOT, rect, border_radius=6)
                pygame.draw.rect(screen, ACCENT if hovered else BORDER, rect,
                                 width=2, border_radius=6)
                if stack is not None:
                    ic = items.icon_for(stack, self.slot - 12)
                    screen.blit(ic, (rect.centerx - ic.get_width() // 2,
                                     rect.centery - ic.get_height() // 2))
                    if stack.defn.stackable and stack.count > 1:
                        c = self.font_small.render(str(stack.count), True, TEXT)
                        screen.blit(c, (rect.right - c.get_width() - 3,
                                        rect.bottom - c.get_height() - 1))
                    _draw_quality(screen, rect, stack, self.font_tiny)

        if self.hover is not None:
            try:
                inv = self.chest if self.hover[0] == "chest" else self.player
                _hi = self.hover[1]
                stack = inv.slots[_hi] if 0 <= _hi < len(inv.slots) else None
            except Exception:
                stack = None
            text = stack_label(stack) if stack is not None else ""
        else:
            text = "click to move   ·   right-click to split   ·   E to close"
        label = self.font_tiny.render(text, True, DIM)
        screen.blit(label, (panel.centerx - label.get_width() // 2, panel.bottom - 18))
        if self.hover is not None and stack is not None:
            try:
                import itemstory
                itemstory.draw_tooltip(screen, stack, pygame.mouse.get_pos(),
                                        self.font_tiny)
            except Exception:
                pass

        if self.held is not None:
            mx, my = pygame.mouse.get_pos()
            ic = items.icon_for(self.held, self.slot - 12)
            screen.blit(ic, (mx - ic.get_width() // 2, my - ic.get_height() // 2))
            if self.held.defn.stackable and self.held.count > 1:
                c = self.font_small.render(str(self.held.count), True, TEXT)
                screen.blit(c, (mx + 8, my + 6))


class ConfirmMenu:
    """A small modal with a question and Yes / No buttons."""

    def __init__(self) -> None:
        self.text = ""
        self.hover = None
        self.font = pygame.font.SysFont("dejavusans", 19, bold=True)
        self.font_btn = pygame.font.SysFont("dejavusans", 16, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 12, bold=True)

    def open(self, text: str) -> None:
        self.text = text
        self.hover = None

    def _rects(self, sw: int, sh: int):
        w, h = 380, 146
        x0, y0 = (sw - w) // 2, (sh - h) // 2
        panel = pygame.Rect(x0, y0, w, h)
        by = y0 + h - 66
        yes = pygame.Rect(x0 + 42, by, 138, 44)
        no = pygame.Rect(x0 + w - 180, by, 138, 44)
        return panel, yes, no

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        _panel, yes, no = self._rects(*surface.get_size())
        if event.type == pygame.MOUSEMOTION:
            self.hover = "yes" if yes.collidepoint(event.pos) else (
                "no" if no.collidepoint(event.pos) else None)
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            if yes.collidepoint(event.pos):
                return True
            if no.collidepoint(event.pos):
                return False
        elif event.type == pygame.KEYDOWN:
            if event.key in (pygame.K_RETURN, pygame.K_y):
                return True
            if event.key in (pygame.K_ESCAPE, pygame.K_n):
                return False
        return None

    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, yes, no = self._rects(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 155))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (20, 20, 24, 244), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)

        label = self.font.render(self.text, True, TEXT)
        screen.blit(label, (panel.centerx - label.get_width() // 2, panel.top + 34))

        for rect, name, key, col in ((yes, "Yes", "yes", (58, 104, 62)),
                                     (no, "No", "no", (124, 58, 58))):
            hovered = (self.hover == key)
            pygame.draw.rect(screen, tuple(min(255, c + 26) for c in col) if hovered
                             else col, rect, border_radius=8)
            pygame.draw.rect(screen, ACCENT if hovered else BORDER, rect,
                             width=2, border_radius=8)
            t = self.font_btn.render(name, True, TEXT)
            screen.blit(t, (rect.centerx - t.get_width() // 2,
                            rect.centery - t.get_height() // 2))


class SignPanel:
    """The sign-post: how many conquered people farm, log, or go unemployed.
    A click on [-] / [+] moves one person between the jobs."""

    def __init__(self, sign, camp, sync, show_smiths=None, show_weavers=None,
                 show_spicemen=None, show_gunsmiths=None) -> None:
        self.sign = sign
        self.camp = camp
        self.sync = sync
        self.show_smiths = show_smiths   # callable -> bool, for the gated job
        self.show_weavers = show_weavers  # callable -> bool
        self.show_spicemen = show_spicemen  # callable -> bool
        self.show_gunsmiths = show_gunsmiths  # callable -> bool
        self.hover = None
        self.font = pygame.font.SysFont("dejavusans", 20, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 15, bold=True)

    def _total(self) -> int:
        return len(getattr(self.camp, "people", ()) or ())

    def _jobs(self):
        jobs = [("Farmers", "farmers"), ("Loggers", "loggers"),
                ("Artisans", "artisans"), ("Researchers", "researchers"),
                ("Doctors", "doctors"), ("Traders", "traders"),
                ("Brewers", "brewers"), ("Miners", "miners")]
        if self.show_smiths is not None and self.show_smiths():
            jobs.append(("Smiths", "smiths"))
        if self.show_weavers is not None and self.show_weavers():
            jobs.append(("Weavers", "weavers"))
        if self.show_spicemen is not None and self.show_spicemen():
            jobs.append(("Spicemen", "spicemen"))
        if self.show_gunsmiths is not None and self.show_gunsmiths():
            jobs.append(("Gunsmiths", "gunsmiths"))
        return jobs

    def _rects(self, sw: int, sh: int):
        """TWO COLUMNS OF JOBS -- the old single column grew past the screen."""
        jobs = self._jobs()
        per_col = max(1, (len(jobs) + 1) // 2)
        w = 620
        h = 66 + per_col * 52 + 46
        x0, y0 = (sw - w) // 2, (sh - h) // 2
        panel = pygame.Rect(x0, y0, w, h)
        rows = []
        for i, (label, key) in enumerate(jobs):
            col = i // per_col
            row = i % per_col
            ry = y0 + 66 + row * 52
            lx = x0 + 22 + col * 294
            minus = pygame.Rect(lx + 170, ry, 38, 34)
            plus = pygame.Rect(lx + 218, ry, 38, 34)
            rows.append((label, key, minus, plus, ry, lx))
        return panel, rows

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        _panel, rows = self._rects(*surface.get_size())
        total = self._total()
        if event.type == pygame.MOUSEMOTION:
            self.hover = None
            for _label, key, minus, plus, _ry, _lx in rows:
                if minus.collidepoint(event.pos):
                    self.hover = (key, -1)
                elif plus.collidepoint(event.pos):
                    self.hover = (key, +1)
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            for _label, key, minus, plus, _ry, _lx in rows:
                if minus.collidepoint(event.pos):
                    setattr(self.sign, key, max(0, int(getattr(self.sign, key, 0)) - 1))
                    self.sync()
                    return "changed"
                if plus.collidepoint(event.pos):
                    _used = sum(int(getattr(self.sign, k, 0))
                                for _l, k in self._jobs())
                    if _used < total:
                        setattr(self.sign, key, int(getattr(self.sign, key, 0)) + 1)
                        self.sync()
                    return "changed"
        elif event.type == pygame.KEYDOWN and event.key == pygame.K_ESCAPE:
            return "close"
        return None

    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, rows = self._rects(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 155))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (20, 20, 24, 244), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)

        title = self.font.render("JOBS", True, TEXT)
        screen.blit(title, (panel.centerx - title.get_width() // 2, panel.top + 18))
        total = self._total()
        for label, key, minus, plus, ry, lx in rows:
            val = int(getattr(self.sign, key, 0))
            t = self.font_small.render("%s" % label, True, (206, 184, 122))
            screen.blit(t, (lx, ry + 8))
            for rect, sym, hkey in ((minus, "-", (key, -1)), (plus, "+", (key, +1))):
                hovered = (self.hover == hkey)
                pygame.draw.rect(screen, (58, 104, 62) if hovered else (44, 46, 52),
                                 rect, border_radius=6)
                pygame.draw.rect(screen, ACCENT if hovered else BORDER, rect,
                                 width=2, border_radius=6)
                tt = self.font.render(sym, True, TEXT)
                screen.blit(tt, (rect.centerx - tt.get_width() // 2,
                                 rect.centery - tt.get_height() // 2))
            n = self.font.render(str(val), True, TEXT)
            screen.blit(n, (minus.left - 34 - n.get_width(), ry + 8))
        used = sum(int(getattr(self.sign, k, 0)) for _l, k in self._jobs())
        unemp = max(0, total - used)
        u = self.font_small.render("Unemployed:  %d" % unemp, True, (176, 168, 152))
        screen.blit(u, (panel.left + 26, panel.bottom - 40))


class GunsmithPanel:
    """Click a gunsmith and choose what he makes: a musket, a double-shot, a
    rifle, or ammo. The double-shot and the rifle only appear once their own
    research is done, so the panel never offers what he cannot yet build."""

    def __init__(self, npc, g) -> None:
        self.npc = npc
        self.g = g
        self.hover = None
        self.font = pygame.font.SysFont("dejavusans", 20, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 14)
        import research as _research
        self._two_shot = _research.state(g, "two_shot") == "done"
        self._rifle = _research.state(g, "rifle") == "done"

    def _products(self):
        out = []
        for p in getattr(self.npc, "GUNSMITH_PRODUCTS", ()):
            if p.get("needs") == "two_shot" and not self._two_shot:
                continue
            if p.get("needs") == "rifle" and not self._rifle:
                continue
            out.append(p)
        return out

    def _rects(self, sw: int, sh: int):
        prods = self._products()
        w = 460
        h = 76 + len(prods) * 64 + 30
        x0, y0 = (sw - w) // 2, (sh - h) // 2
        panel = pygame.Rect(x0, y0, w, h)
        rows = []
        for i, p in enumerate(prods):
            rows.append((p, pygame.Rect(x0 + 16, y0 + 76 + i * 64, w - 32, 52)))
        return panel, rows

    @staticmethod
    def _time_str(sec: float) -> str:
        return "1 day" if sec >= 600.0 else "%d s" % int(sec)

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        panel, rows = self._rects(*surface.get_size())
        if event.type == pygame.MOUSEMOTION:
            self.hover = None
            for p, r in rows:
                if r.collidepoint(event.pos):
                    self.hover = p["id"]
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            for p, r in rows:
                if r.collidepoint(event.pos):
                    self.npc.gunsmith_product = p["id"]
                    return "changed"
            if not panel.collidepoint(event.pos):
                return "close"
        elif event.type == pygame.KEYDOWN and event.key == pygame.K_ESCAPE:
            return "close"
        return None

    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, rows = self._rects(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 155))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (20, 20, 24, 244), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)
        name = getattr(self.npc, "name", "Gunsmith") or "Gunsmith"
        title = self.font.render("GUNSMITH \u2014 %s" % name, True, TEXT)
        screen.blit(title, (panel.centerx - title.get_width() // 2, panel.top + 18))
        for p, r in rows:
            selected = getattr(self.npc, "gunsmith_product", None) == p["id"]
            hovered = self.hover == p["id"]
            pygame.draw.rect(screen, (58, 104, 62) if (hovered or selected) else (44, 46, 52),
                             r, border_radius=8)
            pygame.draw.rect(screen, ACCENT if (hovered or selected) else BORDER,
                             r, width=2, border_radius=8)
            icon = items.icon(p["id"], 40)
            screen.blit(icon, (r.left + 8, r.centery - 20))
            t = self.font.render(p["name"], True, TEXT)
            screen.blit(t, (r.left + 58, r.top + 4))
            recipe = "%d iron bars" % p["bars"]
            if p.get("amount", 1) > 1:
                recipe += "  \u2192  %d rounds" % p["amount"]
            desc = "%s   \u00b7   %s" % (recipe, self._time_str(p["seconds"]))
            d = self.font_small.render(desc, True, (176, 168, 152))
            screen.blit(d, (r.left + 58, r.top + 27))
        hint = self.font_small.render("Click a product to set what he makes",
                                      True, (140, 134, 122))
        screen.blit(hint, (panel.centerx - hint.get_width() // 2, panel.bottom - 24))


class SmithPanel:
    """Click a smith and choose what he makes: iron bars from ore, or iron
    gears from bars. Same shape as the gunsmith's panel."""

    def __init__(self, npc, g=None) -> None:
        self.npc = npc
        self.g = g
        self.hover = None
        self.font = pygame.font.SysFont("dejavusans", 20, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 14)
        self._researched = set()
        if g is not None:
            import research as _research
            for _id in ("industry", "reinforced_armor"):
                if _research.state(g, _id) == "done":
                    self._researched.add(_id)

    def _products(self):
        out = []
        for p in getattr(self.npc, "SMITH_PRODUCTS", ()):
            if p.get("needs") and p.get("needs") not in self._researched:
                continue
            out.append(p)
        return out

    def _rects(self, sw: int, sh: int):
        prods = self._products()
        w = 460
        h = 76 + len(prods) * 64 + 30
        x0, y0 = (sw - w) // 2, (sh - h) // 2
        panel = pygame.Rect(x0, y0, w, h)
        rows = []
        for i, p in enumerate(prods):
            rows.append((p, pygame.Rect(x0 + 16, y0 + 76 + i * 64, w - 32, 52)))
        return panel, rows

    @staticmethod
    def _time_str(sec: float) -> str:
        return "1 day" if sec >= 600.0 else "%d s" % int(sec)

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        panel, rows = self._rects(*surface.get_size())
        if event.type == pygame.MOUSEMOTION:
            self.hover = None
            for p, r in rows:
                if r.collidepoint(event.pos):
                    self.hover = p["id"]
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            for p, r in rows:
                if r.collidepoint(event.pos):
                    self.npc.smith_product = p["id"]
                    return "changed"
            if not panel.collidepoint(event.pos):
                return "close"
        elif event.type == pygame.KEYDOWN and event.key == pygame.K_ESCAPE:
            return "close"
        return None

    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, rows = self._rects(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 155))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (20, 20, 24, 244), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)
        name = getattr(self.npc, "name", "Smith") or "Smith"
        title = self.font.render("SMITH \u2014 %s" % name, True, TEXT)
        screen.blit(title, (panel.centerx - title.get_width() // 2, panel.top + 18))
        for p, r in rows:
            selected = getattr(self.npc, "smith_product", None) == p["id"]
            hovered = self.hover == p["id"]
            pygame.draw.rect(screen, (58, 104, 62) if (hovered or selected) else (44, 46, 52),
                             r, border_radius=8)
            pygame.draw.rect(screen, ACCENT if (hovered or selected) else BORDER,
                             r, width=2, border_radius=8)
            icon = items.icon(p["id"], 40)
            screen.blit(icon, (r.left + 8, r.centery - 20))
            t = self.font.render(p["name"], True, TEXT)
            screen.blit(t, (r.left + 58, r.top + 4))
            desc = "%s   \u00b7   %s" % (p["desc"], self._time_str(p["seconds"]))
            d = self.font_small.render(desc, True, (176, 168, 152))
            screen.blit(d, (r.left + 58, r.top + 27))
        hint = self.font_small.render("Click a product to set what he makes",
                                      True, (140, 134, 122))
        screen.blit(hint, (panel.centerx - hint.get_width() // 2, panel.bottom - 24))


class BarracksPanel:
    """At the barracks: buy a soldier for one reinforced armor, one rifle and
    thirty rounds. The button greys out until the player can afford it."""

    COST = (("reinforced_armor", 1), ("rifle", 1), ("ammo", 30))

    def __init__(self, g, barracks) -> None:
        self.g = g
        self.barracks = barracks
        self.hover = False
        self.font = pygame.font.SysFont("dejavusans", 20, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 14)

    def _affordable(self) -> bool:
        inv = getattr(self.g, "inventory", None)
        if inv is None:
            return False
        return all(inv.count_of(i) >= q for i, q in self.COST)

    def _rects(self, sw: int, sh: int):
        w, h = 460, 180
        x0, y0 = (sw - w) // 2, (sh - h) // 2
        panel = pygame.Rect(x0, y0, w, h)
        btn = pygame.Rect(x0 + 40, y0 + 96, w - 80, 48)
        return panel, btn

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        panel, btn = self._rects(*surface.get_size())
        if event.type == pygame.MOUSEMOTION:
            self.hover = btn.collidepoint(event.pos)
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            if btn.collidepoint(event.pos) and self._affordable():
                return "buy"
            if not panel.collidepoint(event.pos):
                return "close"
        elif event.type == pygame.KEYDOWN and event.key == pygame.K_ESCAPE:
            return "close"
        return None

    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, btn = self._rects(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 155))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (20, 20, 24, 244), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)
        title = self.font.render("BARRACKS", True, TEXT)
        screen.blit(title, (panel.centerx - title.get_width() // 2, panel.top + 16))
        cost = "1 reinforced armor  +  1 rifle  +  30 ammo"
        c = self.font_small.render(cost, True, (206, 184, 122))
        screen.blit(c, (panel.centerx - c.get_width() // 2, panel.top + 52))
        afford = self._affordable()
        pygame.draw.rect(screen, (58, 104, 62) if (afford and self.hover) else (44, 46, 52),
                         btn, border_radius=8)
        pygame.draw.rect(screen, ACCENT if afford else BORDER, btn, width=2, border_radius=8)
        label = "Buy soldier" if afford else "Need more materials"
        t = self.font.render(label, True, TEXT if afford else (140, 140, 148))
        screen.blit(t, (btn.centerx - t.get_width() // 2, btn.centery - t.get_height() // 2))


class HorsePanel:
    """A conquered horse: its saddle bags open like a chest, with a Send to
    ship button underneath -- and, once the Army is researched, a Soldier
    escort toggle."""

    def __init__(self, player_inv, horse, g=None) -> None:
        self.chest = ChestPanel(player_inv, horse._pack(),
                                top_label=getattr(horse, "name", "HORSE") or "HORSE")
        self.horse = horse
        self.hover = None
        self.font = pygame.font.SysFont("dejavusans", 16, bold=True)
        self.show_escort = False
        if g is not None:
            try:
                import research
                self.show_escort = research.state(g, "army") == "done"
            except Exception:
                pass

    def _buttons(self, sw: int, sh: int):
        w, h = 200, 42
        y = sh - 54
        if self.show_escort:
            send = pygame.Rect((sw - 2 * w - 12) // 2, y, w, h)
            escort = pygame.Rect(send.right + 12, y, w, h)
            return send, escort
        send = pygame.Rect((sw - w) // 2, y, w, h)
        return send, None

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        send, escort = self._buttons(*surface.get_size())
        if event.type == pygame.MOUSEMOTION:
            if send.collidepoint(event.pos):
                self.hover = "send"
            elif escort is not None and escort.collidepoint(event.pos):
                self.hover = "escort"
            else:
                self.hover = None
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            if send.collidepoint(event.pos):
                return "send"
            if escort is not None and escort.collidepoint(event.pos):
                return "escort"
        return self.chest.handle_event(event)

    def draw(self, screen: pygame.Surface) -> None:
        self.chest.draw(screen)
        sw, sh = screen.get_size()
        send, escort = self._buttons(sw, sh)
        buttons = [("Send to ship", "send", send)]
        if escort is not None:
            on = bool(getattr(self.horse, "escort", False))
            buttons.append(("Soldier: ON" if on else "Soldier: OFF", "escort", escort))
        for label, key, rect in buttons:
            hovered = self.hover == key
            pygame.draw.rect(screen, (58, 104, 62) if hovered else (44, 46, 52),
                             rect, border_radius=8)
            pygame.draw.rect(screen, ACCENT if hovered else BORDER, rect, width=2,
                             border_radius=8)
            t = self.font.render(label, True, TEXT)
            screen.blit(t, (rect.centerx - t.get_width() // 2,
                            rect.centery - t.get_height() // 2))


class ShipMarketPanel:
    """THE FREE MARKET: sell manufactured goods out of the ship's hold.

    Left: the player's pack (top) and the ship's hold (bottom), dragged
    between like a chest. Right: the sellable goods with their mid-grade
    prices; click one to open its price history and sell it."""

    COLS = 8
    PLAYER_ROWS = 4
    HOLD_ROWS = 4

    def __init__(self, g, player_inv, hold_inv) -> None:
        self.g = g
        self.player = player_inv
        self.hold = hold_inv
        self.held = None
        self.held_from = None
        self.selected = 0
        self.hover = None
        self.scroll = 0
        self._goods_view = None
        self.font = pygame.font.SysFont("dejavusans", 18, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 14, bold=True)
        self.font_tiny = pygame.font.SysFont("dejavusans", 11)

    def _goods(self):
        import market
        return list(market.sellable(self.g))

    def _layout(self, sw, sh):
        slot, pad, cols = 36, 4, self.COLS
        grid_w = cols * slot + (cols + 1) * pad
        lx, ly = 16, 40
        player_rects = []
        y = ly + 28
        for r in range(self.PLAYER_ROWS):
            for c in range(cols):
                player_rects.append(pygame.Rect(lx + pad + c * (slot + pad),
                                                y + pad + r * (slot + pad), slot, slot))
        player_h = self.PLAYER_ROWS * slot + (self.PLAYER_ROWS + 1) * pad
        hold_y = y + player_h + 30
        hold_rects = []
        for r in range(self.HOLD_ROWS):
            for c in range(cols):
                hold_rects.append(pygame.Rect(lx + pad + c * (slot + pad),
                                              hold_y + pad + r * (slot + pad), slot, slot))
        hold_h = self.HOLD_ROWS * slot + (self.HOLD_ROWS + 1) * pad
        rx = lx + grid_w + 20
        rw = max(200, sw - rx - 16)
        gy = ly + 28
        # The market list is a fixed viewport with its own scroll.  It used
        # to grow straight down the screen, so half the sellable goods (and
        # the sell button) were outside the window.
        hist_h = 140
        sell_h = 40
        rows = max(2, (sh - gy - hist_h - sell_h - 38) // 52)
        goods = self._goods()
        self.scroll = max(0, min(max(0, len(goods) - rows), int(self.scroll)))
        self._goods_rows = rows
        self._goods_view = pygame.Rect(rx, gy, rw, rows * 52 - 6)
        goods_rects = [pygame.Rect(rx, gy + (i - self.scroll) * 52, rw, 46)
                       for i in range(len(goods))]
        hist = pygame.Rect(rx, gy + rows * 52 + 8, rw, hist_h)
        sell = pygame.Rect(rx + rw // 2 - 90, hist.bottom + 10, 180, sell_h)
        return (lx, ly, player_rects, hold_rects, y, hold_y, rx, rw,
                goods_rects, hist, sell)

    def _slot_at(self, pos):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        (_lx, _ly, pr, hr, _y, _hy, _rx, _rw, gr, _hist, _sell) = self._layout(*surface.get_size())
        for i, r in enumerate(pr):
            if r.collidepoint(pos):
                return ("player", i)
        for i, r in enumerate(hr):
            if r.collidepoint(pos):
                return ("hold", i)
        return None

    def _good_at(self, pos):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        (_lx, _ly, pr, hr, _y, _hy, _rx, _rw, gr, _hist, _sell) = self._layout(*surface.get_size())
        view = getattr(self, "_goods_view", None)
        if view is not None and not view.collidepoint(pos):
            return None
        for i, r in enumerate(gr):
            if view is not None and not view.colliderect(r):
                continue
            if r.collidepoint(pos):
                return i
        return None

    def _sell_rect(self):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        return self._layout(*surface.get_size())[10]

    def handle_event(self, event):
        if event.type == pygame.MOUSEWHEEL:
            self.scroll -= int(event.y)
            surface = pygame.display.get_surface()
            if surface is not None:
                self._layout(*surface.get_size())
            return None
        if event.type == pygame.MOUSEMOTION:
            self.hover = event.pos
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            gi = self._good_at(event.pos)
            if gi is not None:
                self.selected = gi
                return None
            sell = self._sell_rect()
            if sell is not None and sell.collidepoint(event.pos):
                self._sell_selected()
                return None
            hit = self._slot_at(event.pos)
            if hit is None:
                return None
            which, index = hit
            inv = self.player if which == "player" else self.hold
            was_empty = self.held is None
            self.held, inv.slots[index] = _place_left(self.held, inv.slots[index])
            if was_empty and self.held is not None:
                self.held_from = hit
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 3:
            hit = self._slot_at(event.pos)
            if hit is None:
                return None
            which, index = hit
            inv = self.player if which == "player" else self.hold
            self.held, inv.slots[index] = _place_right(self.held, inv.slots[index])
        elif event.type == pygame.MOUSEBUTTONUP and event.button == 1:
            if self.held is None:
                return None
            hit = self._slot_at(event.pos)
            if hit is not None:
                which, index = hit
                inv = self.player if which == "player" else self.hold
                self.held, inv.slots[index] = _place_left(self.held, inv.slots[index])
            else:
                self._return_held()
        return None

    def _return_held(self):
        if self.held is None:
            return
        if self.held_from is not None:
            which, index = self.held_from
            inv = self.player if which == "player" else self.hold
            if 0 <= index < inv.capacity and inv.slots[index] is None:
                inv.slots[index] = self.held
                self.held = None
                self.held_from = None
                return
        for inv in (self.player, self.hold):
            slot = inv._first_empty()
            if slot is not None:
                inv.slots[slot] = self.held
                self.held = None
                self.held_from = None
                return

    def _hold_count(self, good):
        return self.hold.count_of(good)

    def _sell_selected(self):
        import market
        good = self._goods()[self.selected]
        base = self.g.market["base"].get(good, market.spec(good)[0])
        coin = 0.0
        for i, stack in enumerate(list(self.hold.slots)):
            if stack is None or stack.defn.id != good:
                continue
            grade = stack.quality if stack.defn.quality is not None else market.MID_GRADE
            coin += market.sell_value(self.g, good, stack.count, grade,
                                      genetics=getattr(stack, "genetics", None))
            self.hold.slots[i] = None
        if coin > 0.0:
            self.player.add("coin", int(round(coin)))
            sound.play("coin")
            try:
                self.g.toast("Sold %s for %d coin" % (good, int(round(coin))))
            except Exception:
                pass

    def close(self):
        self._return_held()

    def draw(self, screen):
        sw, sh = screen.get_size()
        import market
        (lx, ly, pr, hr, py, hy, rx, rw, gr, hist_rect, sell) = self._layout(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 170))
        screen.blit(shade, (0, 0))
        board = pygame.Surface((sw - 24, sh - 40), pygame.SRCALPHA)
        pygame.draw.rect(board, (22, 20, 18, 244), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, (12, 20))
        # titles
        for label, yy in (("YOUR PACK", py - 24), ("SHIP HOLD", hy - 24)):
            t = self.font_small.render(label, True, (226, 200, 150))
            screen.blit(t, (lx + 4, yy))
        # left inventories
        for which, rects, inv in (("player", pr, self.player), ("hold", hr, self.hold)):
            for i, rect in enumerate(rects):
                stack = inv.slots[i] if i < inv.capacity else None
                hovered = self.hover is not None and rect.collidepoint(self.hover)
                pygame.draw.rect(screen, SLOT, rect, border_radius=5)
                pygame.draw.rect(screen, ACCENT if hovered else BORDER, rect, width=2, border_radius=5)
                if stack is not None:
                    ic = items.icon_for(stack, rect.width - 10)
                    screen.blit(ic, (rect.centerx - ic.get_width() // 2,
                                     rect.centery - ic.get_height() // 2))
                    if stack.defn.stackable and stack.count > 1:
                        c = self.font_tiny.render(str(stack.count), True, TEXT)
                        screen.blit(c, (rect.right - c.get_width() - 2, rect.bottom - c.get_height() - 1))
                    _draw_quality(screen, rect, stack, self.font_tiny)
        if self.hover is not None:
            for _which, _rects, _inv in (("player", pr, self.player),
                                         ("hold", hr, self.hold)):
                for _i, _rect in enumerate(_rects):
                    if _rect.collidepoint(self.hover):
                        try:
                            import itemstory
                            itemstory.draw_tooltip(screen, _inv.slots[_i],
                                                    pygame.mouse.get_pos(),
                                                    self.font_tiny)
                        except Exception:
                            pass
                        break
        # right goods list -- clipped to its own scroll viewport
        t = self.font.render("THE MARKET", True, (238, 224, 190))
        screen.blit(t, (rx + 4, ly))
        view = getattr(self, "_goods_view", None)
        if view is not None:
            screen.set_clip(view)
        for i, good in enumerate(self._goods()):
            rect = gr[i]
            if view is not None and not view.colliderect(rect):
                continue
            base = self.g.market["base"].get(good, market.spec(good)[0])
            hist = self.g.market["history"].get(good, [base])
            trend = ""
            if len(hist) >= 2:
                trend = " \u25b2" if hist[-1] > hist[-2] else (" \u25bc" if hist[-1] < hist[-2] else "")
            hovered = self.hover is not None and rect.collidepoint(self.hover)
            sel = (i == self.selected)
            pygame.draw.rect(screen, (54, 46, 38) if (sel or hovered) else (34, 34, 40),
                             rect, border_radius=7)
            pygame.draw.rect(screen, ACCENT if sel else BORDER, rect, width=2, border_radius=7)
            ic = items.icon(good, 30)
            screen.blit(ic, (rect.left + 8, rect.centery - 15))
            nm = self.font_small.render(items.get(good).name if items.get(good) else good,
                                        True, (226, 214, 190))
            screen.blit(nm, (rect.left + 48, rect.top + 6))
            price = self.font_small.render("B: %d c per 10%s" % (market.per_ten(base), trend), True, (232, 200, 118))
            screen.blit(price, (rect.right - price.get_width() - 10, rect.top + 6))
            have = self._hold_count(good)
            hv = self.font_tiny.render("in hold: %d" % have, True, (150, 146, 134))
            screen.blit(hv, (rect.left + 48, rect.bottom - 18))
        if view is not None:
            screen.set_clip(None)
            # scrollbar / hint
            if len(self._goods()) > self._goods_rows:
                bar = pygame.Rect(view.right - 6, view.top, 4, view.height)
                pygame.draw.rect(screen, (46, 42, 38), bar, border_radius=2)
                frac = self._goods_rows / float(len(self._goods()))
                knob_h = max(16, int(bar.height * frac))
                max_scroll = max(1, len(self._goods()) - self._goods_rows)
                knob_y = bar.top + int((bar.height - knob_h) * self.scroll / max_scroll)
                pygame.draw.rect(screen, ACCENT, (bar.x, knob_y, bar.w, knob_h),
                                 border_radius=2)
                hint = self.font_tiny.render("wheel: scroll", True, (174, 164, 144))
                screen.blit(hint, (view.right - hint.get_width() - 14, view.top + 2))
        # price history for the selected good
        good = self._goods()[self.selected]
        base = self.g.market["base"].get(good, market.spec(good)[0])
        hist = self.g.market["history"].get(good, [base])
        pygame.draw.rect(screen, (30, 28, 32), hist_rect, border_radius=7)
        pygame.draw.rect(screen, BORDER, hist_rect, 2, border_radius=7)
        hd = self.font_small.render("%s price history (mid-grade)" % good, True, (206, 184, 122))
        screen.blit(hd, (hist_rect.left + 8, hist_rect.top + 4))
        # sparkline
        if len(hist) >= 2:
            lo, hi = min(hist), max(hist)
            span = (hi - lo) or 1.0
            pts = []
            for k, p in enumerate(hist):
                x = hist_rect.left + 6 + k * (hist_rect.width - 12) / (len(hist) - 1)
                y = hist_rect.bottom - 10 - (p - lo) / span * (hist_rect.height - 34)
                pts.append((int(x), int(y)))
            if len(pts) > 1:
                pygame.draw.lines(screen, (120, 200, 150), False, pts, 2)
            cur = self.font_small.render("now %d c per 10" % market.per_ten(base), True, (232, 200, 118))
            screen.blit(cur, (hist_rect.left + 8, hist_rect.bottom - 24))
        # sell button
        n = self._hold_count(good)
        hovered = self.hover is not None and sell.collidepoint(self.hover)
        pygame.draw.rect(screen, (58, 104, 62) if hovered else (44, 46, 52), sell, border_radius=8)
        pygame.draw.rect(screen, ACCENT if hovered else BORDER, sell, width=2, border_radius=8)
        s = self.font_small.render("Sell all (%d)" % n, True, TEXT)
        screen.blit(s, (sell.centerx - s.get_width() // 2, sell.centery - s.get_height() // 2))
        # held stack follows the mouse
        if self.held is not None:
            mx, my = pygame.mouse.get_pos()
            ic = items.icon_for(self.held, 30)
            screen.blit(ic, (mx - 15, my - 15))


class ResearchPanel:
    """THE RESEARCH TREE: a full-screen, pannable, zoomable card tree.

    Left-click a card to select it; right- or middle-drag to pan the tree;
    the mouse wheel zooms in and out toward the cursor. A Research button
    appears at the bottom for a selected, affordable card."""

    def __init__(self, g) -> None:
        self.g = g
        self.selected = None
        self.hover = None
        self.cam_x = 0.0
        self.cam_y = 0.0
        self.zoom = 1.0
        self._pan = None
        self.SS = 2.0                 # supersample: render at 2x, then scale down
        self.font = pygame.font.SysFont("dejavusans", 24, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 15, bold=True)
        self.font_tiny = pygame.font.SysFont("dejavusans", 12)
        self.font_btn = pygame.font.SysFont("dejavusans", 17, bold=True)
        self.font_small_ss = pygame.font.SysFont("dejavusans", int(15 * self.SS), bold=True)
        self.font_tiny_ss = pygame.font.SysFont("dejavusans", int(12 * self.SS))

    def _cards(self):
        import research
        return research.CARDS

    def _world_rects(self):
        cards = self._cards()
        cw, ch, gap = 440, 124, 30
        y0 = -260
        row = ch + gap
        # (center_x, top_y) for each card, in CARDS order
        centers = [
            (0, y0),
            (0, y0 + row),
            (0, y0 + 2 * row),
            (-480, y0 + 3 * row),       # gunsmithing (left branch)
            (480, y0 + 3 * row),        # industry (right branch)
            (-480, y0 + 4 * row),       # two-shot
            (220, y0 + 4 * row),        # textiles (industry's left child)
            (740, y0 + 4 * row),        # spice sauces (industry's right child)
            (220, y0 + 5 * row),        # reinforced armor (under textiles)
            (-480, y0 + 5 * row),       # rifle (under two-shot)
            (-130, y0 + 6 * row),       # army (merges rifle + reinforced armor)
        ]
        rects = []
        for i in range(min(len(cards), len(centers))):
            cx, cy = centers[i]
            rects.append(pygame.Rect(cx - cw // 2, cy, cw, ch))
        return rects

    def _world_of(self, sx, sy, sw, sh):
        return ((sx - sw / 2) / self.zoom + self.cam_x,
                (sy - sh / 2) / self.zoom + self.cam_y)

    def _wrap(self, text, font, maxw):
        lines = []
        cur = ""
        for w in text.split():
            t = (cur + " " + w).strip()
            if not cur or font.size(t)[0] <= maxw:
                cur = t
            else:
                lines.append(cur)
                cur = w
        if cur:
            lines.append(cur)
        return lines

    def _render_world(self):
        import research
        S = self.SS
        rects = self._world_rects()
        x0 = min(r.left for r in rects) - 80
        x1 = max(r.right for r in rects) + 80
        y0 = min(r.top for r in rects) - 80
        y1 = max(r.bottom for r in rects) + 80
        w, h = int((x1 - x0) * S), int((y1 - y0) * S)
        surf = pygame.Surface((w, h), pygame.SRCALPHA)

        def X(wx):
            return int(round((wx - x0) * S))
        def Y(wy):
            return int(round((wy - y0) * S))

        # lines: trunk, then a straight split into the branches
        lw = max(1, int(2 * S))
        for i in range(2):                      # trunk 0 -> 1 -> 2
            x = rects[i].centerx
            pygame.draw.line(surf, (96, 96, 108), (X(x), Y(rects[i].bottom)),
                             (X(x), Y(rects[i + 1].top)), lw)
            pygame.draw.circle(surf, (96, 96, 108), (X(x), Y(rects[i + 1].top)), int(3 * S))
        if len(rects) > 3:
            trunk = rects[2]
            left = rects[3]
            right = rects[4] if len(rects) > 4 else None
            mid_y = trunk.bottom + (left.top - trunk.bottom) // 2
            pygame.draw.line(surf, (96, 96, 108), (X(trunk.centerx), Y(trunk.bottom)),
                             (X(trunk.centerx), Y(mid_y)), lw)
            if right is not None:
                pygame.draw.line(surf, (96, 96, 108), (X(left.centerx), Y(mid_y)),
                                 (X(right.centerx), Y(mid_y)), lw)
                pygame.draw.line(surf, (96, 96, 108), (X(right.centerx), Y(mid_y)),
                                 (X(right.centerx), Y(right.top)), lw)
            pygame.draw.line(surf, (96, 96, 108), (X(left.centerx), Y(mid_y)),
                             (X(left.centerx), Y(left.top)), lw)
            for rr in (left, right):
                if rr is not None:
                    pygame.draw.circle(surf, (96, 96, 108), (X(rr.centerx), Y(rr.top)), int(3 * S))
        # gunsmithing -> two-shot
        if len(rects) > 5:
            pygame.draw.line(surf, (96, 96, 108), (X(rects[3].centerx), Y(rects[3].bottom)),
                             (X(rects[3].centerx), Y(rects[5].top)), lw)
            pygame.draw.circle(surf, (96, 96, 108), (X(rects[3].centerx), Y(rects[5].top)), int(3 * S))
        # industry -> textiles + spice sauces
        if len(rects) > 7:
            ind = rects[4]
            t6 = rects[6]
            t7 = rects[7]
            mid_y2 = ind.bottom + (t6.top - ind.bottom) // 2
            pygame.draw.line(surf, (96, 96, 108), (X(ind.centerx), Y(ind.bottom)),
                             (X(ind.centerx), Y(mid_y2)), lw)
            pygame.draw.line(surf, (96, 96, 108), (X(t6.centerx), Y(mid_y2)),
                             (X(t7.centerx), Y(mid_y2)), lw)
            pygame.draw.line(surf, (96, 96, 108), (X(t6.centerx), Y(mid_y2)),
                             (X(t6.centerx), Y(t6.top)), lw)
            pygame.draw.line(surf, (96, 96, 108), (X(t7.centerx), Y(mid_y2)),
                             (X(t7.centerx), Y(t7.top)), lw)
            for rr in (t6, t7):
                pygame.draw.circle(surf, (96, 96, 108), (X(rr.centerx), Y(rr.top)), int(3 * S))
        # textiles -> reinforced armor
        if len(rects) > 8:
            pygame.draw.line(surf, (96, 96, 108), (X(rects[6].centerx), Y(rects[6].bottom)),
                             (X(rects[6].centerx), Y(rects[8].top)), lw)
            pygame.draw.circle(surf, (96, 96, 108), (X(rects[6].centerx), Y(rects[8].top)), int(3 * S))
        # two-shot -> rifle
        if len(rects) > 9:
            pygame.draw.line(surf, (96, 96, 108), (X(rects[5].centerx), Y(rects[5].bottom)),
                             (X(rects[5].centerx), Y(rects[9].top)), lw)
            pygame.draw.circle(surf, (96, 96, 108), (X(rects[5].centerx), Y(rects[9].top)), int(3 * S))
        # rifle + reinforced armor merge into army
        if len(rects) > 10:
            rifle = rects[9]
            armor = rects[8]
            army = rects[10]
            mid_y3 = rifle.bottom + (army.top - rifle.bottom) // 2
            pygame.draw.line(surf, (96, 96, 108), (X(rifle.centerx), Y(rifle.bottom)),
                             (X(rifle.centerx), Y(mid_y3)), lw)
            pygame.draw.line(surf, (96, 96, 108), (X(armor.centerx), Y(armor.bottom)),
                             (X(armor.centerx), Y(mid_y3)), lw)
            pygame.draw.line(surf, (96, 96, 108), (X(rifle.centerx), Y(mid_y3)),
                             (X(armor.centerx), Y(mid_y3)), lw)
            pygame.draw.line(surf, (96, 96, 108), (X(army.centerx), Y(mid_y3)),
                             (X(army.centerx), Y(army.top)), lw)
            pygame.draw.circle(surf, (96, 96, 108), (X(army.centerx), Y(army.top)), int(3 * S))

        coin_icon = items.icon("coin", int(16 * S))
        for i, card in enumerate(self._cards()):
            r = rects[i]
            rr = pygame.Rect(X(r.left), Y(r.top), int(r.w * S), int(r.h * S))
            st = research.state(self.g, card["id"])
            sel = (i == self.selected)
            if sel:
                bg = (30, 52, 96)
            elif st == "done":
                bg = (24, 62, 42)
            elif st == "shadow":
                bg = (26, 26, 30)
            else:
                bg = (34, 34, 40)
            pygame.draw.rect(surf, bg, rr, border_radius=int(10 * S))
            pygame.draw.rect(surf, ACCENT if sel else BORDER, rr, width=int(2 * S),
                             border_radius=int(10 * S))
            ic = items.icon(card["icon"], int(44 * S))
            surf.blit(ic, (rr.left + int(14 * S), rr.top + int(14 * S)))
            nm = self.font_small_ss.render(card["name"], True, (226, 214, 190))
            surf.blit(nm, (rr.left + int(66 * S), rr.top + int(12 * S)))
            cx = rr.left + int(66 * S)
            cy = rr.top + int(40 * S)
            if card.get("cost", 0) > 0:
                surf.blit(coin_icon, (cx, cy))
                ccost = self.font_small_ss.render(str(card["cost"]), True, (232, 200, 118))
                surf.blit(ccost, (cx + int(20 * S), cy))
                cx += int(20 * S) + ccost.get_width() + int(16 * S)
            pts = self.font_tiny_ss.render("%d research points" % card.get("points", 0),
                                           True, (150, 150, 160))
            surf.blit(pts, (cx, cy + int(4 * S)))
            if st == "done":
                st_txt = self.font_tiny_ss.render("Researched", True, (150, 224, 150))
            elif st == "shadow":
                req = card.get("requires")
                if isinstance(req, str):
                    req = [req]
                req_names = [next((c["name"] for c in self._cards() if c["id"] == r), "?") for r in (req or [])]
                st_txt = self.font_tiny_ss.render("Requires %s" % " + ".join(req_names), True, (120, 120, 128))
            elif st == "researching":
                pts = int(getattr(self.g, "research_points", 0.0)) \
                    if getattr(self.g, "research_active", None) == card["id"] else 0
                st_txt = self.font_tiny_ss.render("Researching... %d/%d" % (pts, card.get("points", 0)),
                                                  True, (232, 200, 118))
            else:
                st_txt = self.font_tiny_ss.render("Locked", True, (150, 146, 134))
            surf.blit(st_txt, (rr.right - st_txt.get_width() - int(14 * S), rr.top + int(14 * S)))
            lines = self._wrap(card["desc"], self.font_tiny_ss, int((r.w - 40) * S))
            ly = rr.bottom - len(lines) * int(15 * S) - int(10 * S)
            for ln in lines:
                dt = self.font_tiny_ss.render(ln, True, (196, 188, 172))
                surf.blit(dt, (rr.left + int(20 * S), ly))
                ly += int(15 * S)
        return surf, x0, y0

    def _button(self, sw, sh):
        return pygame.Rect(sw // 2 - 100, sh - 92, 200, 50)

    def _fund_button(self, sw, sh):
        return pygame.Rect(sw // 2 - 330, sh - 92, 210, 50)

    def _research(self):
        if self.selected is None:
            return
        import research
        card = self._cards()[self.selected]
        st = research.state(self.g, card["id"])
        if st == "locked":
            if research.start(self.g, card):
                try:
                    self.g.toast("Researching %s..." % card["name"])
                except Exception:
                    pass
            else:
                _r = research.researcher(self.g)
                try:
                    if _r is None:
                        self.g.toast("No researcher assigned to a bench")
                    else:
                        self.g.toast("Researcher needs %d coin (has %d)"
                                     % (int(card["cost"]),
                                        int(getattr(_r, "coins", 0) or 0)))
                except Exception:
                    pass

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        sw, sh = surface.get_size()
        if event.type == pygame.MOUSEWHEEL:
            mx, my = pygame.mouse.get_pos()
            wx, wy = self._world_of(mx, my, sw, sh)
            self.zoom = max(0.3, min(3.0, self.zoom * (1.15 ** event.y)))
            self.cam_x = wx - (mx - sw / 2) / self.zoom
            self.cam_y = wy - (my - sh / 2) / self.zoom
            return None
        if event.type == pygame.KEYDOWN:
            # WASD is handled every frame in draw() (hold to keep moving).
            pass
        if event.type == pygame.MOUSEBUTTONDOWN and event.button in (2, 3):
            self._pan = (event.pos[0], event.pos[1], self.cam_x, self.cam_y)
            return None
        if event.type == pygame.MOUSEBUTTONUP and event.button in (2, 3):
            self._pan = None
            return None
        if event.type == pygame.MOUSEMOTION:
            if self._pan is not None:
                mx, my = event.pos
                px, py, pcx, pcy = self._pan
                self.cam_x = pcx - (mx - px) / self.zoom
                self.cam_y = pcy - (my - py) / self.zoom
            self.hover = event.pos
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            wx, wy = self._world_of(event.pos[0], event.pos[1], sw, sh)
            for i, wr in enumerate(self._world_rects()):
                if wr.collidepoint(wx, wy):
                    self.selected = i
                    # Selecting the next locked research is the commit: if
                    # the assigned researcher already holds the coin, it is
                    # consumed immediately.
                    try:
                        card = self._cards()[i]
                        if research.state(self.g, card["id"]) == "locked":
                            if research.start(self.g, card):
                                self.g.toast("Researching %s..." % card["name"])
                    except Exception:
                        pass
                    return None
            if self._fund_button(sw, sh).collidepoint(event.pos):
                if self.selected is not None:
                    import research as _research
                    card = self._cards()[self.selected]
                    if _research.fund(self.g, card):
                        self.g.toast("Researcher funded: %d coin" % int(card["cost"]))
                        if _research.start(self.g, card):
                            self.g.toast("Researching %s..." % card["name"])
                    else:
                        self.g.toast("Need %d coin in your pack" % int(card["cost"]))
                return None
            if self._button(sw, sh).collidepoint(event.pos):
                self._research()
                return None
        return None

    def draw(self, screen):
        sw, sh = screen.get_size()
        import research
        # SLIDING WASD: held keys keep the camera moving, scaled by zoom.
        import time as _time
        _now = _time.time()
        _dt = max(0.0, min(0.1, _now - getattr(self, "_last_t", _now)))
        self._last_t = _now
        _step = 420.0 * _dt / self.zoom
        _keys = pygame.key.get_pressed()
        if _keys[pygame.K_w]:
            self.cam_y -= _step
        if _keys[pygame.K_s]:
            self.cam_y += _step
        if _keys[pygame.K_a]:
            self.cam_x -= _step
        if _keys[pygame.K_d]:
            self.cam_x += _step
        screen.fill((16, 16, 20))
        t = self.font.render("RESEARCH", True, (238, 224, 190))
        screen.blit(t, (sw // 2 - t.get_width() // 2, 28))
        surf, x0, y0 = self._render_world()
        sx0 = int((x0 - self.cam_x) * self.zoom + sw / 2)
        sy0 = int((y0 - self.cam_y) * self.zoom + sh / 2)
        scale = self.zoom / self.SS
        if abs(scale - 1.0) > 1e-3:
            w = max(1, int(surf.get_width() * scale))
            h = max(1, int(surf.get_height() * scale))
            surf = pygame.transform.smoothscale(surf, (w, h))
        screen.blit(surf, (sx0, sy0))
        if self.selected is not None:
            card = self._cards()[self.selected]
            st = research.state(self.g, card["id"])
            if st == "locked":
                btn = self._button(sw, sh)
                hovered = self.hover is not None and btn.collidepoint(self.hover)
                pygame.draw.rect(screen, (58, 104, 62) if hovered else (44, 46, 52),
                                 btn, border_radius=8)
                pygame.draw.rect(screen, ACCENT if hovered else BORDER, btn, width=2,
                                 border_radius=8)
                s = self.font_btn.render("Research", True, TEXT)
                screen.blit(s, (btn.centerx - s.get_width() // 2,
                                btn.centery - s.get_height() // 2))
                fb = self._fund_button(sw, sh)
                fh = self.hover is not None and fb.collidepoint(self.hover)
                pygame.draw.rect(screen, (72, 62, 42) if fh else (44, 46, 52),
                                 fb, border_radius=8)
                pygame.draw.rect(screen, ACCENT if fh else BORDER, fb, width=2,
                                 border_radius=8)
                ft = self.font_btn.render("Fund researcher", True, TEXT)
                screen.blit(ft, (fb.centerx - ft.get_width() // 2,
                                 fb.centery - ft.get_height() // 2))
                _r = research.researcher(self.g)
                _coins = int(getattr(_r, "coins", 0) or 0) if _r is not None else 0
                info = ("Researcher: %d coin  /  needs %d"
                        % (_coins, int(card["cost"])) if _r is not None else
                        "No researcher assigned to a bench")
                it = self.font_small.render(info, True,
                                            (196, 226, 168) if _r is not None
                                            else (210, 120, 100))
                screen.blit(it, (sw // 2 - it.get_width() // 2, sh - 126))
class PauseMenu:
    """Escape menu: resume, options, respawn, or exit.

    The options page is the same master-sound and fullscreen controls as the
    main menu, but applies them to the running game immediately.
    """

    def __init__(self, fullscreen: bool = False, set_fullscreen=None) -> None:
        self.page = "main"
        self.hover = None
        self.fullscreen = bool(fullscreen)
        self.set_fullscreen = set_fullscreen
        self.volume = sound.get_volume()
        self.drag = False
        self.font_title = pygame.font.SysFont("dejavusans", 26, bold=True)
        self.font_btn = pygame.font.SysFont("dejavusans", 16, bold=True)
        self.font_small = pygame.font.SysFont("dejavusans", 12, bold=True)

    def _rects(self, sw: int, sh: int):
        if self.page == "options":
            w, h = 360, 246
            x0, y0 = (sw - w) // 2, (sh - h) // 2
            panel = pygame.Rect(x0, y0, w, h)
            volume = pygame.Rect(x0 + 36, y0 + 68, w - 72, 40)
            full = pygame.Rect(x0 + 36, y0 + 116, w - 72, 40)
            back = pygame.Rect(x0 + 36, y0 + 174, w - 72, 40)
            return panel, (volume, full, back)
        w, h = 320, 292
        x0, y0 = (sw - w) // 2, (sh - h) // 2
        panel = pygame.Rect(x0, y0, w, h)
        resume = pygame.Rect(x0 + 40, y0 + 62, w - 80, 40)
        options = pygame.Rect(x0 + 40, y0 + 110, w - 80, 40)
        respawn = pygame.Rect(x0 + 40, y0 + 158, w - 80, 40)
        exit_r = pygame.Rect(x0 + 40, y0 + 206, w - 80, 40)
        return panel, (resume, options, respawn, exit_r)

    def _set_volume(self, x: float, rect: pygame.Rect) -> None:
        self.volume = max(0.0, min(1.0, (x - rect.left) / max(1, rect.width)))
        try:
            sound.set_volume(self.volume)
        except Exception:
            pass

    def handle_event(self, event):
        surface = pygame.display.get_surface()
        if surface is None:
            return None
        sw, sh = surface.get_size()
        _panel, rects = self._rects(sw, sh)
        if self.page == "options":
            volume, full, back = rects
            if event.type == pygame.MOUSEMOTION:
                self.hover = ("volume" if volume.collidepoint(event.pos)
                              else "fullscreen" if full.collidepoint(event.pos)
                              else "back" if back.collidepoint(event.pos) else None)
                if self.drag:
                    self._set_volume(event.pos[0], volume)
            elif event.type == pygame.MOUSEBUTTONUP and event.button == 1:
                self.drag = False
            elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
                if volume.collidepoint(event.pos):
                    self.drag = True
                    self._set_volume(event.pos[0], volume)
                elif full.collidepoint(event.pos):
                    self.fullscreen = not self.fullscreen
                    try:
                        if self.set_fullscreen is not None:
                            self.set_fullscreen(self.fullscreen)
                    except Exception:
                        pass
                elif back.collidepoint(event.pos):
                    return "back"
            elif event.type == pygame.KEYDOWN:
                if event.key == pygame.K_ESCAPE:
                    return "back"
            return None

        resume, options, respawn, exit_r = rects
        if event.type == pygame.MOUSEMOTION:
            self.hover = ("resume" if resume.collidepoint(event.pos)
                          else "options" if options.collidepoint(event.pos)
                          else "respawn" if respawn.collidepoint(event.pos)
                          else "exit" if exit_r.collidepoint(event.pos) else None)
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            if resume.collidepoint(event.pos):
                return "close"
            if options.collidepoint(event.pos):
                return "options"
            if respawn.collidepoint(event.pos):
                return "respawn"
            if exit_r.collidepoint(event.pos):
                return "exit"
        elif event.type == pygame.KEYDOWN:
            if event.key == pygame.K_ESCAPE:
                return "close"
            if event.key == pygame.K_o:
                return "options"
            if event.key == pygame.K_r:
                return "respawn"
            if event.key == pygame.K_q:
                return "exit"
        return None

    def draw(self, screen: pygame.Surface) -> None:
        sw, sh = screen.get_size()
        panel, rects = self._rects(sw, sh)
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 175))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (20, 20, 24, 246), board.get_rect(), border_radius=12)
        pygame.draw.rect(board, BORDER, board.get_rect(), width=2, border_radius=12)
        screen.blit(board, panel.topleft)
        title_text = "OPTIONS" if self.page == "options" else "PAUSED"
        title = self.font_title.render(title_text, True, TEXT)
        screen.blit(title, (panel.centerx - title.get_width() // 2, panel.top + 14))
        if self.page == "options":
            volume, full, back = rects
            # master sound: dark track, filled to the current level
            pygame.draw.rect(screen, (46, 46, 52), volume, border_radius=8)
            fill = volume.copy()
            fill.width = max(0, int(volume.width * self.volume))
            pygame.draw.rect(screen, (86, 138, 74), fill, border_radius=8)
            pygame.draw.rect(screen, ACCENT if self.hover == "volume" else BORDER,
                             volume, width=2, border_radius=8)
            t = self.font_btn.render("MASTER SOUND: %d%%" % int(round(self.volume * 100)),
                                     True, TEXT)
            screen.blit(t, (volume.centerx - t.get_width() // 2,
                            volume.centery - t.get_height() // 2))
            pygame.draw.rect(screen, (46, 46, 52), full, border_radius=8)
            pygame.draw.rect(screen, ACCENT if self.hover == "fullscreen" else BORDER,
                             full, width=2, border_radius=8)
            t = self.font_btn.render("FULLSCREEN: %s" % ("YES" if self.fullscreen else "NO"),
                                     True, TEXT)
            screen.blit(t, (full.centerx - t.get_width() // 2,
                            full.centery - t.get_height() // 2))
            pygame.draw.rect(screen, (58, 54, 48), back, border_radius=8)
            pygame.draw.rect(screen, ACCENT if self.hover == "back" else BORDER,
                             back, width=2, border_radius=8)
            t = self.font_btn.render("BACK", True, TEXT)
            screen.blit(t, (back.centerx - t.get_width() // 2,
                            back.centery - t.get_height() // 2))
            hint = self.font_small.render("Changes apply immediately", True, DIM)
            screen.blit(hint, (panel.centerx - hint.get_width() // 2, panel.bottom - 22))
            return

        resume, options, respawn, exit_r = rects
        for rect, name, key, col in (
                (resume, "Resume", "resume", (58, 104, 62)),
                (options, "Options", "options", (58, 74, 104)),
                (respawn, "Respawn", "respawn", (96, 76, 48)),
                (exit_r, "Exit game", "exit", (124, 58, 58))):
            hovered = (self.hover == key)
            pygame.draw.rect(screen, tuple(min(255, c + 26) for c in col) if hovered
                             else col, rect, border_radius=8)
            pygame.draw.rect(screen, ACCENT if hovered else BORDER, rect,
                             width=2, border_radius=8)
            t = self.font_btn.render(name, True, TEXT)
            screen.blit(t, (rect.centerx - t.get_width() // 2,
                            rect.centery - t.get_height() // 2))
        hint = self.font_small.render("Esc to resume", True, DIM)
        screen.blit(hint, (panel.centerx - hint.get_width() // 2, panel.bottom - 22))

def draw_mood_bar(screen, x, y, w, h, value, target=None) -> None:
    """A readable mood bar: red -> amber -> green, with the target tick."""
    value = max(0.0, min(100.0, float(value)))
    pygame.draw.rect(screen, (20, 18, 16), (x, y, w, h), border_radius=4)
    pygame.draw.rect(screen, (74, 66, 54), (x, y, w, h), 1, border_radius=4)
    if value < 34.0:
        col = (196, 74, 62)
    elif value < 67.0:
        col = (204, 156, 58)
    else:
        col = (104, 170, 96)
    fill = int((w - 2) * value / 100.0)
    if fill > 0:
        pygame.draw.rect(screen, col, (x + 1, y + 1, fill, h - 2),
                         border_radius=3)
    if target is not None:
        tx = x + 1 + int((w - 2) * max(0.0, min(100.0, float(target))) / 100.0)
        pygame.draw.line(screen, (242, 232, 200), (tx, y - 2),
                         (tx, y + h + 2), 2)


class PersonaCard:
    """An RPG-style card beside the inventory/chest: a big portrait, name and
    occupation, and every skill as segmented level bars that are ALWAYS drawn."""

    W = 380
    _SKILLS = (("Axe", "axe", 0.0, 1.0, 8),
               ("Shooting", "shooting", 0.0, 1.0, 8),
               ("Farming", "farming", 0.0, 8.0, 8),
               ("Movement", "movement", 0.0, 1.0, 8),
               ("Research", "research", 1.0, 10.0, 9),
               ("Smithing", "smithing", 0.0, 8.0, 8))
    _ROLE = {"farmer": "Farmer", "warrior": "Warrior",
             "animal_handler": "Animal Handler", "logger": "Logger",
             "artisan": "Artisan", "researcher": "Researcher",
             "miner": "Miner", "smith": "Smith", "weaver": "Weaver",
             "spiceman": "Spiceman", "gunsmith": "Gunsmith",
             "doctor": "Doctor", "trader": "Trader",
             "soldier": "Soldier",
             "unemployed": "Unemployed"}

    def __init__(self):
        self.font_name = pygame.font.SysFont("dejavusans", 19, bold=True)
        self.font_occ = pygame.font.SysFont("dejavusans", 14, bold=True)
        self.font_skill = pygame.font.SysFont("dejavusans", 13, bold=True)
        self.portrait_size = 180

    def _occupation(self, subject) -> str:
        if (getattr(subject, "is_player", False)
                or getattr(getattr(subject, "skills", None), "is_player", False)):
            return "Settler"
        nr = getattr(subject, "native_role", None)
        if nr:
            return self._ROLE.get(nr, str(nr).title())
        try:
            return subject.occupation()
        except Exception:
            return "Unknown"

    def _portrait(self, subject) -> pygame.Surface:
        # Render the person 1:1 on a TRANSPARENT surface, then scale up crisp:
        # the card's own background shows through, so the sprite sits directly
        # on the card with no box around it.
        small = 72
        tmp = pygame.Surface((small, small), pygame.SRCALPHA)
        try:
            subject.draw(tmp, subject.x - small / 2.0, subject.y - small / 2.0)
        except Exception:
            pass
        return pygame.transform.scale(tmp, (self.portrait_size, self.portrait_size))

    def _level(self, val: float, lo: float, hi: float, bands: int) -> int:
        return max(0, min(bands, int((val - lo) / (hi - lo) * bands)))

    def _medical_lines(self, subject, g=None):
        """What the card may say about the mind, and nothing more.

        The mind is private until a doctor has given this person medicine.
        The first medicine is an examination: it sets mental_known and the
        record is then permanent.  No other screen is allowed to leak this.
        """
        if (getattr(subject, "is_player", False)
                or getattr(getattr(subject, "skills", None), "is_player", False)):
            if g is not None:
                try:
                    import player_mind as _pm
                    s = _pm.summary(g)
                    lines = [("PERSONALITY — THIS PLAYTHROUGH",
                              (190, 172, 128))]
                    for pos, neg, (letter, pct, total) in s["axes"]:
                        lines.append(("%s/%s  %3.0f%%   now %s"
                                      % (pos, neg, pct, letter),
                                      (216, 210, 196)))
                    lines.append(("Letters %s   started %s"
                                  % (s["letters"], s["start_type"]),
                                  (152, 196, 224)))
                    if s["line"]:
                        lines.append((s["line"], (166, 162, 154)))
                    return lines
                except Exception:
                    pass
            return [("PERSONALITY", (190, 172, 128)),
                    ("Your own record is always visible.", (160, 156, 148)),
                    ("Not tracked in this build yet.", (128, 124, 118))]
        try:
            import persona as _persona
            known = _persona.mental_known(subject)
        except Exception:
            known = (bool(getattr(subject, "mental_known", False))
                     or int(getattr(subject, "medicines_received", 0) or 0) > 0)
        if not known:
            # NO RECORD: only the observable mood, blurred to the nearest 20,
            # and the single strongest reason up and down.  Everything else
            # waits for the doctor.
            try:
                import mood as _mood
                _shown = _mood.observed_mood(subject)
                _pos, _neg = _mood.biggest_drivers(subject)
                _lines = [("MOOD — OBSERVED", (190, 172, 128)),
                          ("Mood about %.0f" % _shown, (216, 210, 196))]
                if _pos is not None:
                    _lines.append(("Better: %s %+.0f"
                                   % (_pos[0].title(), _pos[1]), (126, 184, 132)))
                if _neg is not None:
                    _lines.append(("Worse: %s %+.0f"
                                   % (_neg[0].title(), _neg[1]), (208, 112, 104)))
                _lines.append(("No medical record — mood only.",
                               (128, 124, 118)))
                return _lines
            except Exception:
                pass
            return [("MOOD — OBSERVED", (190, 172, 128)),
                    ("No medical record.", (160, 156, 148)),
                    ("A doctor has not examined this person.",
                     (128, 124, 118))]
        try:
            import mood as _mood
            summary = _mood.thought_summary(subject, limit=6)
        except Exception:
            summary = "none"
        traits = ", ".join(getattr(subject, "traits", ()) or ()) or "none"
        if len(traits) > 44:
            traits = traits[:41] + "..."
        typ = getattr(subject, "mbti", "") or "?"
        job = (getattr(subject, "job", None)
               or getattr(subject, "native_role", None) or "idle")
        fit = "neutral"
        try:
            import persona as _persona
            mult = _persona.work_mult(subject, job)
            if mult > 1.01:
                fit = "good fit (+%d%%)" % round((mult - 1.0) * 100)
            elif mult < 0.99:
                fit = "poor fit (%d%%)" % round((mult - 1.0) * 100)
        except Exception:
            pass
        if len(summary) > 46:
            summary = summary[:43] + "..."
        return [("MEDICAL RECORD", (190, 172, 128)),
                ("MBTI %s    Medicine %d"
                 % (typ, int(getattr(subject, "medicines_received", 0) or 0)),
                 (152, 196, 224)),
                ("Traits: %s" % traits, (216, 210, 196)),
                ("Mood %.0f / target %.0f   break: %s"
                 % (float(getattr(subject, "mood", 50.0)),
                    float(getattr(subject, "mood_target", 50.0)),
                    getattr(subject, "break_state", "normal")),
                 (216, 210, 196)),
                ("Thoughts: %s" % summary, (166, 162, 154)),
                ("Job: %s   %s" % (job, fit), (166, 162, 154))]

    def draw(self, screen: pygame.Surface, subject, panel_rect, g=None) -> None:
        sw, sh = screen.get_size()
        w = self.W
        gap = 16
        pad = 14
        row_h = 22
        med_h = 18
        name = getattr(subject, "name", "?") or "?"
        occ = self._occupation(subject)
        skills = getattr(subject, "skills", None)
        med_lines = self._medical_lines(subject, g)
        _is_player = (getattr(subject, "is_player", False)
                      or getattr(getattr(subject, "skills", None), "is_player", False))
        _bar_h = 0 if _is_player else 18
        h = (pad + self.portrait_size + 8 + 24 + 20 + 10
             + len(med_lines) * med_h + _bar_h
             + (len(self._SKILLS) * row_h if skills is not None else 0)
             + pad)
        # Aligned with the inventory panel: to its left, vertically centred.
        x = panel_rect.left - gap - w
        if x < 6:
            x = 6
        y = panel_rect.centery - h // 2
        y = max(6, min(sh - h - 6, y))
        board = pygame.Surface((w, h), pygame.SRCALPHA)
        pygame.draw.rect(board, (24, 22, 26, 248), board.get_rect(), border_radius=12)
        board.blit(self._portrait(subject), ((w - self.portrait_size) // 2, pad))
        yy = pad + self.portrait_size + 8
        nm = self.font_name.render(name, True, (238, 230, 214))
        board.blit(nm, ((w - nm.get_width()) // 2, yy))
        yy += 24
        ot = self.font_occ.render(occ, True, (190, 172, 128))
        board.blit(ot, ((w - ot.get_width()) // 2, yy))
        yy += 20 + 10
        for text, color in med_lines:
            img = self.font_skill.render(text, True, color)
            board.blit(img, (pad, yy))
            yy += med_h
        if not _is_player:
            try:
                import mood as _mood
                import persona as _persona
                _known = _persona.mental_known(subject)
                _val = (float(getattr(subject, "mood", 50.0)) if _known
                        else _mood.observed_mood(subject))
                _tgt = float(getattr(subject, "mood_target", 50.0)) if _known else None
                draw_mood_bar(board, pad, yy + 2, w - pad * 2, 12, _val, _tgt)
            except Exception:
                pass
            yy += 18
        if skills is not None:
            for label, attr, lo, hi, bands in self._SKILLS:
                val = float(getattr(skills, attr, 0.0) or 0.0)
                lvl = self._level(val, lo, hi, bands)
                lab = self.font_skill.render(label, True, (216, 210, 196))
                board.blit(lab, (pad, yy + 1))
                lv = self.font_skill.render("Lvl %d" % lvl, True, (240, 240, 244))
                board.blit(lv, (w - pad - lv.get_width(), yy + 1))
                yy += row_h
        screen.blit(board, (x, y))


class MindPanel:
    """The second tab of a person's window: mood and medical record."""

    def __init__(self):
        self.font_title = pygame.font.SysFont("dejavusans", 18, bold=True)
        self.font = pygame.font.SysFont("dejavusans", 13)

    def draw(self, screen, subject, panel_rect, g, persona_card) -> None:
        sw, sh = screen.get_size()
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 120))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel_rect.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (22, 20, 18, 244), board.get_rect(),
                         border_radius=12)
        pygame.draw.rect(board, (150, 118, 78), board.get_rect(), 2,
                         border_radius=12)
        screen.blit(board, panel_rect.topleft)
        title = "MIND — %s" % getattr(subject, "name", "?")
        screen.blit(self.font_title.render(title, True, (238, 224, 190)),
                    (panel_rect.left + 14, panel_rect.top + 12))
        y = panel_rect.top + 42
        lines = persona_card._medical_lines(subject, g)
        for text, color in lines:
            img = self.font.render(text, True, color)
            screen.blit(img, (panel_rect.left + 14, y))
            y += 19
        try:
            import mood as _mood
            import persona as _persona
            _known = _persona.mental_known(subject)
            _val = (float(getattr(subject, "mood", 50.0)) if _known
                    else _mood.observed_mood(subject))
            _tgt = float(getattr(subject, "mood_target", 50.0)) if _known else None
            draw_mood_bar(screen, panel_rect.left + 14, y + 4,
                          panel_rect.width - 28, 14, _val, _tgt)
        except Exception:
            pass


class RelationsPanel:
    """The third tab: who this person remembers, and how they feel."""

    def __init__(self):
        self.font_title = pygame.font.SysFont("dejavusans", 18, bold=True)
        self.font = pygame.font.SysFont("dejavusans", 13)

    def draw(self, screen, subject, panel_rect, g) -> None:
        sw, sh = screen.get_size()
        shade = pygame.Surface((sw, sh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 120))
        screen.blit(shade, (0, 0))
        board = pygame.Surface(panel_rect.size, pygame.SRCALPHA)
        pygame.draw.rect(board, (22, 20, 18, 244), board.get_rect(),
                         border_radius=12)
        pygame.draw.rect(board, (150, 118, 78), board.get_rect(), 2,
                         border_radius=12)
        screen.blit(board, panel_rect.topleft)
        screen.blit(self.font_title.render(
            "RELATIONS — %s" % getattr(subject, "name", "?"),
            True, (238, 224, 190)), (panel_rect.left + 14, panel_rect.top + 12))
        try:
            import relationships as _rel
            rows = _rel.summary(subject, limit=8)
        except Exception:
            rows = []
        y = panel_rect.top + 42
        if not rows:
            screen.blit(self.font.render("No social history yet.", True,
                                         (160, 156, 148)),
                        (panel_rect.left + 14, y))
            return
        for row in rows:
            label = row["label"]
            if label in ("Hated", "Disliked", "Feared"):
                col = (208, 112, 104)
            elif label in ("Trusted", "Liked"):
                col = (126, 184, 132)
            else:
                col = (206, 198, 178)
            text = ("%s — %s   like %+.0f  fear %.0f  respect %+.0f"
                    % (row["name"], label, row["affinity"], row["fear"],
                       row["respect"]))
            screen.blit(self.font.render(text, True, col),
                        (panel_rect.left + 14, y))
            y += 18
            if row.get("last_event"):
                ev = row["last_event"]
                if len(ev) > 54:
                    ev = ev[:51] + "..."
                screen.blit(self.font.render(
                    "   %s" % ev, True, (150, 146, 138)),
                    (panel_rect.left + 24, y))
                y += 16


class MarketPanel(ChestPanel):
    """THE MARKET STALL, OPENED LIKE A CHEST.

    Whatever is in it is on the market. Clicking moves a stack either way --
    your pack below, the counter above -- and that is the whole screen. There
    are no prices here, because prices are not a property of a shelf: they are
    what you and the man who makes the goods agreed on, and they are set in his
    dialogue (see dialogue.py, "What do you want for it?").

    One key remains: T, the stall's own switch. Shut, the goods stay on the
    counter and nobody buys, which is what a closed shop is.
    """

    def __init__(self, player_inv: Inventory, stall, slot: int = 40,
                 pad: int = 5) -> None:
        super().__init__(player_inv, stall.stock, slot=slot, pad=pad,
                         top_rows=4, top_label="MARKET")
        self.stall = stall
        self.font_note = pygame.font.SysFont("dejavusans", 12)

    def handle_event(self, event) -> None:
        # THERE IS NO pygame.K_T. A capital letter arrives as K_t with SHIFT
        # held, so asking for K_T raised AttributeError the first time a player
        # pressed T -- in the market screen, in the middle of a game.
        if event.type == pygame.KEYDOWN and event.key == pygame.K_t:
            self.stall.on = not bool(self.stall.on)
            try:
                plog.log("STALL", "trading" if self.stall.on else "SHUT")
            except Exception:
                pass
            return
        super().handle_event(event)

    def draw(self, screen: pygame.Surface) -> None:
        super().draw(screen)
        try:
            sw, sh = screen.get_size()
            panel, _top, _bot = self._layout(sw, sh)
            state = ("TRADING" if self.stall.on
                     else "SHUT -- nobody will buy")
            col = (176, 200, 176) if self.stall.on else (220, 130, 110)
            head = pygame.font.SysFont("dejavusans", 15, bold=True).render(
                state, True, col)
            screen.blit(head, (panel.centerx - head.get_width() // 2,
                               panel.top + 4))
            note = self.font_note.render(
                "everything on the counter is for sale   ·   "
                "prices are agreed with the man who makes it   ·   "
                "T to open or shut   ·   E to close",
                True, (150, 146, 134))
            screen.blit(note, (panel.centerx - note.get_width() // 2,
                               panel.bottom - 34))
        except Exception:
            pass


class FolderPanel:
    """A DEAD AGENT'S MAIL: TO, FROM, and what the news is.

    A scrollable page of messages, three to a page, with the page count in the
    corner and the folder's owner in the header -- because two folders in one
    rucksack are two different dead men.
    """

    PER_PAGE = 3

    def __init__(self, folder_id: str) -> None:
        self.fid = folder_id
        self.page = 0
        self.font_title = pygame.font.SysFont("dejavusans", 18, bold=True)
        self.font = pygame.font.SysFont("dejavusans", 15)
        self.font_small = pygame.font.SysFont("dejavusans", 13)
        self.font_tiny = pygame.font.SysFont("dejavusans", 11)

    # -- data --------------------------------------------------------------
    def _folder(self):
        return None

    def _pages(self) -> int:
        got = self._folder()
        n = len(got.get("msgs", ())) if got else 0
        return max(1, (n + self.PER_PAGE - 1) // self.PER_PAGE)

    def _wrap(self, text, font, width) -> list:
        lines, cur = [], ""
        for word in str(text).split():
            trial = (cur + " " + word).strip()
            if font.size(trial)[0] > width and cur:
                lines.append(cur)
                cur = word
            else:
                cur = trial
        if cur:
            lines.append(cur)
        return lines

    # -- input -------------------------------------------------------------
    def handle_event(self, event) -> bool:
        """True when the panel wants to close."""
        if event.type == pygame.KEYDOWN:
            if event.key in (pygame.K_ESCAPE, pygame.K_e, pygame.K_q):
                return True
            if event.key in (pygame.K_RIGHT, pygame.K_d, pygame.K_PAGEDOWN):
                self.page = min(self._pages() - 1, self.page + 1)
            elif event.key in (pygame.K_LEFT, pygame.K_a, pygame.K_PAGEUP):
                self.page = max(0, self.page - 1)
        elif event.type == pygame.MOUSEWHEEL:
            if event.y < 0:
                self.page = min(self._pages() - 1, self.page + 1)
            elif event.y > 0:
                self.page = max(0, self.page - 1)
        return False

    # -- drawing -----------------------------------------------------------
    def draw(self, screen: pygame.Surface) -> None:
        vw, vh = screen.get_size()
        w = min(760, vw - 80)
        h = min(560, vh - 80)
        panel = pygame.Rect(vw // 2 - w // 2, vh // 2 - h // 2, w, h)
        shade = pygame.Surface((vw, vh), pygame.SRCALPHA)
        shade.fill((0, 0, 0, 165))
        screen.blit(shade, (0, 0))
        pygame.draw.rect(screen, (22, 20, 18), panel, border_radius=10)
        pygame.draw.rect(screen, (154, 118, 78), panel, 2, border_radius=10)

        got = self._folder()
        to = (got or {}).get("to", "an agent")
        msgs = list((got or {}).get("msgs", ()))
        pages = self._pages()
        self.page = max(0, min(pages - 1, self.page))

        head = self.font_title.render("SECRET FOLDER", True, (226, 200, 150))
        screen.blit(head, (panel.x + 20, panel.y + 12))
        top = self.font.render("TO: %s" % to, True, (228, 218, 198))
        screen.blit(top, (panel.x + 20, panel.y + 38))
        count = self.font_small.render(
            "page %d / %d   --   %d message%s" % (self.page + 1, pages, len(msgs),
                                                  "" if len(msgs) == 1 else "s"),
            True, (170, 164, 150))
        screen.blit(count, (panel.right - 20 - count.get_width(), panel.y + 42))

        y = panel.y + 72
        chunk = msgs[self.page * self.PER_PAGE:(self.page + 1) * self.PER_PAGE]
        if not chunk:
            empty = self.font.render("Nothing. Whatever he knew is stale.",
                                     True, (176, 168, 152))
            screen.blit(empty, (panel.x + 20, y))
        for m in chunk:
            rule = pygame.Rect(panel.x + 16, y, w - 32, 1)
            pygame.draw.rect(screen, (70, 64, 54), rule)
            y += 8
            _from = "FROM: %s" % m.get("from", "?")
            if m.get("where"):
                _from += "  ·  at %s" % m.get("where")
            frm = self.font.render(_from, True, (206, 196, 172))
            screen.blit(frm, (panel.x + 20, y))
            _age = float(m.get("age", 0.0))
            _days = max(1, int(round(_age)))
            _when = ("today" if _age < 0.5 else
                     "%d day%s ago" % (_days, "" if _days == 1 else "s"))
            age = self.font_tiny.render(_when, True, (150, 144, 130))
            screen.blit(age, (panel.right - 20 - age.get_width(), y + 2))
            y += 22
            for line in self._wrap(m.get("text", ""), self.font, w - 60)[:6]:
                t = self.font.render(line, True, (232, 226, 210))
                screen.blit(t, (panel.x + 30, y))
                y += 20
            y += 10
            if y > panel.bottom - 60:
                break

        hint = self.font_tiny.render(
            "wheel or A / D to turn the page   ·   E or ESC to close",
            True, (140, 134, 122))
        screen.blit(hint, (panel.x + 20, panel.bottom - 26))
