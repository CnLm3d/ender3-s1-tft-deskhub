#!/usr/bin/env python3
"""Render a studio 3D isometric preview of the Ender 3 S1 TFT DeskHub enclosure
STLs (case, lid, base) into docs/media/enclosure_preview.png."""

import math
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
ENC = ROOT / "enclosure"
OUT = ROOT / "docs" / "media" / "enclosure_preview.png"

BG = (11, 15, 23)
SURFACE = (18, 25, 38)
CARD_BG = (14, 20, 31)
BORDER = (44, 58, 84)
ACCENT = (56, 147, 255)
CYAN = (36, 230, 255)
AMBER = (255, 164, 0)
TEXT = (245, 247, 250)
MUTED = (148, 163, 184)


def font(size: int, bold: bool = False):
    cands = (
        [r"C:\Windows\Fonts\segoeuib.ttf", r"C:\Windows\Fonts\arialbd.ttf"]
        if bold
        else [r"C:\Windows\Fonts\segoeui.ttf", r"C:\Windows\Fonts\arial.ttf"]
    )
    for p in cands:
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def load_stl(path: Path):
    tris = []
    with open(path, "rb") as f:
        f.read(80)
        count = struct.unpack("<I", f.read(4))[0]
        for _ in range(count):
            d = struct.unpack("<12fH", f.read(50))
            v0 = (d[3], d[4], d[5])
            v1 = (d[6], d[7], d[8])
            v2 = (d[9], d[10], d[11])
            tris.append((v0, v1, v2))
    return tris


def rot_pt(v, cx, cy, cz, yaw_deg, pitch_deg):
    x, y, z = v[0] - cx, v[1] - cy, v[2] - cz
    # Camera views toward -Z (front) with +Y up
    yaw = math.radians(yaw_deg)
    pitch = math.radians(pitch_deg)
    # Rotate around Y
    x1 = x * math.cos(yaw) + z * math.sin(yaw)
    z1 = -x * math.sin(yaw) + z * math.cos(yaw)
    y1 = y
    # Rotate around X
    y2 = y1 * math.cos(pitch) - z1 * math.sin(pitch)
    z2 = y1 * math.sin(pitch) + z1 * math.cos(pitch)
    return (x1, y2, z2)


def render_mesh_box(canvas: Image.Image, box, mesh_items, yaw_deg=-26.0, pitch_deg=18.0, supersample=2):
    x0, y0, x1, y1 = box
    w, h = (x1 - x0) * supersample, (y1 - y0) * supersample
    sub = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    draw = ImageDraw.Draw(sub)

    all_pts = [pt for tris, _ in mesh_items for tri in tris for pt in tri]
    xs = [p[0] for p in all_pts]
    ys = [p[1] for p in all_pts]
    zs = [p[2] for p in all_pts]
    cx = (min(xs) + max(xs)) * 0.5
    cy = (min(ys) + max(ys)) * 0.5
    cz = (min(zs) + max(zs)) * 0.5

    rot_tris = []
    px_all, py_all = [], []
    light = (-0.42, 0.62, 0.66)
    l_len = math.sqrt(sum(c * c for c in light))
    light = tuple(c / l_len for c in light)

    for tris, base_col in mesh_items:
        for v0, v1, v2 in tris:
            p0 = rot_pt(v0, cx, cy, cz, yaw_deg, pitch_deg)
            p1 = rot_pt(v1, cx, cy, cz, yaw_deg, pitch_deg)
            p2 = rot_pt(v2, cx, cy, cz, yaw_deg, pitch_deg)
            ux, uy, uz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
            vx, vy, vz = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
            nx = uy * vz - uz * vy
            ny = uz * vx - ux * vz
            nz = ux * vy - uy * vx
            n_len = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
            nx, ny, nz = nx / n_len, ny / n_len, nz / n_len
            # Two-sided shading so arbitrary STL winding looks solid & crisp
            ndotl = abs(nx * light[0] + ny * light[1] + nz * light[2])
            shade = 0.36 + 0.64 * ndotl
            z_avg = (p0[2] + p1[2] + p2[2]) / 3.0
            col = tuple(min(255, max(0, int(c * shade))) for c in base_col) + (255,)
            rot_tris.append((z_avg, p0, p1, p2, col))
            px_all.extend((p0[0], p1[0], p2[0]))
            py_all.extend((p0[1], p1[1], p2[1]))

    span_x = max(1e-3, max(px_all) - min(px_all))
    span_y = max(1e-3, max(py_all) - min(py_all))
    scale = min((w * 0.82) / span_x, (h * 0.80) / span_y)
    mid_px = (min(px_all) + max(px_all)) * 0.5
    mid_py = (min(py_all) + max(py_all)) * 0.5

    # Painter's sort: draw smallest Z first (after yaw/pitch, larger Z = closer to viewer)
    # Wait: if front is -Z before rotation, after yaw=-26 & pitch=18 let's sort ascending or check camera dir.
    # Actually camera is at +Z looking toward -Z after rotation if yaw/pitch put front toward +Z; let's sort by z_avg ascending.
    rot_tris.sort(key=lambda t: t[0])

    cx_s, cy_s = w * 0.5, h * 0.52
    for _, p0, p1, p2, col in rot_tris:
        pts2d = [
            (cx_s + (p[0] - mid_px) * scale, cy_s - (p[1] - mid_py) * scale)
            for p in (p0, p1, p2)
        ]
        draw.polygon(pts2d, fill=col)

    down = sub.resize((x1 - x0, y1 - y0), Image.Resampling.LANCZOS)
    canvas.paste(down, (x0, y0), down)


