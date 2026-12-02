#!/usr/bin/env python3
"""Generate studio-quality documentation visuals, schematics, and animated GIFs
for CnLm3d/ender3-s1-tft-deskhub into docs/media/."""

from pathlib import Path
import math
from PIL import Image, ImageDraw, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parent.parent
PICS = ROOT / "tjc_hmi" / "pics"
OUT = ROOT / "docs" / "media"
UPLOADS = Path(
    r"C:\Users\CASPER\.gemini\antigravity\brain\485c6ff7-e666-45c8-bc0a-c191b674c8f7\.user_uploaded"
)

PHOTO_PCB = UPLOADS / "media_1796142773218_99507a78.jpg"
PHOTO_DWIN_STOCK = UPLOADS / "media_1796146220261_afa596fa.jpg"
PHOTO_FONTS_DLG = UPLOADS / "media_1796159547727_45feff0f.jpg"


def font(size: int, bold: bool = False, mono: bool = False):
    candidates = []
    if mono:
        candidates = [
            r"C:\Windows\Fonts\consolab.ttf" if bold else r"C:\Windows\Fonts\consola.ttf",
            r"C:\Windows\Fonts\lucon.ttf",
        ]
    elif bold:
        candidates = [
            r"C:\Windows\Fonts\segoeuib.ttf",
            r"C:\Windows\Fonts\arialbd.ttf",
        ]
    else:
        candidates = [
            r"C:\Windows\Fonts\segoeui.ttf",
            r"C:\Windows\Fonts\arial.ttf",
        ]
    for p in candidates:
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


# Palette matching UI dark theme
BG = (11, 15, 23)
SURFACE = (18, 25, 38)
CARD_TOP = (24, 33, 50)
BORDER = (44, 58, 84)
ACCENT = (56, 147, 255)
AMBER = (255, 164, 0)
OK = (45, 210, 100)
ERR = (250, 62, 62)
CYAN = (36, 230, 255)
PURPLE = (168, 112, 255)
GOLD = (242, 196, 72)
TEXT = (245, 247, 250)
MUTED = (148, 163, 184)
HINGE = (30, 41, 59)


def rrect(draw, box, rad, fill=None, outline=None, width=1):
    draw.rounded_rectangle(box, radius=rad, fill=fill, outline=outline, width=width)


