#!/usr/bin/env python3
"""
Parametric CAD generator for Ender 3 S1 DeskHub Top Button Pod (Tasarim A).

Targets:
  - 3x 6x6x3.1 mm 4-pin SMD tactile switches (PCB-less press-fit pockets)
  - VOL- (left), VOL+ (left-center), AI Push-to-Talk (right)
  - Underside vaulted wire channels converging on a central top-drill chamber
  - Support-free FDM bed orientation for every exported STL
"""

from __future__ import annotations

import argparse
import math
import os
import struct
import sys
from pathlib import Path

import manifold3d as m3d
import numpy as np
from PIL import Image, ImageDraw, ImageFont

# ---------------------------------------------------------------------------
# Parametric Design Constants (mm)
# ---------------------------------------------------------------------------
POD_W = 136.0
POD_D = 30.0
TOP_SHELL_H = 10.5
WALL_T = 2.0
TOP_DECK_T = 2.6          # Z = 7.9 .. 10.5
CHAMFER_CORNER = 3.5      # 45 deg XY corner chamfer matching Ender 3 S1 case
CHAMFER_TOP_EDGE = 1.6    # 45 deg outer top perimeter chamfer

# Base geometry (nested inside top shell cavity)
CAVITY_CLEARANCE = 0.30   # radial gap between base perimeter and top inner wall
BASE_W = POD_W - 2 * (WALL_T + CAVITY_CLEARANCE)   # 131.4 mm
BASE_D = POD_D - 2 * (WALL_T + CAVITY_CLEARANCE)   # 25.4 mm
BASE_H = 7.5
BASE_PEDESTAL_Z = 3.2     # switch bottom rests solidly at Z = 3.2 mm

# Switch specs: 6x6x3.1 mm 4-pin SMD tactile switch
SW_POCKET_W = 6.35        # press-fit pocket for 6.0x6.0 mm body
SW_WALL_H = 2.0           # Z = 3.2 .. 5.2 (clears 5.7 mm switch shoulder)
SW_CRUSH_RIB = 0.16       # inward press-fit grip rib on +/-X walls
SW_ACTUATOR_TOP_Z = BASE_PEDESTAL_Z + 3.1  # 6.3 mm (cap underside rests here)

# 4-pin SMD gull-wing pin slots (two per Y side, keeping central body tab intact)
PIN_X_OFFSET = 2.25       # standard 4.5 mm center-to-center pin spacing
PIN_SLOT_W = 1.50
PIN_SLOT_Y_EXT = 2.65     # extends past pocket wall to cover ~9.2 mm SMD leg tips

# Wire channels (underside open at Z = 0, vaulted 45 deg roof)
FRONT_BUS_Y = 7.6         # Y = 6.0 .. 9.2
REAR_BUS_Y = 22.4         # Y = 20.8 .. 24.0
BUS_W = 3.2
CHAMBER_X0 = 56.0
CHAMBER_X1 = 82.0         # centered on pod center X = 68.0 (case center X = 78.75)

# Button centers (X=0 left .. 136 right, Y=0 front .. 30 rear)
VOL_MINUS_POS = (20.0, 15.0)
VOL_PLUS_POS = (38.0, 15.0)
AI_PTT_POS = (111.0, 15.0)

# Keycap & aperture dimensions
RADIAL_CAP_GAP = 0.35
VOL_CAP_W = 13.6
VOL_CAP_D = 13.6
VOL_AP_W = VOL_CAP_W + 2 * RADIAL_CAP_GAP     # 14.3
VOL_AP_D = VOL_CAP_D + 2 * RADIAL_CAP_GAP     # 14.3

AI_CAP_W = 21.0
AI_CAP_D = 14.0
AI_AP_W = AI_CAP_W + 2 * RADIAL_CAP_GAP       # 21.7
AI_AP_D = AI_CAP_D + 2 * RADIAL_CAP_GAP       # 14.7

FLANGE_OVERHANG = 1.0     # per side past aperture
FLANGE_Z0 = SW_ACTUATOR_TOP_Z                 # 6.3 mm
FLANGE_Z1 = 7.7                               # 1.4 mm thick (0.2 mm under 7.9 ceiling)
CAP_TOP_Z = 12.5                              # 2.0 mm proud of 10.5 mm top shell
CAP_CHAMFER = 0.7
ICON_DEPTH = 0.6

# Snap-fit tabs along Y walls in clean center span
SNAP_XS = (56.0, 80.0)
SNAP_TAB_W = 10.0
SNAP_PROTRUDE = 0.45
SNAP_Z0 = 1.6
SNAP_Z1 = 3.4

# AI accent ring
RING_INNER_OFFSET = 0.55
RING_WIDTH = 1.50
RING_DEPTH = 0.80
RING_FIT_CLR = 0.15


# ---------------------------------------------------------------------------
# 2D / 3D Manifold Helpers
# ---------------------------------------------------------------------------
def octagon_2d(w: float, d: float, chamfer: float) -> m3d.CrossSection:
    """Centered 2D rectangle with 45-degree corner chamfers."""
    hw, hd = w / 2.0, d / 2.0
    c = min(chamfer, hw * 0.49, hd * 0.49)
    if c <= 1e-4:
        return m3d.CrossSection.square([w, d], center=True)
    pts = [
        (-hw + c, -hd),
        (hw - c, -hd),
        (hw, -hd + c),
        (hw, hd - c),
        (hw - c, hd),
        (-hw + c, hd),
        (-hw, hd - c),
        (-hw, -hd + c),
    ]
    return m3d.CrossSection([pts])


def rounded_rect_2d(w: float, d: float, r: float, segments: int = 24) -> m3d.CrossSection:
    """Centered 2D rounded rectangle (or stadium when r == min(w, d)/2)."""
    r = min(r, w / 2.0 - 0.01, d / 2.0 - 0.01)
    if r <= 1e-3:
        return m3d.CrossSection.square([w, d], center=True)
    iw, id_ = w - 2.0 * r, d - 2.0 * r
    core = m3d.CrossSection.square([iw, id_], center=True)
    return core.offset(r, m3d.JoinType.Round, quality=segments)