def main():
    case_t = load_stl(ENC / "ender3_s1_tft_case.stl")
    lid_t = load_stl(ENC / "ender3_s1_tft_case_lid.stl")
    base_t = load_stl(ENC / "ender3_s1_tft_base.stl")

    canvas = Image.new("RGB", (1400, 680), BG)
    d = ImageDraw.Draw(canvas)

    d.text((36, 22), "Ender 3 S1 TFT DeskHub • 3D Baskı Masaüstü Kasa (STL Paketi)", font=font(26, True), fill=TEXT)
    d.text((36, 56), "3 Parçalı Modüler Tasarım (157.5 × 91.5 × 60 mm) • Önerilen Baskı: PLA / PETG • 0.2 mm Katman • %15–20 Dolgu", font=font(14), fill=MUTED)

    # Left hero panel: assembled view (flip around Y by 152 deg so screen cutout -Z faces +Z camera!)
    d.rounded_rectangle([36, 94, 780, 646], radius=14, fill=SURFACE, outline=ACCENT, width=2)
    d.text((58, 114), "Birleşik Görünüm (Ön & Üst İzometrik)", font=font(18, True), fill=ACCENT)
    d.text((58, 140), "Gövde (Mavi-Gri) + Arka Kapak (Camgöbeği) + Eğimli Masaüstü Taban (Turuncu)", font=font(13), fill=MUTED)
    render_mesh_box(
        canvas,
        (46, 158, 770, 608),
        [(case_t, (92, 130, 178)), (lid_t, (36, 210, 235)), (base_t, (240, 155, 35))],
        yaw_deg=150.0,
        pitch_deg=-20.0,
    )
    d.text((408, 622), "Kasa + Kapak + Taban Toplam Boyut: 157.5 × 108 × 60 mm", font=font(13, True), fill=CYAN, anchor="mm")

    # Right 3 individual part cards
    parts = [
        ("1. Ana Gövde • ender3_s1_tft_case.stl", "157.5 × 91.5 × 60.0 mm • Ekran & ESP32 yuvası", case_t, (105, 145, 195), ACCENT, 150.0, -20.0),
        ("2. Arka Kapak • ender3_s1_tft_case_lid.stl", "152.5 × 85.5 × 2.4 mm • Geçmeli / vidalı kapak", lid_t, (46, 218, 240), CYAN, 155.0, -26.0),
        ("3. Masaüstü Taban • ender3_s1_tft_base.stl", "139.5 × 17.4 × 57.0 mm • Kaymaz masa ayağı", base_t, (245, 162, 42), AMBER, 150.0, -22.0),
    ]
    for idx, (title, sub, tris, col, bd_col, yaw, pitch) in enumerate(parts):
        y0 = 94 + idx * 188
        y1 = y0 + 176
        d.rounded_rectangle([802, y0, 1364, y1], radius=12, fill=CARD_BG, outline=bd_col, width=2)
        d.text((820, y0 + 14), title, font=font(15, True), fill=bd_col)
        d.text((820, y0 + 38), sub, font=font(12), fill=MUTED)
        render_mesh_box(canvas, (1110, y0 + 10, 1352, y1 - 8), [(tris, col)], yaw_deg=yaw, pitch_deg=pitch)
        d.text((820, y0 + 146), f"{len(tris)} üçgen • Destek: Gerekmez / Minimal", font=font(12), fill=TEXT)

    OUT.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(OUT, optimize=True)
    print(f"Saved {OUT}")


if __name__ == "__main__":
    main()
