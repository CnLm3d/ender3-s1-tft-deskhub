#!/usr/bin/env python3
"""Generate 40 crisp PNG assets (00..39) for USART HMI (TJC4827X243_011 480x272)."""

import math
import os
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = Path(__file__).resolve().parent.parent / "tjc_hmi" / "pics"

MARIO_SKY = (92, 148, 252)  # exact RGB888 -> RGB565 0x5CB3
DARK_SURFACE = (16, 20, 24)  # exact RGB565 0x10A3


def make_mario_bg() -> Image.Image:
    im = Image.new("RGB", (480, 272), MARIO_SKY)
    d = ImageDraw.Draw(im)

    # 2 fluffy NES clouds (clear of Mario's jump lane x=282..350)
    for cx, cy, w in [(168, 48, 52), (392, 92, 48)]:
        d.rounded_rectangle((cx - w // 2, cy - 4, cx + w // 2, cy + 10), radius=6, fill=(216, 232, 255))
        d.rounded_rectangle((cx - w // 2, cy - 6, cx + w // 2, cy + 7), radius=6, fill=(255, 255, 255))
        d.ellipse((cx - 14, cy - 16, cx + 14, cy + 4), fill=(255, 255, 255))
        d.ellipse((cx - 22, cy - 11, cx - 2, cy + 5), fill=(255, 255, 255))
        d.ellipse((cx + 2, cy - 10, cx + 20, cy + 5), fill=(255, 255, 255))

    # Bottom-left green hill (clipped cleanly by brick ground at y=208)
    d.ellipse((-4, 168, 92, 244), fill=(24, 140, 44), outline=(12, 72, 20), width=2)
    d.ellipse((14, 174, 62, 204), fill=(36, 168, 60))
    d.rounded_rectangle((22, 186, 30, 194), radius=2, fill=(14, 92, 28))
    d.rounded_rectangle((54, 192, 61, 199), radius=2, fill=(14, 92, 28))

    # 3D NES Green Warp Pipe on right (x=408..466, y=148..208)
    d.rectangle((414, 164, 460, 207), fill=(40, 176, 48), outline=(12, 56, 16), width=2)
    d.rectangle((420, 166, 427, 206), fill=(120, 236, 108))
    d.rectangle((429, 166, 432, 206), fill=(180, 255, 168))
    d.rectangle((448, 166, 458, 206), fill=(22, 112, 28))

    d.rectangle((408, 148, 466, 165), fill=(48, 196, 56), outline=(12, 56, 16), width=2)
    d.rectangle((414, 150, 422, 163), fill=(140, 244, 128))
    d.rectangle((424, 150, 427, 163), fill=(210, 255, 200))
    d.rectangle((452, 150, 464, 163), fill=(22, 112, 28))

    # Textured 2-row NES ground bricks (y=208..241)
    bs = 16
    for row_idx, ry in enumerate((208, 224)):
        d.rectangle((0, ry, 479, ry + bs - 1), fill=(200, 76, 12))
        d.line((0, ry, 479, ry), fill=(24, 12, 4))
        d.line((0, ry + 1, 479, ry + 1), fill=(248, 164, 112))
        d.line((0, ry + bs // 2, 479, ry + bs // 2), fill=(24, 12, 4))
        d.line((0, ry + bs // 2 + 1, 479, ry + bs // 2 + 1), fill=(248, 164, 112))
        offset = 0 if row_idx == 0 else bs // 2
        for gx in range(0, 480, bs):
            vx = (gx + offset) % 480
            d.line((vx, ry + 1, vx, ry + bs // 2), fill=(24, 12, 4))
            vx2 = (gx + offset + bs // 2) % 480
            d.line((vx2, ry + bs // 2, vx2, ry + bs - 1), fill=(24, 12, 4))

    # Clip top/bottom chrome cleanly above clouds & hill
    d.rectangle((0, 0, 479, 28), fill=DARK_SURFACE)
    d.rectangle((0, 242, 479, 271), fill=DARK_SURFACE)

    return im


PIX_5X7 = [
    [0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110],
    [0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110],
    [0b01110, 0b10001, 0b00001, 0b00110, 0b01000, 0b10000, 0b11111],
    [0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110],
    [0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010],
    [0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110],
    [0b01110, 0b10000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110],
    [0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000],
    [0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110],
    [0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00001, 0b01110],
]


def make_mario_block(digit: int) -> Image.Image:
    sz = 62
    im = Image.new("RGB", (sz, sz), (24, 16, 0))
    d = ImageDraw.Draw(im)

    # Vertical warm golden gradient inside 2px dark border
    for y in range(2, sz - 2):
        t = (y - 2) / (sz - 5)
        r = int(250 - 18 * t)
        g = int(192 - 42 * t)
        b = int(16 - 12 * t)
        d.line((2, y, sz - 3, y), fill=(r, g, b))

    # Top/left cream bevel + bottom/right amber shadow
    d.rectangle((2, 2, sz - 3, 4), fill=(255, 242, 168))
    d.rectangle((2, 2, 4, sz - 3), fill=(255, 242, 168))
    d.rectangle((3, sz - 5, sz - 3, sz - 3), fill=(160, 72, 0))
    d.rectangle((sz - 5, 3, sz - 3, sz - 3), fill=(160, 72, 0))

    # 4 corner rivets
    for rx, ry in [(7, 7), (sz - 11, 7), (7, sz - 11), (sz - 11, sz - 11)]:
        d.rectangle((rx, ry, rx + 3, ry + 3), fill=(116, 48, 0))
        d.point((rx + 1, ry + 1), fill=(255, 224, 140))

    # Crisp 5x7 digit at ps=5 with 2px dark shadow
    ps = 5
    ox = (sz - 5 * ps) // 2
    oy = (sz - 7 * ps) // 2
    bits = PIX_5X7[digit]
    for r in range(7):
        for c in range(5):
            if bits[r] & (1 << (4 - c)):
                px, py = ox + c * ps, oy + r * ps
                d.rectangle((px + 2, py + 2, px + ps + 1, py + ps + 1), fill=(72, 32, 0))
    for r in range(7):
        for c in range(5):
            if bits[r] & (1 << (4 - c)):
                px, py = ox + c * ps, oy + r * ps
                d.rectangle((px, py, px + ps - 1, py + ps - 1), fill=(255, 248, 232))
    return im


MARIO_STAND = [
    "....RRRRR.......",
    "...RRRRRRRRR....",
    "...BBBSSKS......",
    "..BSBSSSKSSS....",
    "..BSBBSSSKBBB...",
    "..BBSSSSBBBB....",
    "....SSSSSSS.....",
    "...RROOOR.......",
    "..RRROOORRRR....",
    ".RRRROOOORRRR...",
    ".SSRYOOOORYSS...",
    ".SSSOOOOOOSSS...",
    ".SSOOOOOOOOSS...",
    "...OOO..OOO.....",
    "..BBB....BBB....",
    ".BBBB....BBBB...",
]

MARIO_JUMP = [
    "............SSS.",
    "....RRRRR...SSS.",
    "...RRRRRRRRRSSR.",
    "...BBBSSKS..RRR.",
    "..BSBSSSKSSRRR..",
    "..BSBBSSSKBBB...",
    "..BBSSSSBBBB....",
    "....SSSSSSS.....",
    ".RRRRROOORR.....",
    "RRRRRROOORRR....",
    "SS...OOOOOO.....",
    "....OOOOOOY.....",
    "...OOOOOOOO.....",
    "..BBBOOOOOOBBB..",
    "..BBB....BBB....",
    ".........BBBB...",
]

MARIO_PAL = {
    "R": (228, 24, 24),
    "B": (132, 60, 16),
    "S": (252, 188, 132),
    "K": (16, 16, 20),
    "O": (32, 88, 236),
    "Y": (252, 208, 40),
}


def make_mario_sprite(grid: list[str]) -> Image.Image:
    im = Image.new("RGB", (36, 36), MARIO_SKY)
    d = ImageDraw.Draw(im)
    for r in range(16):
        row = grid[r]
        for c in range(16):
            col = MARIO_PAL.get(row[c])
            if col:
                x0, y0 = 2 + c * 2, 2 + r * 2
                d.rectangle((x0, y0, x0 + 1, y0 + 1), fill=col)
    return im


def make_mario_coin() -> Image.Image:
    im = Image.new("RGB", (18, 22), MARIO_SKY)
    d = ImageDraw.Draw(im)
    d.ellipse((1, 1, 16, 20), fill=(255, 208, 44), outline=(120, 64, 0), width=2)
    d.rounded_rectangle((7, 5, 10, 16), radius=1, fill=(255, 248, 208))
    d.arc((3, 3, 14, 18), start=110, end=250, fill=(255, 244, 170), width=1)
    return im


NIXIE_PATHS = [
    [(50, 4), (80, 8), (90, 30), (90, 70), (80, 92), (50, 96), (20, 92), (10, 70), (10, 30), (20, 8), (50, 4)],
    [(30, 20), (54, 5), (54, 95), (30, 95), (78, 95)],
    [(16, 24), (26, 7), (52, 4), (78, 8), (86, 24), (82, 42), (16, 95), (88, 95)],
    [(18, 14), (48, 4), (78, 12), (84, 28), (72, 44), (42, 48), (76, 54), (88, 72), (78, 90), (48, 96), (16, 86)],
    [(74, 95), (74, 5), (14, 66), (88, 66)],
    [(82, 5), (24, 5), (20, 44), (54, 42), (82, 52), (86, 74), (74, 92), (46, 96), (18, 86)],
    [(76, 12), (52, 4), (24, 14), (12, 44), (12, 76), (26, 93), (54, 96), (82, 88), (88, 66), (76, 48), (48, 44), (18, 52)],
    [(16, 6), (86, 6), (40, 95)],
    [(50, 4), (76, 9), (82, 24), (72, 41), (24, 54), (12, 72), (22, 91), (50, 96), (78, 91), (88, 72), (76, 54), (24, 41), (18, 24), (24, 9), (50, 4)],
    [(82, 48), (50, 54), (18, 44), (14, 22), (28, 7), (56, 4), (82, 16), (88, 48), (78, 82), (52, 96), (24, 90)],
]


def nixie_points(digit: int, ox: int, oy: int, w: int, h: int) -> list[tuple[int, int]]:
    if digit == 1:
        return [
            (ox + 30 * w // 100, oy + 20 * h // 100),
            (ox + 54 * w // 100, oy + 5 * h // 100),
            (ox + 54 * w // 100, oy + 95 * h // 100),
        ]
    return [(ox + px * w // 100, oy + py * h // 100) for px, py in NIXIE_PATHS[digit]]


def make_nixie_bg() -> Image.Image:
    im = Image.new("RGB", (480, 272), (10, 6, 4))
    glow = Image.new("RGBA", (480, 272), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    for tx in (18, 120, 268, 370):
        gd.ellipse((tx - 6, 42, tx + 98, 168), fill=(255, 92, 16, 36))
    glow = glow.filter(ImageFilter.GaussianBlur(18))
    im = Image.alpha_composite(im.convert("RGBA"), glow).convert("RGB")

    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 479, 28), fill=DARK_SURFACE)
    d.rectangle((0, 242, 479, 271), fill=DARK_SURFACE)

    # Shaded mahogany plinth (y=174..193)
    d.rounded_rectangle((12, 174, 468, 193), radius=4, fill=(44, 22, 10), outline=(92, 50, 24), width=1)
    d.line((15, 175, 465, 175), fill=(120, 68, 34))
    d.line((15, 191, 465, 191), fill=(22, 10, 4))
    for sx in (22, 456):
        d.ellipse((sx - 3, 181, sx + 3, 187), fill=(168, 126, 68), outline=(72, 48, 22))
    return im


def make_nixie_tube(digit: int) -> Image.Image:
    w, h = 92, 148
    im = Image.new("RGBA", (w, h), (10, 6, 4, 255))
    d = ImageDraw.Draw(im)

    # Top exhaust pip + domed glass bulb
    d.rounded_rectangle((39, 1, 53, 12), radius=5, fill=(22, 18, 22, 255), outline=(108, 114, 124, 255), width=1)
    d.rounded_rectangle((4, 8, 87, 130), radius=24, fill=(20, 10, 6, 255), outline=(92, 96, 104, 255), width=2)
    d.rounded_rectangle((8, 12, 83, 124), radius=20, fill=(24, 12, 7, 255))

    # Internal anode mica spacers & vertical support rods
    d.rectangle((16, 20, 75, 23), fill=(62, 54, 48, 255))
    d.rectangle((16, 114, 75, 117), fill=(62, 54, 48, 255))
    d.line((18, 22, 18, 115), fill=(76, 68, 62, 255), width=1)
    d.line((73, 22, 73, 115), fill=(76, 68, 62, 255), width=1)

    # Subtle hexagonal/diagonal anode wire mesh
    mesh = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    md = ImageDraw.Draw(mesh)
    for k in range(-36, 90, 10):
        md.line((10, 26 + k, 81, 26 + k + 34), fill=(64, 48, 38, 75), width=1)
        md.line((10, 26 + k + 34, 81, 26 + k), fill=(64, 48, 38, 60), width=1)
    im = Image.alpha_composite(im, mesh)

    # Faint metallic ghost '8' cathode silhouette
    ghost = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    gd = ImageDraw.Draw(ghost)
    gd.line(nixie_points(8, 22, 28, 48, 80), fill=(58, 36, 24, 120), width=2, joint="curve")
    im = Image.alpha_composite(im, ghost)

    # Lit digit wire in 3 alpha-blurred plasma glow passes
    pts = nixie_points(digit, 22, 28, 48, 80)

    def draw_digit_path(draw: ImageDraw.ImageDraw, col: tuple[int, int, int, int], width: int) -> None:
        draw.line(pts, fill=col, width=width, joint="curve")
        if digit == 1:
            draw.line((22 + 30 * 48 // 100, 28 + 95 * 80 // 100, 22 + 78 * 48 // 100, 28 + 95 * 80 // 100),
                      fill=col, width=width)

    aura = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    draw_digit_path(ImageDraw.Draw(aura), (255, 59, 0, 175), 11)
    aura = aura.filter(ImageFilter.GaussianBlur(7))
    im = Image.alpha_composite(im, aura)

    mid = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    draw_digit_path(ImageDraw.Draw(mid), (255, 140, 26, 245), 6)
    mid = mid.filter(ImageFilter.GaussianBlur(2.4))
    im = Image.alpha_composite(im, mid)

    core = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    draw_digit_path(ImageDraw.Draw(core), (255, 244, 210, 255), 2)
    im = Image.alpha_composite(im, core)

    # Curved left specular glass reflection + faint right rim sheen
    refl = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    rd = ImageDraw.Draw(refl)
    rd.arc((10, 14, 34, 88), start=125, end=225, fill=(220, 232, 245, 110), width=2)
    rd.line((11, 46, 11, 92), fill=(210, 225, 240, 75), width=2)
    rd.line((81, 34, 81, 98), fill=(180, 195, 215, 55), width=1)
    im = Image.alpha_composite(im, refl)

    # Brushed copper base collar, bakelite ring & 5 silver pins
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((9, 122, 82, 136), radius=3, fill=(116, 70, 36, 255), outline=(172, 114, 66, 255), width=1)
    d.line((12, 124, 79, 124), fill=(210, 152, 98, 255))
    d.rectangle((14, 136, 77, 141), fill=(28, 22, 20, 255))
    for px in (22, 34, 46, 58, 70):
        d.rectangle((px - 1, 141, px + 1, 147), fill=(185, 192, 202, 255))

    return im.convert("RGB")


TETRO_DEFS = [
    ("I", (32, 216, 255)),
    ("O", (255, 216, 40)),
    ("T", (184, 76, 255)),
    ("S", (68, 224, 96)),
    ("Z", (240, 56, 72)),
    ("L", (255, 144, 32)),
    ("J", (56, 120, 255)),
]


def clamp_rgb(c: tuple[int, int, int], mul: float, add: int = 0) -> tuple[int, int, int]:
    return tuple(max(0, min(255, int(ch * mul + add))) for ch in c)


def make_tetro_block(rgb: tuple[int, int, int]) -> Image.Image:
    sz = 18
    im = Image.new("RGB", (sz, sz), (8, 12, 20))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, sz - 2, sz - 2), fill=rgb)
    hi = clamp_rgb(rgb, 1.0, 90)
    sh = clamp_rgb(rgb, 0.48)
    d.line((0, 0, sz - 2, 0), fill=hi, width=2)
    d.line((0, 0, 0, sz - 2), fill=hi, width=2)
    d.line((1, sz - 2, sz - 2, sz - 2), fill=sh, width=2)
    d.line((sz - 2, 1, sz - 2, sz - 2), fill=sh, width=2)
    d.rectangle((4, 4, sz - 6, sz - 6), fill=clamp_rgb(rgb, 1.0, 26))
    d.rectangle((4, 4, 6, 6), fill=(255, 255, 255))
    return im


def draw_sun(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    core = max(8, int(r * 0.45))
    r1 = core + max(4, r // 6)
    r2 = r - 2
    for i in range(8):
        a = i * math.pi / 4.0
        d.line(
            (cx + math.cos(a) * r1, cy + math.sin(a) * r1,
             cx + math.cos(a) * r2, cy + math.sin(a) * r2),
            fill=(255, 198, 42),
            width=4,
        )
    d.ellipse((cx - core, cy - core, cx + core, cy + core), fill=(255, 190, 32))
    d.ellipse((cx - core + 4, cy - core + 4, cx + core - 4, cy + core - 4), fill=(255, 224, 96))


def draw_moon(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int, bg: tuple[int, int, int]) -> None:
    mr = int(r * 0.65)
    d.ellipse((cx - mr, cy - mr, cx + mr, cy + mr), fill=(255, 214, 102))
    ox, oy = cx + mr // 2, cy - mr // 3
    cr = int(mr * 0.80)
    d.ellipse((ox - cr, oy - cr, ox + cr, oy + cr), fill=bg)


def draw_cloud(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int, col=(226, 236, 248)) -> None:
    rl = int(r * 0.36)
    rm = int(r * 0.48)
    rr = int(r * 0.34)
    d.ellipse((cx - r // 3 - rl, cy + r // 8 - rl, cx - r // 3 + rl, cy + r // 8 + rl), fill=col)
    d.ellipse((cx - rm, cy - r // 10 - rm, cx + rm, cy - r // 10 + rm), fill=col)
    d.ellipse((cx + r // 3 - rr, cy + r // 8 - rr, cx + r // 3 + rr, cy + r // 8 + rr), fill=col)
    d.rectangle((cx - r // 3, cy + r // 8, cx + r // 3, cy + r // 8 + rl), fill=col)


def make_weather_icon(kind: str) -> Image.Image:
    # Render 2x (96x96) and downsample with LANCZOS for clean anti-aliased edges
    im = Image.new("RGB", (96, 96), DARK_SURFACE)
    d = ImageDraw.Draw(im)
    if kind == "sun":
        draw_sun(d, 48, 48, 36)
    elif kind == "moon":
        draw_moon(d, 48, 48, 36, DARK_SURFACE)
    elif kind == "partly_day":
        draw_sun(d, 36, 36, 24)
        draw_cloud(d, 52, 54, 30)
    elif kind == "partly_night":
        draw_moon(d, 36, 36, 24, DARK_SURFACE)
        draw_cloud(d, 52, 54, 30)
    elif kind == "cloud":
        draw_cloud(d, 48, 48, 34)
    elif kind == "fog":
        draw_cloud(d, 48, 40, 32, (200, 212, 228))
        for fy in (62, 72):
            d.rounded_rectangle((22, fy, 74, fy + 4), radius=2, fill=(154, 170, 192))
    elif kind == "rain":
        draw_cloud(d, 48, 38, 32)
        for rx in (32, 48, 64):
            d.line((rx, 60, rx - 8, 82), fill=(72, 184, 255), width=5)
    elif kind == "storm":
        draw_cloud(d, 48, 36, 32, (190, 202, 220))
        d.polygon([(50, 52), (38, 68), (48, 68), (42, 86), (60, 64), (50, 64)], fill=(255, 220, 48))
        for sx in (28, 68):
            d.ellipse((sx - 3, 68, sx + 3, 74), fill=(255, 255, 255))
    return im.resize((48, 48), Image.Resampling.LANCZOS)


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    saved: list[tuple[str, tuple[int, int]]] = []

    def save(name: str, img: Image.Image) -> None:
        path = OUT_DIR / name
        img.save(path, format="PNG")
        saved.append((name, img.size))

    save("00_mario_bg.png", make_mario_bg())
    for digit in range(10):
        save(f"{1 + digit:02d}_mario_blk_{digit}.png", make_mario_block(digit))
    save("11_mario_stand.png", make_mario_sprite(MARIO_STAND))
    save("12_mario_jump.png", make_mario_sprite(MARIO_JUMP))
    save("13_mario_coin.png", make_mario_coin())

    save("14_nixie_bg.png", make_nixie_bg())
    for digit in range(10):
        save(f"{15 + digit:02d}_nixie_{digit}.png", make_nixie_tube(digit))

    for idx, (label, rgb) in enumerate(TETRO_DEFS):
        save(f"{25 + idx:02d}_tetro_{label}.png", make_tetro_block(rgb))

    wx_kinds = ["sun", "moon", "partly_day", "partly_night", "cloud", "fog", "rain", "storm"]
    for idx, kind in enumerate(wx_kinds):
        save(f"{32 + idx:02d}_wx_{kind}.png", make_weather_icon(kind))

    print(f"Generated {len(saved)} PNG assets in {OUT_DIR}")
    for name, sz in saved:
        print(f"  {name}: {sz[0]}x{sz[1]}")


if __name__ == "__main__":
    main()