def prism_chamfered_top(
    base_cs: m3d.CrossSection,
    height: float,
    top_chamfer: float,
) -> m3d.Manifold:
    """Extrude 2D CrossSection upright from Z=0..height with 45-deg top chamfer."""
    if top_chamfer <= 1e-4:
        return m3d.Manifold.extrude(base_cs, height)
    body = m3d.Manifold.extrude(base_cs, height - top_chamfer)
    c1 = m3d.Manifold.extrude(base_cs, 0.01).translate([0, 0, height - top_chamfer - 0.01])
    top_cs = base_cs.offset(-top_chamfer, m3d.JoinType.Miter)
    c2 = m3d.Manifold.extrude(top_cs, 0.01).translate([0, 0, height - 0.01])
    cap = m3d.Manifold.batch_hull([c1, c2])
    return body + cap


def vaulted_trench(x0: float, x1: float, y_center: float, width: float, wall_h: float, apex_h: float) -> m3d.Manifold:
    """Support-free horizontal trench open at Z=-0.2..wall_h with 45-deg vaulted roof to apex_h."""
    hw = width / 2.0
    length = x1 - x0
    pts = [
        (y_center - hw, -0.2),
        (y_center + hw, -0.2),
        (y_center + hw, wall_h),
        (y_center, apex_h),
        (y_center - hw, wall_h),
    ]
    cs = m3d.CrossSection([pts])
    m = m3d.Manifold.extrude(cs, length)
    # Extrude goes along +Z in manifold3d, rotate Y +90 deg so cross-section is YZ extruded along +X
    # Rotate (x_cs, y_cs, z_ext) -> map via matrix: X' = z_ext + x0, Y' = x_cs, Z' = y_cs
    mat = np.array([
        [0.0, 0.0, 1.0, x0],
        [1.0, 0.0, 0.0, 0.0],
        [0.0, 1.0, 0.0, 0.0],
    ])
    return m.transform(mat)


def vaulted_trench_y(x_center: float, y0: float, y1: float, width: float, wall_h: float, apex_h: float) -> m3d.Manifold:
    """Support-free vertical/Y trench open at Z=-0.2..wall_h with 45-deg vaulted roof along Y."""
    hw = width / 2.0
    length = y1 - y0
    pts = [
        (x_center - hw, -0.2),
        (x_center + hw, -0.2),
        (x_center + hw, wall_h),
        (x_center, apex_h),
        (x_center - hw, wall_h),
    ]
    cs = m3d.CrossSection([pts])
    m = m3d.Manifold.extrude(cs, length)
    # Map (x_cs, y_cs, z_ext) -> X' = x_cs, Y' = z_ext + y0, Z' = y_cs
    mat = np.array([
        [1.0, 0.0, 0.0, 0.0],
        [0.0, 0.0, 1.0, y0],
        [0.0, 1.0, 0.0, 0.0],
    ])
    return m.transform(mat)


def make_mic_icon_2d() -> m3d.CrossSection:
    """Clean, thick-stroke upright microphone silhouette centered at (0, 0)."""
    # Capsule (top oval): height 4.4, width 2.4 centered at y=+1.15
    capsule = rounded_rect_2d(2.4, 4.4, 1.18, segments=20).translate([0.0, 1.15])
    # Outer U-cradle arc formed by subtracting inner cut from outer rounded rect + slicing top
    outer_u = rounded_rect_2d(4.8, 5.2, 2.38, segments=24).translate([0.0, 1.05])
    inner_u = rounded_rect_2d(3.1, 3.6, 1.54, segments=24).translate([0.0, 1.15])
    top_trim = m3d.CrossSection.square([6.0, 4.0], center=True).translate([0.0, 3.25])
    cradle = (outer_u - inner_u) - top_trim
    # Stem & base foot
    stem = m3d.CrossSection.square([1.05, 1.7], center=True).translate([0.0, -2.05])
    foot = rounded_rect_2d(3.4, 1.05, 0.45, segments=12).translate([0.0, -2.75])
    return m3d.CrossSection.batch_boolean([capsule, cradle, stem, foot], m3d.OpType.Add)