def draw_topbar(draw, title, pill, fetching=False, pill_ok=False):
    draw.rectangle([0, 0, 480, 28], fill=SURFACE)
    draw.line([0, 28, 480, 28], fill=BORDER, width=1)
    draw.ellipse([10, 10, 18, 18], fill=OK)
    if fetching:
        draw.ellipse([23, 11, 29, 17], fill=AMBER)
    draw.text((34 if fetching else 25, 6), title, font=font(13, True), fill=TEXT)
    if pill:
        pw = max(72, len(pill) * 8 + 18)
        px = 472 - pw
        bg = OK if pill_ok else CARD_TOP
        bd = OK if pill_ok else BORDER
        fg = (6, 23, 11) if pill_ok else ACCENT
        rrect(draw, [px, 4, px + pw, 24], 5, fill=bg, outline=bd)
        draw.text((px + pw // 2, 14), pill, font=font(12, True), fill=fg, anchor="mm")


def draw_bottomnav(draw, active_idx):
    tabs = ["Saat", "Hava", "Piyasa", "Dunya", "Alarm", "Haber", "Radyo"]
    draw.rectangle([0, 242, 480, 272], fill=SURFACE)
    draw.line([0, 241, 480, 241], fill=BORDER, width=1)
    prev_t = tabs[(active_idx + 6) % 7]
    next_t = tabs[(active_idx + 1) % 7]
    draw.text((10, 248), f"< {prev_t}", font=font(12), fill=MUTED)
    rrect(draw, [182, 244, 298, 264], 4, fill=ACCENT)
    draw.text((240, 254), tabs[active_idx], font=font(12, True), fill=BG, anchor="mm")
    for i in range(7):
        dx = 208 + i * 10
        draw.rectangle([dx, 267, dx + 6, 270], fill=AMBER if i == active_idx else BORDER)
    draw.text((470, 248), f"{next_t} >", font=font(12), fill=MUTED, anchor="ra")


SEGS = {
    "0": (1, 1, 1, 0, 1, 1, 1),
    "1": (0, 0, 1, 0, 0, 1, 0),
    "2": (1, 0, 1, 1, 1, 0, 1),
    "3": (1, 0, 1, 1, 0, 1, 1),
    "4": (0, 1, 1, 1, 0, 1, 0),
    "5": (1, 1, 0, 1, 0, 1, 1),
    "6": (1, 1, 0, 1, 1, 1, 1),
    "7": (1, 0, 1, 0, 0, 1, 0),
    "8": (1, 1, 1, 1, 1, 1, 1),
    "9": (1, 1, 1, 1, 0, 1, 1),
}


def draw_7seg(draw, x, y, w, h, t, ch, fg, dim=None):
    mask = SEGS.get(ch, (0, 0, 0, 0, 0, 0, 0))
    half = h // 2
    rects = [
        (x + t, y, w - 2 * t, t),
        (x, y + t, t, half - t - t // 2),
        (x + w - t, y + t, t, half - t - t // 2),
        (x + t, y + half - t // 2, w - 2 * t, t),
        (x, y + half + t - t // 2, t, h - half - 2 * t + t // 2),
        (x + w - t, y + half + t - t // 2, t, h - half - 2 * t + t // 2),
        (x + t, y + h - t, w - 2 * t, t),
    ]
    for i, (rx, ry, rw, rh) in enumerate(rects):
        col = fg if mask[i] else dim
        if col:
            draw.rectangle([rx, ry, rx + rw, ry + rh], fill=col)


def render_flip_clock(hh=14, mm=28, ss=45, fold_stage=None):
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "DeskHub", "Yaprak Saat")

    for cx, val in [(16, hh), (236, mm)]:
        d.rectangle([cx, 36, cx + 186, 36 + 148], fill=CARD_TOP, outline=BORDER)
        draw_7seg(d, cx + 20, 56, 62, 106, 10, str(val // 10), TEXT)
        draw_7seg(d, cx + 100, 56, 62, 106, 10, str(val % 10), TEXT)
        d.rectangle([cx + 2, 109, cx + 184, 111], fill=(0, 0, 0))
        d.rectangle([cx + 4, 106, cx + 9, 113], fill=BORDER)
        d.rectangle([cx + 177, 106, cx + 182, 113], fill=BORDER)

    # Fold animation on minute card if requested
    if fold_stage is not None:
        cx, cy, cw, ch = 236, 36, 186, 148
        midY = cy + ch // 2
        halfH = ch // 2 - 2
        if fold_stage <= 4:
            drop = (halfH * fold_stage) // 4
            d.rectangle([cx + 2, cy + 2, cx + cw - 2, cy + 2 + drop], fill=SURFACE)
            rem = halfH - drop
            if rem > 0:
                d.rectangle([cx + 2, cy + 2 + drop, cx + cw - 2, cy + 2 + drop + rem], fill=HINGE)
                d.rectangle([cx + 2, cy + 2 + drop, cx + cw - 2, cy + 2 + drop + min(2, rem)], fill=MUTED)
                d.rectangle([cx + 2, cy + drop, cx + cw - 2, cy + drop + 2], fill=(0, 0, 0))
        elif fold_stage == 5:
            d.rectangle([cx + 2, cy + 2, cx + cw - 2, cy + ch - 2], fill=CARD_TOP)
            draw_7seg(d, cx + 20, 56, 62, 106, 10, str((mm + 1) // 10), TEXT)
            draw_7seg(d, cx + 100, 56, 62, 106, 10, str((mm + 1) % 10), TEXT)
            d.rectangle([cx + 2, midY + 1, cx + cw - 2, midY + 1 + halfH], fill=HINGE)
            d.rectangle([cx + 2, midY - 1, cx + cw - 2, midY + 2], fill=MUTED)
        elif fold_stage <= 8:
            k = fold_stage - 5
            unfold = (halfH * k) // 4
            d.rectangle([cx + 2, cy + 2, cx + cw - 2, cy + ch - 2], fill=CARD_TOP)
            draw_7seg(d, cx + 20, 56, 62, 106, 10, str((mm + 1) // 10), TEXT)
            draw_7seg(d, cx + 100, 56, 62, 106, 10, str((mm + 1) % 10), TEXT)
            rem = halfH - unfold
            if rem > 0:
                d.rectangle([cx + 2, midY + 1 + unfold, cx + cw - 2, midY + 1 + halfH], fill=HINGE)
                d.rectangle([cx + 2, midY + 1 + unfold, cx + cw - 2, midY + 1 + unfold + min(2, rem)], fill=MUTED)
                if rem > 2:
                    d.rectangle([cx + 2, midY + 3 + unfold, cx + cw - 2, midY + 3 + unfold + min(3, rem - 2)], fill=(0, 0, 0))
        d.rectangle([cx + 2, cy + 73, cx + cw - 2, cy + 75], fill=(0, 0, 0))
        d.rectangle([cx + 4, cy + 70, cx + 9, cy + 77], fill=BORDER)
        d.rectangle([cx + cw - 9, cy + 70, cx + cw - 4, cy + 77], fill=BORDER)

    d.ellipse([214, 83, 224, 93], fill=ACCENT)
    d.ellipse([214, 123, 224, 133], fill=ACCENT)

    d.rectangle([428, 36, 464, 184], fill=SURFACE, outline=BORDER)
    d.text((446, 48), "SN", font=font(12, True), fill=MUTED, anchor="ma")
    d.text((446, 74), f"{ss:02d}", font=font(16, True), fill=ACCENT, anchor="ma")
    d.rectangle([441, 102, 451, 170], fill=BG)
    bh = int((ss * 68) / 59)
    if bh > 0:
        d.rectangle([441, 170 - bh, 451, 170], fill=ACCENT)

    d.rectangle([16, 192, 464, 234], fill=SURFACE, outline=BORDER)
    d.text((28, 203), "02 Ara 2026 • Çarşamba", font=font(16), fill=TEXT)
    d.text((452, 203), "12°C", font=font(16, True), fill=AMBER, anchor="ra")
    draw_bottomnav(d, 0)
    return im


def render_nixie_clock():
    im = Image.new("RGB", (480, 272), BG)
    bg_pic = Image.open(PICS / "14_nixie_bg.png").convert("RGB")
    im.paste(bg_pic.crop((0, 0, 480, 212)), (0, 29))
    d = ImageDraw.Draw(im)
    draw_topbar(d, "DeskHub", "Nixie Tüp")
    digits = [1, 4, 2, 8]
    for x, dig in zip([18, 120, 268, 370], digits):
        tube = Image.open(PICS / f"{15 + dig}_nixie_{dig}.png").convert("RGB")
        im.paste(tube, (x, 32))
    for cy in (80, 118):
        d.rectangle([232, cy - 10, 248, cy + 10], fill=(16, 10, 8), outline=(85, 80, 75))
        d.ellipse([235, cy - 5, 245, cy + 5], fill=(155, 55, 10))
        d.ellipse([237, cy - 3, 243, cy + 3], fill=(255, 145, 30))
    d.rectangle([16, 192, 464, 234], fill=(16, 12, 10), outline=(68, 44, 24))
    d.text((28, 203), "02 Ara 2026 • Çarşamba", font=font(16), fill=(238, 222, 198))
    d.text((452, 203), "12°C", font=font(16, True), fill=(255, 144, 42), anchor="ra")
    draw_bottomnav(d, 0)
    return im


def render_digital_clock():
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "DeskHub", "Dijital LED")
    d.rectangle([16, 36, 464, 184], fill=(0, 0, 0), outline=CYAN)
    d.text((28, 44), "24H", font=font(13, True), fill=CYAN)
    dim = (0, 48, 64)
    draw_7seg(d, 32, 62, 62, 102, 10, "1", CYAN, dim)
    draw_7seg(d, 104, 62, 62, 102, 10, "4", CYAN, dim)
    d.ellipse([173, 87, 183, 97], fill=CYAN)
    d.ellipse([173, 127, 183, 137], fill=CYAN)
    draw_7seg(d, 194, 62, 62, 102, 10, "2", CYAN, dim)
    draw_7seg(d, 266, 62, 62, 102, 10, "8", CYAN, dim)
    draw_7seg(d, 350, 96, 44, 68, 7, "4", CYAN, dim)
    draw_7seg(d, 402, 96, 44, 68, 7, "5", CYAN, dim)
    d.rectangle([16, 192, 464, 234], fill=(0, 0, 0), outline=CYAN)
    d.text((28, 203), "02 Ara 2026 • Çarşamba", font=font(16), fill=CYAN)
    d.text((452, 203), "12°C", font=font(16, True), fill=AMBER, anchor="ra")
    draw_bottomnav(d, 0)
    return im


def render_mario_clock(f=None):
    im = Image.new("RGB", (480, 272), BG)
    bg_pic = Image.open(PICS / "00_mario_bg.png").convert("RGB")
    im.paste(bg_pic.crop((0, 0, 480, 212)), (0, 29))
    d = ImageDraw.Draw(im)
    draw_topbar(d, "DeskHub", "Mario Saat")
    d.text((14, 34), "02 Ara Çar", font=font(14, True), fill=(255, 255, 255))
    d.text((466, 34), "Uşak 12°C", font=font(14, True), fill=(255, 230, 140), anchor="ra")

    bx = [36, 108, 212, 284]
    digits = [1, 4, 2, 8]
    for i in range(3):
        blk = Image.open(PICS / f"{1 + digits[i]:02d}_mario_blk_{digits[i]}.png").convert("RGB")
        im.paste(blk, (bx[i], 76))

    d.rectangle([187, 95, 195, 103], fill=(255, 255, 255))
    d.rectangle([187, 117, 195, 125], fill=(255, 255, 255))

    if f is None:
        blk = Image.open(PICS / "09_mario_blk_8.png").convert("RGB")
        im.paste(blk, (bx[3], 76))
        mario = Image.open(PICS / "11_mario_stand.png").convert("RGBA")
        im.paste(mario, (297, 172), mario)
    else:
        t = f / 12.0
        arc = 4.0 * t * (1.0 - t)
        mario_y = 172 - int(round(arc * 34.0))
        hit = f >= 6
        bounce = -10 if f in (6, 7) else (-5 if f in (5, 8) else 0)
        if 6 <= f <= 11:
            coin_y = 58 - (f - 5) * 4
            coin = Image.open(PICS / "13_mario_coin.png").convert("RGBA")
            im.paste(coin, (306, coin_y), coin)
        dig = 9 if hit else 8
        blk = Image.open(PICS / f"{1 + dig:02d}_mario_blk_{dig}.png").convert("RGB")
        im.paste(blk, (bx[3], 76 + bounce))
        mp = "12_mario_jump.png" if arc > 0.15 else "11_mario_stand.png"
        mario = Image.open(PICS / mp).convert("RGBA")
        im.paste(mario, (297, mario_y), mario)

    draw_bottomnav(d, 0)
    return im


TETRIS_MAP = [
    ["III", "S.L", "S.L", "O.J", "OOJ"],
    [".I.", "II.", ".I.", ".I.", "LLL"],
    ["III", "..L", "TTT", "Z..", "OOO"],
    ["LLL", "..L", "SSS", "..J", "JJJ"],
    ["S.L", "S.L", "TTT", "..J", "..J"],
    ["ZZZ", "Z..", "TTT", "..L", "OOO"],
    ["TTT", "T..", "ZZO", "ZOO", "JJO"],
    ["III", "..L", "..L", ".J.", ".J."],
    ["TTT", "S.L", "OOO", "Z.J", "ZZJ"],
    ["TTT", "S.L", "OOO", "..J", "JJJ"],
]
TETRO_PIC = {"I": "25_tetro_I.png", "O": "26_tetro_O.png", "T": "27_tetro_T.png",
             "S": "28_tetro_S.png", "Z": "29_tetro_Z.png", "L": "30_tetro_L.png", "J": "31_tetro_J.png"}


def render_tetris_clock(digits=(1, 4, 2, 8), drop_row=None, drop_y=None):
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "DeskHub", "Tetris Saat")
    fbg = (8, 17, 25)
    grid = (16, 29, 44)
    d.rectangle([12, 32, 326, 236], fill=fbg, outline=(58, 70, 96))
    for gx in range(24, 313, 18):
        d.line([gx, 33, gx, 235], fill=grid)
    for gy in range(42, 223, 18):
        d.line([13, gy, 325, gy], fill=grid)
    keys = ["Z", "I", "O", "S", "T", "L"]
    for i in range(17):
        tp = Image.open(PICS / TETRO_PIC[keys[i % 6]]).convert("RGB")
        im.paste(tp, (16 + i * 18, 216))

    col_x = [24, 90, 186, 252]
    for ci, dig in enumerate(digits):
        for r in range(5):
            if ci == 3 and drop_row is not None and r < drop_row:
                continue
            y_pos = drop_y if (ci == 3 and r == drop_row and drop_y is not None) else (114 + r * 18)
            row = TETRIS_MAP[dig % 10][r]
            for c in range(3):
                if row[c] != ".":
                    tp = Image.open(PICS / TETRO_PIC[row[c]]).convert("RGB")
                    im.paste(tp, (col_x[ci] + c * 18, y_pos))

    d.rectangle([158, 136, 172, 150], fill=GOLD)
    d.rectangle([158, 166, 172, 180], fill=GOLD)

    d.rectangle([336, 32, 468, 236], fill=SURFACE, outline=BORDER)
    d.text((402, 38), "SONRAKI", font=font(13, True), fill=CYAN, anchor="ma")
    tp_t = Image.open(PICS / "27_tetro_T.png").convert("RGB")
    for px, py in [(1, 0), (0, 1), (1, 1), (2, 1)]:
        im.paste(tp_t, (375 + px * 18, 62 + py * 18))
    d.line([346, 108, 458, 108], fill=BORDER)
    d.text((402, 124), "SN: 45", font=font(17, True), fill=CYAN, anchor="ma")
    d.text((402, 162), "02 Ara Çar", font=font(13), fill=TEXT, anchor="ma")
    d.text((402, 194), "12°C", font=font(18, True), fill=AMBER, anchor="ma")
    draw_bottomnav(d, 0)
    return im


def render_weather_page():
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "Hava • Uşak", "24s Detay", fetching=False, pill_ok=False)
    # Show clock pill in top right actually:
    rrect(d, [12, 34, 468, 144], 10, fill=SURFACE, outline=ACCENT)
    wx_p = Image.open(PICS / "34_wx_partly_day.png").convert("RGB")
    im.paste(wx_p, (40, 64))
    draw_7seg(d, 108, 54, 32, 60, 6, "1", TEXT)
    draw_7seg(d, 145, 54, 32, 60, 6, "2", TEXT)
    d.text((184, 56), "°C", font=font(20, True), fill=AMBER)
    d.text((256, 40), "Parçalı Bulutlu", font=font(17, True), fill=ACCENT)
    d.text((256, 68), "Hissedilen: 11°C", font=font(14), fill=TEXT)
    d.text((256, 90), "Nem: %58", font=font(14), fill=MUTED)
    d.text((256, 112), "Rüzgar: 14 km/s", font=font(14), fill=MUTED)

    days = [("Bugün", "34_wx_partly_day.png", "14° / 5°"),
            ("Yarın", "32_wx_sun.png", "16° / 6°"),
            ("Per", "38_wx_rain.png", "11° / 4°"),
            ("Cum", "36_wx_cloud.png", "13° / 5°")]
    for i, (lbl, icon_f, rng) in enumerate(days):
        x = 12 + i * 115
        y = 152
        rrect(d, [x, y, x + 110, y + 82], 8, fill=SURFACE, outline=AMBER if i == 0 else BORDER)
        d.text((x + 55, y + 8), lbl, font=font(13, True), fill=ACCENT, anchor="ma")
        ico = Image.open(PICS / icon_f).resize((26, 26), Image.Resampling.LANCZOS).convert("RGB")
        im.paste(ico, (x + 42, y + 29))
        d.text((x + 55, y + 60), rng, font=font(13), fill=TEXT, anchor="ma")
    draw_bottomnav(d, 1)
    return im


def render_market_page():
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "Piyasa • TCMB & Altın", "14:28")
    rows = [
        ("USD / TRY", "TCMB Satış", "34.68 TL", "+0.18%", OK, True),
        ("EUR / TRY", "TCMB Satış", "36.52 TL", "-0.12%", ERR, False),
        ("GBP / TRY", "TCMB Satış", "43.91 TL", "+0.24%", OK, False),
        ("GRAM ALTIN", "24 Ayar", "2945 TL", "+0.85%", OK, False),
        ("ONS ALTIN", "XAU / USD", "2642 $", "+0.41%", OK, False),
    ]
    for i, (nm, sub, val, chg, col, hl) in enumerate(rows):
        y = 34 + i * 41
        rrect(d, [12, y, 468, y + 38], 6, fill=SURFACE, outline=col if hl else BORDER)
        if hl:
            d.rectangle([15, y + 5, 19, y + 33], fill=col)
        tx = 26 if hl else 22
        d.text((tx, y + 4), nm, font=font(13, True), fill=col if hl else TEXT)
        d.text((tx, y + 20), sub, font=font(11), fill=MUTED)
        d.text((348, y + 9), val, font=font(16, True), fill=GOLD if "ALTIN" in nm else TEXT, anchor="ra")
        bg_b = (17, 28, 34) if col == OK else (48, 12, 18)
        rrect(d, [362, y + 8, 458, y + 30], 5, fill=bg_b)
        d.text((410, y + 19), chg, font=font(12, True), fill=col, anchor="mm")
    draw_bottomnav(d, 2)
    return im


def render_world_page():
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "Dünya Saatleri", "4 Şehir")
    cities = [
        ("İstanbul", "14:28", "Bugün • UTC+3", True),
        ("Londra", "11:28", "Bugün • UTC+0", True),
        ("New York", "06:28", "Bugün • UTC-5", True),
        ("Tokyo", "20:28", "Bugün • UTC+9", False),
    ]
    for i, (c, t, sub, day) in enumerate(cities):
        x = 12 + (i % 2) * 232
        y = 36 + (i // 2) * 104
        rrect(d, [x, y, x + 224, y + 96], 9, fill=SURFACE, outline=BORDER)
        d.ellipse([x + 203, y + 11, x + 213, y + 21], fill=AMBER if day else CYAN)
        d.text((x + 12, y + 8), c, font=font(16, True), fill=ACCENT)
        d.text((x + 12, y + 34), t, font=font(28, True), fill=TEXT)
        d.text((x + 12, y + 74), sub, font=font(12), fill=MUTED)
    draw_bottomnav(d, 3)
    return im


def render_alarm_page():
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "Alarmlar", "AKTİF", pill_ok=True)
    alarms = [("07:30", "Sabah Alarmı • Hafta İçi", True, True),
              ("13:00", "Öğle Molası • Her Gün", False, False),
              ("22:30", "Gece Hatırlatma • Her Gün", True, False)]
    for i, (tm_s, sub, en, foc) in enumerate(alarms):
        y = 38 + i * 60
        bg = CARD_TOP if foc else SURFACE
        bd = ACCENT if foc else (OK if en else BORDER)
        d.rectangle([14, y, 466, y + 54], fill=bg, outline=bd)
        if foc:
            d.rectangle([18, y + 6, 22, y + 48], fill=ACCENT)
        d.text((32, y + 6), tm_s, font=font(20, True), fill=TEXT if en else MUTED)
        d.text((32, y + 32), sub, font=font(12), fill=MUTED)
        d.rectangle([368, y + 13, 450, y + 41], fill=OK if en else BG, outline=OK if en else BORDER)
        d.text((409, y + 27), "AÇIK" if en else "KAPALI", font=font(12, True), fill=(6, 23, 11) if en else TEXT, anchor="mm")
    d.text((240, 224), "Bas: Aç/Kapa • 2x: Düzenle • Bas+Sol: Çık", font=font(12), fill=AMBER, anchor="ma")
    draw_bottomnav(d, 4)
    return im


def render_news_page():
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "Haber • Teknoloji", "AKTİF", pill_ok=True)
    rrect(d, [12, 36, 468, 204], 10, fill=SURFACE, outline=ACCENT)
    d.text((26, 46), "Teknoloji", font=font(13, True), fill=ACCENT)
    d.text((454, 46), "2 / 10", font=font(13), fill=MUTED, anchor="ra")
    d.text((26, 76), "ESP32 & Ender 3 S1 Ekranı", font=font(18, True), fill=TEXT)
    d.text((26, 104), "921600 Baud USART HMI ile", font=font(18, True), fill=TEXT)
    d.text((26, 132), "Masaüstü İstasyonuna Dönüştü", font=font(18, True), fill=TEXT)
    d.line([26, 170, 454, 170], fill=BORDER)
    d.text((26, 178), "CnLm3d Lab • DeskHub TR", font=font(13, True), fill=AMBER)
    d.text((454, 178), "14:20", font=font(13), fill=MUTED, anchor="ra")
    d.text((240, 214), "Çevir: Haber • Bas: Konu • Bas+Sol: Çık", font=font(12), fill=AMBER, anchor="ma")
    draw_bottomnav(d, 5)
    return im


def render_music_page():
    im = Image.new("RGB", (480, 272), BG)
    d = ImageDraw.Draw(im)
    draw_topbar(d, "İnternet Radyosu", "AKTİF", pill_ok=True)
    radio_col = (29, 185, 84)
    d.rectangle([12, 34, 468, 64], fill=SURFACE, outline=radio_col)
    d.text((24, 41), "4/8 • JoyTürk Akustik (Çalıyor)", font=font(13, True), fill=TEXT)
    d.rectangle([12, 70, 468, 156], fill=SURFACE, outline=radio_col)
    d.text((24, 76), "CANLI MP3 • ICY", font=font(12, True), fill=radio_col)
    d.text((24, 98), "Mor ve Ötesi - Bir Derdim Var", font=font(17, True), fill=TEXT)
    for i in range(8):
        cL = ERR if i >= 6 else (AMBER if i >= 4 else radio_col)
        cR = ERR if i >= 6 else (AMBER if i >= 4 else radio_col)
        if i >= 7:
            cR = BORDER
        d.rectangle([26 + i * 26, 138, 48 + i * 26, 149], fill=cL)
        d.rectangle([26 + (i + 8) * 26 + 12, 138, 48 + (i + 8) * 26 + 12, 149], fill=cR)
    d.rectangle([12, 160, 468, 182], fill=SURFACE, outline=BORDER)
    d.text((22, 164), "Ses: %70", font=font(12), fill=TEXT)
    d.rectangle([114, 166, 390, 176], fill=BG)
    d.rectangle([114, 166, 114 + int(276 * 0.7), 176], fill=radio_col)
    d.text((460, 164), "2x: Ses", font=font(12), fill=MUTED, anchor="ra")

    d.rectangle([12, 188, 162, 230], fill=radio_col, outline=radio_col)
    d.text((87, 209), "Bas: Durdur", font=font(15, True), fill=(6, 23, 11), anchor="mm")
    d.rectangle([172, 188, 468, 230], fill=SURFACE, outline=radio_col)
    d.text((320, 209), "2x: Ses | Bas+Sol: Çık", font=font(13), fill=TEXT, anchor="mm")
    draw_bottomnav(d, 6)
    return im


def make_pcb_pinout():
    canvas = Image.new("RGB", (1200, 720), BG)
    d = ImageDraw.Draw(canvas)
    d.text((36, 24), "Creality Ender 3 S1 Ekran PCB & 10-Pin IDC Bağlantı Haritası", font=font(26, True), fill=TEXT)
    d.text((36, 58), "Model: TJC4827X243_011N / P04 • 4.3\" 480×272 • Besleme: VCC 5–12V • SD Kart Güncelleme & Buzzer", font=font(15), fill=MUTED)

    raw = Image.open(PHOTO_PCB).convert("RGB")
    # Tight crop strictly to black screen housing (removes all desk/hand background)
    pcb = raw.crop((78, 115, 502, 895))
    pcb = ImageOps.contain(pcb, (390, 610), Image.Resampling.LANCZOS)
    px, py = 46, 95
    rrect(d, [px - 8, py - 8, px + pcb.width + 8, py + pcb.height + 8], 12, fill=SURFACE, outline=BORDER, width=2)
    canvas.paste(pcb, (px, py))

    # Callout pins on right side
    rx = 485
    rrect(d, [rx, 95, 1164, 380], 14, fill=SURFACE, outline=ACCENT, width=2)
    d.text((rx + 20, 112), "10-Pin IDC Soket Pinout (Arka Yüz Üstten Görünüm)", font=font(18, True), fill=ACCENT)

    # 2x5 pin header graphic
    cols = [
        ("GND", "Ortak Şase", MUTED),
        ("B", "GPIO 19 (Enc B)", GOLD),
        ("ENT", "GPIO 23 (Buton)", PURPLE),
        ("RX", "GPIO 17 (ESP TX)", CYAN),
        ("NC", "Boş", BORDER),
    ]
    rows_top = [
        ("VCC", "5V (VIN/USB)", ERR),
        ("A", "GPIO 18 (Enc A)", GOLD),
        ("BEEP", "GPIO 27 (Buzzer)", AMBER),
        ("TX", "GPIO 16 (ESP RX)", OK),
        ("NC", "Boş", BORDER),
    ]
    gx0, gy0 = rx + 24, 155
    for idx, (lbl, desc, col) in enumerate(cols):
        bx = gx0 + idx * 128
        rrect(d, [bx, gy0, bx + 116, gy0 + 46], 7, fill=CARD_TOP, outline=col, width=2)
        d.text((bx + 58, gy0 + 13), lbl, font=font(14, True, True), fill=col, anchor="mm")
        d.text((bx + 58, gy0 + 33), desc, font=font(10), fill=TEXT, anchor="mm")
    gy1 = gy0 + 58
    for idx, (lbl, desc, col) in enumerate(rows_top):
        bx = gx0 + idx * 128
        rrect(d, [bx, gy1, bx + 116, gy1 + 46], 7, fill=CARD_TOP, outline=col, width=2)
        d.text((bx + 58, gy1 + 13), lbl, font=font(14, True, True), fill=col, anchor="mm")
        d.text((bx + 58, gy1 + 33), desc, font=font(10), fill=TEXT, anchor="mm")

    d.text((rx + 24, 282), "KRİTİK UART ÇAPRAZ BAĞLANTI:", font=font(14, True), fill=CYAN)
    d.text((rx + 24, 306), "• Ekran TX  -->  ESP32 GPIO 16 (UART2 RX)   [921600 Baud]", font=font(13, False, True), fill=OK)
    d.text((rx + 24, 330), "• Ekran RX  <--  ESP32 GPIO 17 (UART2 TX)   [3.3V TTL Uyumlu]", font=font(13, False, True), fill=CYAN)
    d.text((rx + 24, 354), "• Ekran VCC = 5V–12V (ESP32 VIN / 5V pini doğrudan besler)", font=font(13), fill=MUTED)

    # Lower callout cards
    rrect(d, [rx, 400, 1164, 540], 14, fill=SURFACE, outline=GOLD, width=2)
    d.text((rx + 20, 416), "Donanım Bileşenleri & Protokol", font=font(18, True), fill=GOLD)
    d.text((rx + 20, 448), "1. MicroSD Yuvası (Sağ Orta): FAT32 karta atılan .tft (513 KB) flash'a yüklenir.", font=font(13), fill=TEXT)
    d.text((rx + 20, 474), "2. Dahili Buzzer (Sol Alt): GPIO 27 üzerinden döner buton sesi ve alarm çalar.", font=font(13), fill=TEXT)
    d.text((rx + 20, 500), "3. TJC4827X243_011_P04: Stok Creality DWIN yazılımından USART HMI X2'ye geçildi.", font=font(13), fill=TEXT)

    rrect(d, [rx, 558, 1164, 695], 14, fill=SURFACE, outline=OK, width=2)
    d.text((rx + 20, 574), "Opsiyonel Genişleme Pinleri (Radyo + Ambilight LED)", font=font(18, True), fill=OK)
    d.text((rx + 20, 608), "• PCM5102A DAC: BCK=GPIO 26 | LRCK=GPIO 25 | DIN=GPIO 22 | XSMT=3.3V", font=font(13, False, True), fill=TEXT)
    d.text((rx + 20, 634), "• WS2812B LED (1-60): DATA = GPIO 4 (Web UI üzerinden 16 WLED efekti)", font=font(13, False, True), fill=TEXT)
    d.text((rx + 20, 660), "• Kurtarma / Portal: Açılışta rotary buton veya BOOT (GPIO 0) 1.5sn -> Wi-Fi", font=font(13), fill=MUTED)

    # Leader lines from PCB features to callout panel
    d.line([px + 255, py + 72, rx, 210], fill=ACCENT, width=3)
    d.line([px + 290, py + 230, rx, 452], fill=GOLD, width=3)
    d.line([px + 120, py + 470, rx, 480], fill=AMBER, width=3)

    canvas.save(OUT / "pcb_back_pinout.png", optimize=True)


def make_dev_journey():
    canvas = Image.new("RGB", (1200, 540), BG)
    d = ImageDraw.Draw(canvas)
    d.text((40, 22), "Geliştirme Yolculuğu: Kısıtlı Stok DWIN → Özgür 921600 Baud USART HMI X2", font=font(24, True), fill=TEXT)
    d.text((40, 54), "Creality stok yazılımının 272×480 dikey kilitleri ve grafik reddi kırılarak 480×272 yatay 3–20 ms akıcı arayüze geçildi", font=font(14), fill=MUTED)

    # Left card: Stock DWIN
    rrect(d, [40, 92, 565, 505], 14, fill=SURFACE, outline=ERR, width=2)
    d.text((62, 108), "ÖNCE • Stok Creality DWIN Modu", font=font(18, True), fill=ERR)
    raw = Image.open(PHOTO_DWIN_STOCK).convert("RGB")
    # Strict crop strictly inside black bezel (no desk, no wires)
    stock = raw.crop((78, 132, 494, 792))
    stock = ImageOps.contain(stock, (185, 290), Image.Resampling.LANCZOS)
    canvas.paste(stock, (64, 150))

    lx = 270
    bullets_l = [
        ("[X] Donanım 272×480 dikey kilitli", ERR),
        ("[X] Yavaş 115200 baud UART darboğazı", ERR),
        ("[X] 0x23 ICON_Show komutu yok", ERR),
        ("[-] Büyük font yok (6×10 piksel ölçekli)", MUTED),
        ("[-] Kare çizim ~250–500 ms gecikme", MUTED),
    ]
    for idx, (txt, col) in enumerate(bullets_l):
        d.text((lx, 175 + idx * 46), txt, font=font(14, True), fill=col)

    # Drawn vector arrow
    d.rectangle([570, 276, 586, 284], fill=OK)
    d.polygon([(584, 268), (597, 280), (584, 292)], fill=OK)

    # Right card: USART HMI X2
    rrect(d, [600, 92, 1160, 505], 14, fill=SURFACE, outline=OK, width=2)
    d.text((622, 108), "SONRA • Özel USART HMI X2 (.tft 513 KB)", font=font(18, True), fill=OK)
    nix = render_nixie_clock()
    nix_scaled = nix.resize((480, 272), Image.Resampling.LANCZOS)
    rrect(d, [638, 146, 1122, 422], 8, fill=(0, 0, 0), outline=CYAN, width=2)
    canvas.paste(nix_scaled, (640, 148))
    d.text((640, 442), "[OK] Doğal 480×272 Yatay • 921600 Baud Otomatik Anlaşma", font=font(15, True), fill=OK)
    d.text((640, 468), "[OK] 40 Stüdyo PNG + 4 UTF-8 Türkçe Font • 3–20 ms Kare", font=font(14), fill=CYAN)

    canvas.save(OUT / "dev_journey_before_after.png", optimize=True)


def make_clock_themes_all():
    themes = [
        ("1. Yaprak Saat (Mekanik Flip)", render_flip_clock()),
        ("2. IN-18 Nixie Tüp (PNG + Neon Glow)", render_nixie_clock()),
        ("3. Dijital 7-Segment LED", render_digital_clock()),
        ("4. Mario Saat (Parabolik Zıplama)", render_mario_clock()),
        ("5. Tetris Saat (Düşen Bloklar)", render_tetris_clock()),
    ]
    canvas = Image.new("RGB", (1540, 710), BG)
    d = ImageDraw.Draw(canvas)
    d.text((32, 20), "Ender 3 S1 DeskHub • 5 Farklı 480×272 Saat Teması", font=font(26, True), fill=TEXT)
    d.text((32, 54), "Stüdyo PNG varlıklarıyla donanım hızlandırmalı çizim — Saat ekranında tek tıkla temalar arası geçiş", font=font(14), fill=MUTED)

    positions = [(32, 92), (532, 92), (1032, 92), (282, 396), (782, 396)]
    for (title, img), (x, y) in zip(themes, positions):
        rrect(d, [x - 4, y - 4, x + 484, y + 298], 10, fill=SURFACE, outline=BORDER)
        canvas.paste(img, (x, y))
        d.text((x + 240, y + 285), title, font=font(14, True), fill=ACCENT, anchor="mm")

    canvas.save(OUT / "clock_themes_all.png", optimize=True)


def make_pages_showcase():
    pages = [
        ("Hava Durumu (4-Satır Kart)", render_weather_page()),
        ("Piyasa (TCMB & Altın)", render_market_page()),
        ("Dünya Saatleri (4 Şehir)", render_world_page()),
        ("Alarmlar (Tıkla: AKTİF)", render_alarm_page()),
        ("Haberler (Google RSS TR)", render_news_page()),
        ("İnternet Radyosu (PCM5102A)", render_music_page()),
    ]
    canvas = Image.new("RGB", (1540, 710), BG)
    d = ImageDraw.Draw(canvas)
    d.text((32, 20), "Tüm Bilgi, Medya ve Kontrol Sayfaları (480×272)", font=font(26, True), fill=TEXT)
    d.text((32, 54), "Çevir: Sayfa Değiştir  •  Tıkla: Sayfa Kontrolü Aç [AKTİF]  •  Bas+Sol: Çık  •  Uzun Bas: Ana Menü", font=font(14), fill=MUTED)

    for idx, (title, img) in enumerate(pages):
        col = idx % 3
        row = idx // 3
        x = 32 + col * 500
        y = 92 + row * 302
        rrect(d, [x - 4, y - 4, x + 484, y + 298], 10, fill=SURFACE, outline=BORDER)
        canvas.paste(img, (x, y))
        d.text((x + 240, y + 285), title, font=font(14, True), fill=CYAN, anchor="mm")

    canvas.save(OUT / "pages_showcase.png", optimize=True)


def make_wiring_diagram():
    canvas = Image.new("RGB", (1200, 640), BG)
    d = ImageDraw.Draw(canvas)
    d.text((36, 22), "ESP32 DeskHub • Ender 3 S1 Sistem Bağlantı Şeması", font=font(26, True), fill=TEXT)
    d.text((36, 54), "Ana Ekran + Rotary Encoder + Buzzer (10-Pin IDC) ve Opsiyonel PCM5102A MP3 DAC / WS2812B LED", font=font(14), fill=MUTED)

    # Left: Ender 3 S1 Display
    rrect(d, [36, 108, 346, 590], 14, fill=SURFACE, outline=ACCENT, width=2)
    d.text((191, 134), "Ender 3 S1 Ekran", font=font(19, True), fill=ACCENT, anchor="mm")
    d.text((191, 158), "TJC4827X243_011N (10-Pin)", font=font(12), fill=MUTED, anchor="mm")

    left_pins = [
        (200, "VCC (5-12V)", ERR),
        (246, "GND", MUTED),
        (292, "TX (Ekran Çıkışı)", OK),
        (338, "RX (Ekran Girişi)", CYAN),
        (394, "Encoder A", GOLD),
        (440, "Encoder B", GOLD),
        (486, "ENT (Buton)", PURPLE),
        (532, "BEEP (+ Buzzer)", AMBER),
    ]

    # Center: ESP32 DevKit
    rrect(d, [440, 108, 760, 590], 14, fill=CARD_TOP, outline=CYAN, width=2)
    d.text((600, 134), "ESP32 DevKit V1", font=font(19, True), fill=CYAN, anchor="mm")
    d.text((600, 158), "Wi-Fi • UART2 921600 • I2S • RMT", font=font(12), fill=MUTED, anchor="mm")

    esp_left = [
        (200, "VIN / 5V", ERR),
        (246, "GND", MUTED),
        (292, "GPIO 16 (RX2)", OK),
        (338, "GPIO 17 (TX2)", CYAN),
        (394, "GPIO 18 (ISR)", GOLD),
        (440, "GPIO 19 (ISR)", GOLD),
        (486, "GPIO 23 (BTN)", PURPLE),
        (532, "GPIO 27 (PWM)", AMBER),
    ]

    for (ly, ltxt, col), (ry, rtxt, _) in zip(left_pins, esp_left):
        d.line([346, ly, 440, ry], fill=col, width=4)
        rrect(d, [200, ly - 15, 336, ly + 15], 6, fill=BG, outline=col)
        d.text((268, ly), ltxt, font=font(12, True, True), fill=col, anchor="mm")
        rrect(d, [450, ry - 15, 586, ry + 15], 6, fill=BG, outline=col)
        d.text((518, ry), rtxt, font=font(12, True, True), fill=col, anchor="mm")

    # Right Top: PCM5102A
    rrect(d, [854, 108, 1164, 344], 14, fill=SURFACE, outline=OK, width=2)
    d.text((1009, 134), "PCM5102A DAC (Opsiyonel)", font=font(17, True), fill=OK, anchor="mm")
    d.text((1009, 156), "I2S MP3 İnternet Radyosu", font=font(12), fill=MUTED, anchor="mm")

    esp_rt = [
        (195, "GPIO 26 (BCK)", "BCK", OK),
        (235, "GPIO 25 (WS)", "LCK", OK),
        (275, "GPIO 22 (DOUT)", "DIN", OK),
        (315, "3.3V / GND", "VIN / XSMT", CYAN),
    ]
    for y, el, rl, col in esp_rt:
        d.line([760, y, 854, y], fill=col, width=4)
        rrect(d, [612, y - 13, 750, y + 13], 6, fill=BG, outline=col)
        d.text((681, y), el, font=font(11, True, True), fill=col, anchor="mm")
        rrect(d, [864, y - 13, 1002, y + 13], 6, fill=BG, outline=col)
        d.text((933, y), rl, font=font(11, True, True), fill=col, anchor="mm")

    # Right Bottom: WS2812B
    rrect(d, [854, 374, 1164, 590], 14, fill=SURFACE, outline=AMBER, width=2)
    d.text((1009, 400), "WS2812B LED (Opsiyonel)", font=font(17, True), fill=AMBER, anchor="mm")
    d.text((1009, 422), "1–60 Adet • 16 WLED Efekti", font=font(12), fill=MUTED, anchor="mm")

    esp_rb = [
        (465, "GPIO 4 (DATA)", "DIN (330Ω)", AMBER),
        (510, "VIN / 5V", "+5V LED", ERR),
        (555, "GND", "GND Ortak", MUTED),
    ]
    for y, el, rl, col in esp_rb:
        d.line([760, y, 854, y], fill=col, width=4)
        rrect(d, [612, y - 13, 750, y + 13], 6, fill=BG, outline=col)
        d.text((681, y), el, font=font(11, True, True), fill=col, anchor="mm")
        rrect(d, [864, y - 13, 1002, y + 13], 6, fill=BG, outline=col)
        d.text((933, y), rl, font=font(11, True, True), fill=col, anchor="mm")

    canvas.save(OUT / "wiring_diagram.png", optimize=True)


def make_usart_font_guide():
    raw = Image.open(PHOTO_FONTS_DLG).convert("RGB")
    canvas = Image.new("RGB", (1120, 620), BG)
    d = ImageDraw.Draw(canvas)
    d.text((28, 18), "USART HMI UTF-8 Türkçe Font Optimizasyonu (24,1 MB → 513 KB)", font=font(23, True), fill=TEXT)
    d.text((28, 50), "Yalnızca ilk 3 Latin bloğu (01, 02, 03 = 384 karakter) seçilerek flash sınırı aşımı önlenir", font=font(14), fill=MUTED)

    canvas.paste(raw, (28, 86))
    # Highlight 01, 02, 03 checkboxes on the uploaded screenshot
    # Screenshot placed at (28, 86), size 1024x533
    d.rectangle([28 + 15, 86 + 38, 28 + 345, 86 + 114], outline=OK, width=4)
    rrect(d, [28 + 355, 86 + 44, 28 + 770, 86 + 106], 8, fill=(14, 42, 26), outline=OK, width=2)
    d.text((28 + 370, 86 + 54), "SADECE BU 3 KUTUYU İŞARETLE (Selectchars: 384)", font=font(14, True), fill=OK)
    d.text((28 + 370, 86 + 78), "01: ASCII  |  02: ÇçÖöÜü°·  |  03: ĞğİıŞş", font=font(13), fill=TEXT)

    rrect(d, [28 + 755, 86 + 445, 28 + 905, 86 + 522], 8, fill=(14, 42, 26), outline=CYAN, width=2)
    d.text((28 + 830, 86 + 462), "Onayla (确认)", font=font(13, True), fill=CYAN, anchor="mm")

    canvas.save(OUT / "usart_hmi_fonts_guide.png", optimize=True)


def make_gifs():
    # 1. Flip Clock GIF (steady -> 8-step fold -> settled)
    flip_frames = [render_flip_clock(14, 28, 59) for _ in range(4)]
    for st in range(1, 9):
        flip_frames.append(render_flip_clock(14, 28, 59, fold_stage=st))
    for s2 in range(6):
        flip_frames.append(render_flip_clock(14, 29, s2))
    flip_durs = [250] * 4 + [70, 70, 70, 70, 60, 75, 75, 75] + [280] * 6
    flip_frames[0].save(
        OUT / "anim_flip_clock.gif",
        save_all=True,
        append_images=flip_frames[1:],
        duration=flip_durs,
        loop=0,
    )

    # 2. Mario Clock GIF
    mario_frames = [render_mario_clock(None) for _ in range(4)]
    for f in range(13):
        mario_frames.append(render_mario_clock(f))
    for _ in range(4):
        im_done = render_mario_clock(12)
        mario_frames.append(im_done)
    mario_durs = [220] * 4 + [55] * 13 + [240] * 4
    mario_frames[0].save(
        OUT / "anim_mario_clock.gif",
        save_all=True,
        append_images=mario_frames[1:],
        duration=mario_durs,
        loop=0,
    )

    # 3. Tetris Clock GIF (digit 8 -> 9 row 4..0 falling)
    tet_frames = [render_tetris_clock((1, 4, 2, 8)) for _ in range(3)]
    for r in range(4, -1, -1):
        target_y = 114 + r * 18
        for cur_y in range(42, target_y + 1, 36):
            tet_frames.append(render_tetris_clock((1, 4, 2, 9), drop_row=r, drop_y=cur_y))
        tet_frames.append(render_tetris_clock((1, 4, 2, 9), drop_row=r, drop_y=target_y))
    tet_frames.extend([render_tetris_clock((1, 4, 2, 9)) for _ in range(5)])
    tet_durs = [220] * 3 + [55] * (len(tet_frames) - 8) + [260] * 5
    tet_frames[0].save(
        OUT / "anim_tetris_clock.gif",
        save_all=True,
        append_images=tet_frames[1:],
        duration=tet_durs,
        loop=0,
    )


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    make_pcb_pinout()
    make_dev_journey()
    make_clock_themes_all()
    make_pages_showcase()
    make_wiring_diagram()
    make_usart_font_guide()
    make_gifs()
    print(f"Generated {len(list(OUT.iterdir()))} media files in {OUT}")


if __name__ == "__main__":
    main()