# ---------------------------------------------------------------------------
# Sub-Assembly Builders
# ---------------------------------------------------------------------------
def build_top_shell(with_nibs: bool = True) -> m3d.Manifold:
    """Top housing shell in assembled coords (X: 0..136, Y: 0..30, Z: 0..10.5)."""
    cx, cy = POD_W / 2.0, POD_D / 2.0
    outer_cs = octagon_2d(POD_W, POD_D, CHAMFER_CORNER).translate([cx, cy])
    outer = prism_chamfered_top(outer_cs, TOP_SHELL_H, CHAMFER_TOP_EDGE)

    inner_w = POD_W - 2 * WALL_T
    inner_d = POD_D - 2 * WALL_T
    inner_c = max(1.5, CHAMFER_CORNER - WALL_T * 0.414)
    inner_cs = octagon_2d(inner_w, inner_d, inner_c).translate([cx, cy])
    cavity = m3d.Manifold.extrude(inner_cs, TOP_SHELL_H - TOP_DECK_T + 0.2).translate([0, 0, -0.2])

    shell = outer - cavity

    # Cut button apertures through top deck
    cutouts = []
    for pos in (VOL_MINUS_POS, VOL_PLUS_POS):
        ap_cs = rounded_rect_2d(VOL_AP_W, VOL_AP_D, 2.2, segments=24).translate(list(pos))
        cutouts.append(m3d.Manifold.extrude(ap_cs, TOP_DECK_T + 1.0).translate([0, 0, TOP_SHELL_H - TOP_DECK_T - 0.5]))

    ai_ap_cs = rounded_rect_2d(AI_AP_W, AI_AP_D, AI_AP_D / 2.0 - 0.01, segments=32).translate(list(AI_PTT_POS))
    cutouts.append(m3d.Manifold.extrude(ai_ap_cs, TOP_DECK_T + 1.0).translate([0, 0, TOP_SHELL_H - TOP_DECK_T - 0.5]))

    # Recessed decorative bezel groove around AI button
    ai_ring_outer = rounded_rect_2d(
        AI_AP_W + 2 * (RING_INNER_OFFSET + RING_WIDTH),
        AI_AP_D + 2 * (RING_INNER_OFFSET + RING_WIDTH),
        (AI_AP_D + 2 * (RING_INNER_OFFSET + RING_WIDTH)) / 2.0 - 0.01,
        segments=36,
    ).translate(list(AI_PTT_POS))
    ai_ring_inner = rounded_rect_2d(
        AI_AP_W + 2 * RING_INNER_OFFSET,
        AI_AP_D + 2 * RING_INNER_OFFSET,
        (AI_AP_D + 2 * RING_INNER_OFFSET) / 2.0 - 0.01,
        segments=36,
    ).translate(list(AI_PTT_POS))
    groove_cs = ai_ring_outer - ai_ring_inner
    cutouts.append(
        m3d.Manifold.extrude(groove_cs, RING_DEPTH + 0.3).translate([0, 0, TOP_SHELL_H - RING_DEPTH])
    )

    shell = shell - m3d.Manifold.batch_boolean(cutouts, m3d.OpType.Add)

    # Support-free internal snap nibs on front (Y=2.0) and back (Y=28.0) walls
    if with_nibs:
        nibs = []
        y_front = WALL_T
        y_back = POD_D - WALL_T
        for sx in SNAP_XS:
            # Front nib: YZ profile extruded along X, 45-deg ramps top & bottom
            f_pts = [
                (y_front - 0.1, SNAP_Z0),
                (y_front + SNAP_PROTRUDE, SNAP_Z0 + SNAP_PROTRUDE),
                (y_front + SNAP_PROTRUDE, SNAP_Z1 - SNAP_PROTRUDE),
                (y_front - 0.1, SNAP_Z1),
            ]
            # Rear nib
            b_pts = [
                (y_back + 0.1, SNAP_Z0),
                (y_back + 0.1, SNAP_Z1),
                (y_back - SNAP_PROTRUDE, SNAP_Z1 - SNAP_PROTRUDE),
                (y_back - SNAP_PROTRUDE, SNAP_Z0 + SNAP_PROTRUDE),
            ]
            for pts in (f_pts, b_pts):
                m_nib = m3d.Manifold.extrude(m3d.CrossSection([pts]), SNAP_TAB_W)
                mat = np.array([
                    [0.0, 0.0, 1.0, sx - SNAP_TAB_W / 2.0],
                    [1.0, 0.0, 0.0, 0.0],
                    [0.0, 1.0, 0.0, 0.0],
                ])
                nibs.append(m_nib.transform(mat))
        shell = shell + m3d.Manifold.batch_boolean(nibs, m3d.OpType.Add)

    return shell


def build_base() -> m3d.Manifold:
    """PCB-less press-fit switch cradle + underside vaulted wire channels (Z: 0..7.5)."""
    cx, cy = POD_W / 2.0, POD_D / 2.0
    outer_c = max(1.2, CHAMFER_CORNER - (WALL_T + CAVITY_CLEARANCE) * 0.414)
    base_cs = octagon_2d(BASE_W, BASE_D, outer_c).translate([cx, cy])

    # Hollow perimeter rim (Z = 0 .. 7.5) + internal structural spine floor (Z = 0 .. 3.2)
    # Wait: using a solid base up to Z = 5.2? No, making perimeter wall full 7.5 mm and central floor 3.2 mm
    # keeps filament low and gives spacious interior clearance around keycap flanges (6.3..7.7).
    outer_solid = prism_chamfered_top(base_cs, BASE_H, 0.6)
    inner_margin = 2.6  # leaves 2.6 mm sturdy perimeter wall around whole base
    cavity_cs = octagon_2d(BASE_W - 2 * inner_margin, BASE_D - 2 * inner_margin, 0.8).translate([cx, cy])
    # Carve upper cavity down to BASE_PEDESTAL_Z + SW_WALL_H = 5.2, leaving raised 5.2 mm pedestals around switches?
    # Even simpler and stronger: carve main cavity down to BASE_PEDESTAL_Z (3.2 mm),
    # then ADD dedicated 11.4 x 13.6 mm switch cradles rising from 3.2 -> 5.2 mm!
    upper_cavity = m3d.Manifold.extrude(cavity_cs, BASE_H - BASE_PEDESTAL_Z + 0.5).translate([0, 0, BASE_PEDESTAL_Z])
    base = outer_solid - upper_cavity

    # Add solid switch cradles centered at each button position (Z = 3.0 .. 5.2)
    cradles = []
    pockets_and_pins = []
    ribs = []
    for (bx, by) in (VOL_MINUS_POS, VOL_PLUS_POS, AI_PTT_POS):
        # Outer cradle block (fits well inside base cavity; 10.6 wide x 14.0 deep)
        c_cs = rounded_rect_2d(10.8, 13.6, 1.0, segments=12).translate([bx, by])
        cradles.append(m3d.Manifold.extrude(c_cs, SW_WALL_H + 0.2).translate([0, 0, BASE_PEDESTAL_Z - 0.2]))

        # Switch body pocket (6.35 x 6.35, Z = 3.2 .. 5.5)
        pk_cs = m3d.CrossSection.square([SW_POCKET_W, SW_POCKET_W], center=True).translate([bx, by])
        pockets_and_pins.append(
            m3d.Manifold.extrude(pk_cs, SW_WALL_H + 0.5).translate([0, 0, BASE_PEDESTAL_Z])
        )

        # Two press-fit crush ribs on -X and +X pocket walls
        for side in (-1.0, 1.0):
            rx = bx + side * (SW_POCKET_W / 2.0 - SW_CRUSH_RIB / 2.0)
            rib_cs = m3d.CrossSection.square([SW_CRUSH_RIB * 2.0, 2.2], center=True).translate([rx, by])
            ribs.append(m3d.Manifold.extrude(rib_cs, SW_WALL_H).translate([0, 0, BASE_PEDESTAL_Z]))

        # 4 SMD leg drop-through slots (2 front, 2 back), leaving central 2.9 mm body retainer tab intact!
        y_outer = SW_POCKET_W / 2.0 + PIN_SLOT_Y_EXT  # 5.825 mm
        slot_len_y = y_outer - (SW_POCKET_W / 2.0 - 0.2)
        for dx_sign in (-1.0, 1.0):
            for dy_sign in (-1.0, 1.0):
                px = bx + dx_sign * PIN_X_OFFSET
                py = by + dy_sign * (SW_POCKET_W / 2.0 - 0.1 + slot_len_y / 2.0)
                slot_cs = m3d.CrossSection.square([PIN_SLOT_W, slot_len_y + 0.4], center=True).translate([px, py])
                # Drops straight from Z = -0.2 through pedestal to top of pocket Z = 5.6
                pockets_and_pins.append(
                    m3d.Manifold.extrude(slot_cs, BASE_PEDESTAL_Z + SW_WALL_H + 0.8).translate([0, 0, -0.2])
                )

        # Vertical feeder trenches connecting each switch's front & rear pin slots to front & rear underside buses
        # Front pin slot reaches by - y_outer = 15 - 5.825 = 9.175 (right into FRONT_BUS_Y = 7.6 +/- 1.6 = 9.2!)
        # Add clean vaulted feeder bridge along Y just in case bus/pin offset changes
        pockets_and_pins.append(
            vaulted_trench_y(bx - PIN_X_OFFSET, FRONT_BUS_Y, by - SW_POCKET_W / 2.0 + 0.2, PIN_SLOT_W, 1.8, 2.6)
        )
        pockets_and_pins.append(
            vaulted_trench_y(bx + PIN_X_OFFSET, FRONT_BUS_Y, by - SW_POCKET_W / 2.0 + 0.2, PIN_SLOT_W, 1.8, 2.6)
        )
        pockets_and_pins.append(
            vaulted_trench_y(bx - PIN_X_OFFSET, by + SW_POCKET_W / 2.0 - 0.2, REAR_BUS_Y, PIN_SLOT_W, 1.8, 2.6)
        )
        pockets_and_pins.append(
            vaulted_trench_y(bx + PIN_X_OFFSET, by + SW_POCKET_W / 2.0 - 0.2, REAR_BUS_Y, PIN_SLOT_W, 1.8, 2.6)
        )

    base = base + m3d.Manifold.batch_boolean(cradles, m3d.OpType.Add)

    # Underside horizontal wire buses (front + rear) spanning all switches to central exit chamber
    x_bus_start = VOL_MINUS_POS[0] - 4.0
    x_bus_end = AI_PTT_POS[0] + 4.0
    pockets_and_pins.append(vaulted_trench(x_bus_start, x_bus_end, FRONT_BUS_Y, BUS_W, 1.4, 2.6))
    pockets_and_pins.append(vaulted_trench(x_bus_start, x_bus_end, REAR_BUS_Y, BUS_W, 1.4, 2.6))

    # Central drill-exit cross-chamber uniting front & rear wire buses right above case drill hole
    # Single clean 12 mm wide vaulted cross-channel centered at X=68.0 (zero intersecting ribs)
    pockets_and_pins.append(
        vaulted_trench_y(68.0, FRONT_BUS_Y - 0.4, REAR_BUS_Y + 0.4, 12.0, 2.0, 2.8)
    )

    # Snap-fit recesses cut into base outer Y walls
    y_base_front = cy - BASE_D / 2.0
    y_base_back = cy + BASE_D / 2.0
    for sx in SNAP_XS:
        rec_w = SNAP_TAB_W + 0.8
        rec_d = SNAP_PROTRUDE + 0.35
        for ry in (y_base_front + rec_d / 2.0 - 0.2, y_base_back - rec_d / 2.0 + 0.2):
            r_cs = m3d.CrossSection.square([rec_w, rec_d + 0.4], center=True).translate([sx, ry])
            pockets_and_pins.append(
                m3d.Manifold.extrude(r_cs, (SNAP_Z1 - SNAP_Z0) + 0.6).translate([0, 0, SNAP_Z0 - 0.3])
            )

    base = base - m3d.Manifold.batch_boolean(pockets_and_pins, m3d.OpType.Add)
    base = base + m3d.Manifold.batch_boolean(ribs, m3d.OpType.Add)
    return base


def build_keycap(kind: str) -> m3d.Manifold:
    """Build captive keycap in assembled coords centered at its button position."""
    if kind in ("minus", "plus"):
        pos = VOL_MINUS_POS if kind == "minus" else VOL_PLUS_POS
        w, d, r_stem = VOL_CAP_W, VOL_CAP_D, 1.85
    elif kind == "ai":
        pos = AI_PTT_POS
        w, d, r_stem = AI_CAP_W, AI_CAP_D, AI_CAP_D / 2.0 - 0.01
    else:
        raise ValueError(f"Unknown keycap kind: {kind}")

    fw = w + 2 * (RADIAL_CAP_GAP + FLANGE_OVERHANG)
    fd = d + 2 * (RADIAL_CAP_GAP + FLANGE_OVERHANG)
    fr = r_stem + RADIAL_CAP_GAP + FLANGE_OVERHANG

    flange_cs = rounded_rect_2d(fw, fd, fr, segments=28)
    flange = m3d.Manifold.extrude(flange_cs, FLANGE_Z1 - FLANGE_Z0).translate([0, 0, FLANGE_Z0])

    stem_cs = rounded_rect_2d(w, d, r_stem, segments=28)
    stem = prism_chamfered_top(stem_cs, CAP_TOP_Z - FLANGE_Z1 + 0.2, CAP_CHAMFER).translate([0, 0, FLANGE_Z1 - 0.2])

    cap = flange + stem

    # Embossed/recessed top symbol
    if kind == "minus":
        icon_cs = rounded_rect_2d(6.8, 1.8, 0.5, segments=12)
    elif kind == "plus":
        h_bar = rounded_rect_2d(6.8, 1.8, 0.5, segments=12)
        v_bar = rounded_rect_2d(1.8, 6.8, 0.5, segments=12)
        icon_cs = h_bar + v_bar
    else:
        icon_cs = make_mic_icon_2d()

    icon_cut = m3d.Manifold.extrude(icon_cs, ICON_DEPTH + 0.3).translate([0, 0, CAP_TOP_Z - ICON_DEPTH])
    cap = cap - icon_cut
    return cap.translate([pos[0], pos[1], 0.0])


def build_ai_accent_ring() -> m3d.Manifold:
    """Optional two-color inset accent ring pressed into the top shell bezel groove."""
    iw = AI_AP_W + 2 * (RING_INNER_OFFSET + RING_FIT_CLR)
    id_ = AI_AP_D + 2 * (RING_INNER_OFFSET + RING_FIT_CLR)
    ow = AI_AP_W + 2 * (RING_INNER_OFFSET + RING_WIDTH - RING_FIT_CLR)
    od = AI_AP_D + 2 * (RING_INNER_OFFSET + RING_WIDTH - RING_FIT_CLR)

    outer = rounded_rect_2d(ow, od, od / 2.0 - 0.01, segments=36)
    inner = rounded_rect_2d(iw, id_, id_ / 2.0 - 0.01, segments=36)
    ring_cs = outer - inner
    ring = m3d.Manifold.extrude(ring_cs, RING_DEPTH - 0.05)
    return ring.translate([AI_PTT_POS[0], AI_PTT_POS[1], TOP_SHELL_H - RING_DEPTH + 0.05])


def build_dummy_smd_switches() -> list[m3d.Manifold]:
    """Reference 6x6x3.1mm 4-pin SMD switch geometry (for verification & preview only)."""
    switches = []
    for (bx, by) in (VOL_MINUS_POS, VOL_PLUS_POS, AI_PTT_POS):
        body = m3d.Manifold.cube([6.0, 6.0, 2.5], center=True).translate([bx, by, BASE_PEDESTAL_Z + 1.25])
        dome = m3d.Manifold.cylinder(0.65, 1.75, 1.65, 24).translate([bx, by, BASE_PEDESTAL_Z + 2.5])
        legs = []
        for dx in (-1.0, 1.0):
            for dy in (-1.0, 1.0):
                lx = bx + dx * PIN_X_OFFSET
                ly = by + dy * (3.0 + 0.85)
                leg = m3d.Manifold.cube([0.7, 1.7, 0.3], center=True).translate([lx, ly, BASE_PEDESTAL_Z + 0.15])
                legs.append(leg)
        switches.append(m3d.Manifold.batch_boolean([body, dome] + legs, m3d.OpType.Add))
    return switches


# ---------------------------------------------------------------------------
# STL I/O & Bed-Orientation Helpers
# ---------------------------------------------------------------------------
def write_binary_stl(manifold: m3d.Manifold, path: Path, header_text: str) -> tuple[int, np.ndarray]:
    """Export manifold to binary STL with computed normals; return (tri_count, bounds)."""
    mesh = manifold.to_mesh()
    verts = np.asarray(mesh.vert_properties, dtype=np.float32)[:, :3]
    tris = np.asarray(mesh.tri_verts, dtype=np.int32)
    tri_pts = verts[tris]  # (N, 3, 3)

    v0 = tri_pts[:, 0, :]
    v1 = tri_pts[:, 1, :]
    v2 = tri_pts[:, 2, :]
    norms = np.cross(v1 - v0, v2 - v0)
    lens = np.linalg.norm(norms, axis=1, keepdims=True)
    norms = np.divide(norms, np.maximum(lens, 1e-12))

    # Binary STL structured record: 12 float32 + 1 uint16 = 50 bytes
    rec_dtype = np.dtype([
        ("n", "<3f4"),
        ("v0", "<3f4"),
        ("v1", "<3f4"),
        ("v2", "<3f4"),
        ("attr", "<u2"),
    ])
    buf = np.empty(len(tris), dtype=rec_dtype)
    buf["n"] = norms.astype(np.float32)
    buf["v0"] = v0.astype(np.float32)
    buf["v1"] = v1.astype(np.float32)
    buf["v2"] = v2.astype(np.float32)
    buf["attr"] = 0

    hdr = header_text.encode("ascii", errors="ignore")[:80].ljust(80, b" ")
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "wb") as fp:
        fp.write(hdr)
        fp.write(struct.pack("<I", len(tris)))
        fp.write(buf.tobytes())

    bounds = np.array([verts.min(axis=0), verts.max(axis=0)])
    return len(tris), bounds


def read_binary_stl(path: Path) -> np.ndarray:
    """Read binary STL into (N, 3, 3) float32 array of triangle vertices."""
    with open(path, "rb") as fp:
        fp.read(80)
        cnt = struct.unpack("<I", fp.read(4))[0]
        rec_dtype = np.dtype([
            ("n", "<3f4"), ("v0", "<3f4"), ("v1", "<3f4"), ("v2", "<3f4"), ("attr", "<u2")
        ])
        arr = np.frombuffer(fp.read(cnt * 50), dtype=rec_dtype)
    return np.stack([arr["v0"], arr["v1"], arr["v2"]], axis=1)


def drop_to_bed(m: m3d.Manifold, center_xy: bool = True) -> m3d.Manifold:
    """Translate manifold so min Z == 0 (and optionally center X/Y on origin)."""
    b = m.bounding_box()
    dx = -(b[0] + b[3]) / 2.0 if center_xy else 0.0
    dy = -(b[1] + b[4]) / 2.0 if center_xy else 0.0
    dz = -b[2]
    return m.translate([dx, dy, dz])


# ---------------------------------------------------------------------------
# Mesh Rasterizer for Real-STL CAD Preview (Painter / Z-buffer with PIL)
# ---------------------------------------------------------------------------
def rasterize_meshes(
    parts: list[tuple[np.ndarray, tuple[int, int, int]]],
    width: int,
    height: int,
    elev_deg: float,
    azim_deg: float,
    bg_rgb: tuple[int, int, int] = (18, 22, 29),
    pad: float = 0.88,
) -> Image.Image:
    """Orthographic Z-buffered triangle renderer with smooth directional shading."""
    elev = math.radians(elev_deg)
    azim = math.radians(azim_deg)
    # Camera looks along (azim, elev) in Z-up world
    ca, sa = math.cos(azim), math.sin(azim)
    ce, se = math.cos(elev), math.sin(elev)
    right = np.array([-sa, ca, 0.0], dtype=np.float64)
    forward = np.array([-ca * ce, -sa * ce, -se], dtype=np.float64)
    up = np.cross(right, forward)

    # Compute overall bounds in camera XY
    all_pts = np.concatenate([tris.reshape(-1, 3) for tris, _ in parts], axis=0).astype(np.float64)
    u_all = all_pts @ right
    v_all = all_pts @ up
    umin, umax = u_all.min(), u_all.max()
    vmin, vmax = v_all.min(), v_all.max()
    scale = min((width * pad) / max(umax - umin, 1e-3), (height * pad) / max(vmax - vmin, 1e-3))
    uc = (umin + umax) / 2.0
    vc = (vmin + vmax) / 2.0

    zbuf = np.full((height, width), -1e18, dtype=np.float64)
    img = np.empty((height, width, 3), dtype=np.uint8)
    img[:, :] = bg_rgb

    light1 = np.array([0.45, -0.55, 0.70])
    light1 /= np.linalg.norm(light1)
    light2 = np.array([-0.60, 0.30, 0.50])
    light2 /= np.linalg.norm(light2)
    view_dir = -forward

    for tris, base_col in parts:
        t64 = tris.astype(np.float64)
        e1 = t64[:, 1] - t64[:, 0]
        e2 = t64[:, 2] - t64[:, 0]
        normals = np.cross(e1, e2)
        nlen = np.linalg.norm(normals, axis=1, keepdims=True)
        normals = np.divide(normals, np.maximum(nlen, 1e-12))

        # Backface cull in camera view_dir
        ndv = normals @ view_dir
        keep = ndv > -0.02
        t64 = t64[keep]
        normals = normals[keep]

        # Project vertices
        u = (t64 @ right - uc) * scale + width * 0.5
        v = height * 0.5 - (t64 @ up - vc) * scale
        depth = t64 @ view_dir  # larger depth = closer to camera

        # Shading
        diff1 = np.maximum(normals @ light1, 0.0)
        diff2 = np.maximum(normals @ light2, 0.0)
        # Rim/facing boost
        facing = np.abs(normals @ view_dir)
        shade = 0.28 + 0.52 * diff1 + 0.16 * diff2 + 0.10 * facing
        cols = np.clip(np.outer(shade, np.array(base_col, dtype=np.float64)), 0, 255).astype(np.uint8)

        # Sort back-to-front or rasterize bounding boxes with zbuf
        xmin = np.maximum(np.floor(u.min(axis=1)).astype(np.int32), 0)
        xmax = np.minimum(np.ceil(u.max(axis=1)).astype(np.int32), width - 1)
        ymin = np.maximum(np.floor(v.min(axis=1)).astype(np.int32), 0)
        ymax = np.minimum(np.ceil(v.max(axis=1)).astype(np.int32), height - 1)

        for i in range(len(t64)):
            x0, x1 = xmin[i], xmax[i]
            y0, y1 = ymin[i], ymax[i]
            if x1 < x0 or y1 < y0:
                continue
            u0, u1, u2 = u[i]
            v0, v1, v2 = v[i]
            d0, d1, d2 = depth[i]
            denom = (v1 - v2) * (u0 - u2) + (u2 - u1) * (v0 - v2)
            if abs(denom) < 1e-5:
                continue

            xs = np.arange(x0, x1 + 1, dtype=np.float64)[None, :] + 0.5
            ys = np.arange(y0, y1 + 1, dtype=np.float64)[:, None] + 0.5
            w0 = ((v1 - v2) * (xs - u2) + (u2 - u1) * (ys - v2)) / denom
            w1 = ((v2 - v0) * (xs - u2) + (u0 - u2) * (ys - v2)) / denom
            w2 = 1.0 - w0 - w1
            inside = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
            if not np.any(inside):
                continue

            z_interp = w0 * d0 + w1 * d1 + w2 * d2
            sub_z = zbuf[y0 : y1 + 1, x0 : x1 + 1]
            mask = inside & (z_interp > sub_z)
            if np.any(mask):
                sub_z[mask] = z_interp[mask]
                img[y0 : y1 + 1, x0 : x1 + 1][mask] = cols[i]

    return Image.fromarray(img, mode="RGB")


def manifold_to_tris(m: m3d.Manifold) -> np.ndarray:
    mesh = m.to_mesh()
    verts = np.asarray(mesh.vert_properties, dtype=np.float32)[:, :3]
    return verts[np.asarray(mesh.tri_verts, dtype=np.int32)]


def render_verification_sheet(
    top_shell: m3d.Manifold,
    base: m3d.Manifold,
    cap_minus: m3d.Manifold,
    cap_plus: m3d.Manifold,
    cap_ai: m3d.Manifold,
    ring: m3d.Manifold,
    switches: list[m3d.Manifold],
    case_stl_path: Path,
    out_png: Path,
) -> None:
    """Create 4-panel technical CAD preview from the real STL meshes."""
    case_tris = read_binary_stl(case_stl_path)
    # Transform case STL (Z-up in STL is Y-height in case? In case STL: X=width 0..157.5, Y=height 0..90.56, Z=depth 0..60)
    # Map case (X, Y, Z) -> world Z-up (X_w = X, Y_w = Z_case [front=0..60], Z_w = Y_height [0..90.56])
    case_w = np.empty_like(case_tris)
    case_w[:, :, 0] = case_tris[:, :, 0]
    case_w[:, :, 1] = case_tris[:, :, 2]
    case_w[:, :, 2] = case_tris[:, :, 1]

    # Position assembled pod onto flat case top face (Z_w = 90.56, centered X = 10.75, front gap Y_w = 16.0)
    pod_offset = [10.75, 16.0, 90.56]

    def tris_at(m: m3d.Manifold, offset=(0.0, 0.0, 0.0)) -> np.ndarray:
        return manifold_to_tris(m.translate(list(offset)))

    col_case = (66, 84, 108)
    col_shell = (46, 52, 64)
    col_base = (82, 92, 110)
    col_cap = (58, 66, 80)
    col_ring = (0, 195, 225)
    col_sw = (225, 145, 50)

    # Panel 1: Assembled Pod mounted on real Ender 3 S1 DeskHub Case
    p1 = rasterize_meshes(
        [
            (case_w, col_case),
            (tris_at(top_shell, pod_offset), col_shell),
            (tris_at(cap_minus, pod_offset), col_cap),
            (tris_at(cap_plus, pod_offset), col_cap),
            (tris_at(cap_ai, pod_offset), col_cap),
            (tris_at(ring, pod_offset), col_ring),
        ],
        width=760, height=540, elev_deg=26.0, azim_deg=-56.0,
    )

    # Panel 2: Exploded Isometric View (Shell, Ring, 3 Caps, 3 SMD Switches, Base)
    sw_comb = m3d.Manifold.batch_boolean(switches, m3d.OpType.Add)
    p2 = rasterize_meshes(
        [
            (tris_at(base, (0, 0, 0.0)), col_base),
            (tris_at(sw_comb, (0, 0, 8.0)), col_sw),
            (tris_at(cap_minus, (0, 0, 16.0)), col_cap),
            (tris_at(cap_plus, (0, 0, 16.0)), col_cap),
            (tris_at(cap_ai, (0, 0, 16.0)), col_cap),
            (tris_at(top_shell, (0, 0, 31.0)), col_shell),
            (tris_at(ring, (0, 0, 40.0)), col_ring),
        ],
        width=760, height=540, elev_deg=25.0, azim_deg=-52.0,
    )

    # Panel 3: Underside View of Base (showing pin drop slots, wire buses & central drill chamber)
    base_flipped = base.rotate([180.0, 0.0, 0.0])
    p3 = rasterize_meshes(
        [
            (tris_at(base_flipped), col_base),
        ],
        width=760, height=540, elev_deg=48.0, azim_deg=-35.0,
    )

    # Panel 4: Cross-Section Cutaway at VOL+ center (X = 38.0 mm, viewed from -X side looking +X)
    cut_box = m3d.Manifold.cube([26.0, 40.0, 30.0], center=False).translate([38.0, -5.0, -5.0])
    p4_parts = [
        (manifold_to_tris(base ^ cut_box), col_base),
        (manifold_to_tris(sw_comb ^ cut_box), col_sw),
        (manifold_to_tris(cap_plus ^ cut_box), (112, 130, 156)),
        (manifold_to_tris(top_shell ^ cut_box), col_shell),
    ]
    p4 = rasterize_meshes(p4_parts, width=760, height=540, elev_deg=14.0, azim_deg=168.0, pad=0.80)

    # Compose 2x2 Canvas with Header & Labels
    cw, ch = 1580, 1220
    canvas = Image.new("RGB", (cw, ch), (13, 17, 23))
    draw = ImageDraw.Draw(canvas)
    try:
        font_title = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 26)
        font_sub = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 18)
        font_lbl = ImageFont.truetype("C:/Windows/Fonts/seguisb.ttf", 20)
    except Exception:
        font_title = font_sub = font_lbl = ImageFont.load_default()

    draw.text(
        (32, 20),
        "Ender 3 S1 DeskHub • Tasarim A (6x6x3.1mm 4-Pin SMD, PCB'siz) CAD Dogrulama Onizleme",
        fill=(240, 246, 252),
        font=font_title,
    )
    draw.text(
        (32, 54),
        "Gercek STL Mesh Renderi: 136 x 30 x 10.5 mm Kaide • Desteksiz Baski • Alttan Delik Kablo Kanallari",
        fill=(139, 148, 158),
        font=font_sub,
    )

    panels = [
        (p1, 20, 96, "1. Kasa Uzeri Montaj (ender3_s1_tft_case.stl + Tasarim A)"),
        (p2, 800, 96, "2. Patlatilmis Gorunum (Kapak + Halka + Tuslar + 4-Pin SMD + Taban)"),
        (p3, 20, 656, "3. Taban Alt Yuzeyi (Pin Yuvalari + Wire Kanallari + Orta Delik)"),
        (p4, 800, 656, "4. VOL+ Kesit (X=38mm: Taban + SMD Switch + Tutsak Tus + Kapak)"),
    ]
    for pim, x0, y0, title in panels:
        draw.rectangle([x0 - 2, y0 - 2, x0 + 762, y0 + 542], outline=(48, 54, 61), width=2)
        canvas.paste(pim, (x0, y0))
        draw.rectangle([x0, y0, x0 + 760, y0 + 36], fill=(22, 27, 34))
        draw.text((x0 + 14, y0 + 6), title, fill=(121, 192, 255), font=font_lbl)

    out_png.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(out_png)


# ---------------------------------------------------------------------------
# Main Generation & Automated Geometric Verification
# ---------------------------------------------------------------------------
def main() -> int:
    parser = argparse.ArgumentParser(description="Generate Ender 3 S1 DeskHub button pod STLs.")
    parser.add_argument("--no-preview", action="store_true", help="Skip PNG mesh preview generation")
    args = parser.parse_args()

    out_dir = Path(__file__).resolve().parent
    case_stl = out_dir.parent / "ender3_s1_tft_case.stl"

    top_no_nibs = build_top_shell(with_nibs=False)
    top_shell = build_top_shell(with_nibs=True)
    base = build_base()
    cap_minus = build_keycap("minus")
    cap_plus = build_keycap("plus")
    cap_ai = build_keycap("ai")
    ring = build_ai_accent_ring()
    switches = build_dummy_smd_switches()

    parts_check = {
        "top_shell": top_shell,
        "base": base,
        "cap_minus": cap_minus,
        "cap_plus": cap_plus,
        "cap_ai": cap_ai,
        "ring": ring,
    }
    for name, m in parts_check.items():
        st = m.status()
        vol = m.volume()
        assert st == m3d.Error.NoError, f"{name} manifold status error: {st}"
        assert vol > 0.0, f"{name} volume must be > 0 (got {vol})"

    # Automated interference assertions in assembled pose
    caps_all = m3d.Manifold.batch_boolean([cap_minus, cap_plus, cap_ai], m3d.OpType.Add)
    sw_all = m3d.Manifold.batch_boolean(switches, m3d.OpType.Add)

    vol_caps_top = (caps_all ^ top_shell).volume()
    vol_caps_base = (caps_all ^ base).volume()
    vol_base_top = (base ^ top_no_nibs).volume()
    vol_sw_base = (sw_all ^ base).volume()
    vol_ring_top = (ring ^ top_shell).volume()

    print(f"Interference check (target 0.0 mm^3):")
    print(f"  caps ^ top_shell   = {vol_caps_top:.4f}")
    print(f"  caps ^ base        = {vol_caps_base:.4f}")
    print(f"  base ^ top_no_nibs = {vol_base_top:.4f}")
    print(f"  switches ^ base    = {vol_sw_base:.4f} (6 crush ribs ~1.72 mm^3 press-fit expected)")
    print(f"  ring ^ top_shell   = {vol_ring_top:.4f}")

    assert vol_caps_top < 1e-3, f"Keycaps collide with top shell: {vol_caps_top}"
    assert vol_caps_base < 1e-3, f"Keycaps collide with base: {vol_caps_base}"
    assert vol_base_top < 1e-3, f"Base collides with top shell cavity: {vol_base_top}"
    assert vol_ring_top < 1e-3, f"AI accent ring collides with top shell: {vol_ring_top}"
    assert vol_sw_base < 2.0, f"Switches overlap base excessively (beyond crush ribs): {vol_sw_base}"

    # Print-bed oriented exports (100% zero-support orientations!)
    base_print = drop_to_bed(base)
    top_print = drop_to_bed(top_shell.rotate([180.0, 0.0, 0.0]))  # inverted: top face down on bed
    cap_m_print = drop_to_bed(cap_minus)
    cap_p_print = drop_to_bed(cap_plus)
    cap_a_print = drop_to_bed(cap_ai)
    ring_print = drop_to_bed(ring)

    caps_set_print = m3d.Manifold.batch_boolean(
        [
            cap_m_print.translate([-22.0, 0.0, 0.0]),
            cap_p_print.translate([0.0, 0.0, 0.0]),
            cap_a_print.translate([26.0, 0.0, 0.0]),
        ],
        m3d.OpType.Add,
    )

    exports = [
        ("deskhub_pod_base.stl", base_print, "DeskHub Tasarim A Base (6x6x3.1 SMD, Z=0 flat)"),
        ("deskhub_pod_top.stl", top_print, "DeskHub Tasarim A Top Shell (print top-down)"),
        ("deskhub_cap_minus.stl", cap_m_print, "DeskHub VOL- Captive Keycap"),
        ("deskhub_cap_plus.stl", cap_p_print, "DeskHub VOL+ Captive Keycap"),
        ("deskhub_cap_ai.stl", cap_a_print, "DeskHub AI PTT Captive Keycap"),
        ("deskhub_caps_set.stl", caps_set_print, "DeskHub All 3 Keycaps Set"),
        ("deskhub_ai_accent_ring.stl", ring_print, "DeskHub AI Accent Ring Inset"),
    ]

    print("\nExported STLs:")
    for fname, m, hdr in exports:
        fpath = out_dir / fname
        tris, bnd = write_binary_stl(m, fpath, hdr)
        size_xyz = bnd[1] - bnd[0]
        print(f"  {fname:28s} | tris={tris:5d} | {size_xyz[0]:6.2f} x {size_xyz[1]:5.2f} x {size_xyz[2]:5.2f} mm")

    if not args.no_preview and case_stl.exists():
        preview_png = out_dir / "button_pod_preview.png"
        render_verification_sheet(
            top_shell=top_shell,
            base=base,
            cap_minus=cap_minus,
            cap_plus=cap_plus,
            cap_ai=cap_ai,
            ring=ring,
            switches=switches,
            case_stl_path=case_stl,
            out_png=preview_png,
        )
        print(f"\nPreview written: {preview_png}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
