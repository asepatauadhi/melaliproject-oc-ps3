#!/usr/bin/env python3
"""
MelaliProject OC (PS3 HEN) - Dark Titanium Cyber Telemetry Asset & Font Generator
Generates:
  1. assets/melaliproject_logo.png (1024x1024) - High-res MelaliProject Cyber Emblem
  2. pkgfiles/ICON0.PNG            (320x176)   - PS3 XMB Icon (Dark Titanium + Neon Cyan/Violet)
  3. pkgfiles/PIC1.PNG             (1920x1080) - PS3 XMB Full-HD Cyber Telemetry Wallpaper
  4. include/font_atlas.h & source/font_atlas.c - Crisp anti-aliased RGBA font atlas for tiny3d
"""

import math
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS_DIR = os.path.join(ROOT, "assets")
PKGFILES = os.path.join(ROOT, "pkgfiles")
INCLUDE_DIR = os.path.join(ROOT, "include")
SOURCE_DIR = os.path.join(ROOT, "source")

os.makedirs(ASSETS_DIR, exist_ok=True)
os.makedirs(os.path.join(PKGFILES, "USRDIR"), exist_ok=True)
os.makedirs(INCLUDE_DIR, exist_ok=True)
os.makedirs(SOURCE_DIR, exist_ok=True)

FONT_CANDIDATES = [
    "/system/fonts/Roboto-Bold.ttf",
    "/system/fonts/Roboto-Medium.ttf",
    "/system/fonts/Roboto-Regular.ttf",
]
FONT_REG_CANDIDATES = [
    "/system/fonts/Roboto-Regular.ttf",
    "/system/fonts/DroidSans.ttf",
]


def find_font(candidates):
    for p in candidates:
        if os.path.exists(p):
            return p
    return None


FONT_BOLD_PATH = find_font(FONT_CANDIDATES)
FONT_REG_PATH = find_font(FONT_REG_CANDIDATES) or FONT_BOLD_PATH


def load_font(size, bold=False):
    path = FONT_BOLD_PATH if bold else FONT_REG_PATH
    if path:
        return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def draw_glow(base, cx, cy, radius, color_rgb, max_alpha):
    overlay = Image.new("RGBA", base.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    r, g, b = color_rgb
    steps = 28
    for i in range(steps, 0, -1):
        frac = i / steps
        rad = int(radius * frac)
        alpha = int(max_alpha * ((1.0 - frac) ** 2.1) * 0.20)
        if alpha > 0 and rad > 0:
            draw.ellipse([cx - rad, cy - rad, cx + rad, cy + rad], fill=(r, g, b, alpha))
    return Image.alpha_composite(base, overlay)


def draw_hex_points(cx, cy, radius, rot_deg=-30):
    pts = []
    for i in range(6):
        ang = math.radians(rot_deg + i * 60)
        pts.append((cx + math.cos(ang) * radius, cy + math.sin(ang) * radius))
    return pts


def draw_cyber_grid(img, spacing=40, line_col=(0, 240, 255, 14)):
    overlay = Image.new("RGBA", img.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    w, h = img.size
    for x in range(0, w, spacing):
        draw.line([(x, 0), (x, h)], fill=line_col, width=1)
    for y in range(0, h, spacing):
        draw.line([(0, y), (w, y)], fill=line_col, width=1)
    return Image.alpha_composite(img, overlay)


def draw_emblem(base, cx, cy, size):
    """Draw the signature MelaliProject Cyber Hexagonal Telemetry Emblem."""
    overlay = Image.new("RGBA", base.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)

    # Outer glowing telemetry ring (270 deg)
    r_arc = size * 0.48
    bbox = [cx - r_arc, cy - r_arc, cx + r_arc, cy + r_arc]
    stroke = max(2, int(size * 0.024))
    draw.arc(bbox, start=135, end=315, fill=(0, 240, 255, 220), width=stroke)
    draw.arc(bbox, start=315, end=405, fill=(139, 92, 246, 235), width=stroke)

    # Tick notches around outer ring
    for deg in range(135, 406, 18):
        rad = math.radians(deg)
        r1 = size * 0.435
        r2 = size * 0.46
        x1, y1 = cx + math.cos(rad) * r1, cy + math.sin(rad) * r1
        x2, y2 = cx + math.cos(rad) * r2, cy + math.sin(rad) * r2
        col = (0, 240, 255, 160) if deg < 315 else (139, 92, 246, 200)
        draw.line([(x1, y1), (x2, y2)], fill=col, width=max(1, int(size * 0.008)))

    # Dark Titanium Hex Shield
    hex_outer = draw_hex_points(cx, cy, size * 0.39, rot_deg=-90)
    hex_inner = draw_hex_points(cx, cy, size * 0.345, rot_deg=-90)
    draw.polygon(hex_outer, fill=(17, 22, 34, 245), outline=(0, 240, 255, 190))
    draw.polygon(hex_inner, fill=(11, 15, 24, 250), outline=(139, 92, 246, 110))

    # Geometric Twin-Wing "M" Monogram with Overclock Spark Core
    s = size * 0.19
    # Left cyan wing of 'M'
    left_wing = [
        (cx - s * 0.98, cy + s * 0.72),
        (cx - s * 0.98, cy - s * 0.72),
        (cx - s * 0.56, cy - s * 0.72),
        (cx,            cy + s * 0.08),
        (cx,            cy + s * 0.52),
        (cx - s * 0.58, cy - s * 0.26),
        (cx - s * 0.58, cy + s * 0.72),
    ]
    draw.polygon(left_wing, fill=(0, 240, 255, 255))

    # Right electric violet wing of 'M'
    right_wing = [
        (cx + s * 0.98, cy + s * 0.72),
        (cx + s * 0.98, cy - s * 0.72),
        (cx + s * 0.56, cy - s * 0.72),
        (cx,            cy + s * 0.08),
        (cx,            cy + s * 0.52),
        (cx + s * 0.58, cy - s * 0.26),
        (cx + s * 0.58, cy + s * 0.72),
    ]
    draw.polygon(right_wing, fill=(139, 92, 246, 255))

    # Center white-cyan overclock diamond spark
    d = s * 0.22
    diamond = [
        (cx, cy - d * 1.35),
        (cx + d * 0.85, cy - d * 0.1),
        (cx, cy + d * 0.95),
        (cx - d * 0.85, cy - d * 0.1),
    ]
    draw.polygon(diamond, fill=(235, 252, 255, 255))

    return Image.alpha_composite(base, overlay)


def generate_logo_hires():
    w, h = 1024, 1024
    img = Image.new("RGBA", (w, h), (8, 11, 18, 255))
    img = draw_cyber_grid(img, spacing=48, line_col=(0, 240, 255, 16))
    img = draw_glow(img, 360, 360, 480, (0, 240, 255), 175)
    img = draw_glow(img, 680, 620, 480, (139, 92, 246), 175)
    img = draw_emblem(img, 512, 430, 620)

    draw = ImageDraw.Draw(img)
    draw.text((512, 795), "MELALIPROJECT", font=load_font(76, bold=True), fill=(245, 250, 255, 255), anchor="mm")
    draw.text((512, 862), "PS3 HEN OVERCLOCK & FPS STABILIZER", font=load_font(28, bold=False), fill=(0, 240, 255, 230), anchor="mm")

    # Accent telemetry pill
    draw.rounded_rectangle([322, 902, 702, 948], radius=23, fill=(18, 25, 40, 230), outline=(0, 240, 255, 140), width=2)
    draw.ellipse([348, 918, 362, 932], fill=(16, 185, 129, 255))
    draw.text((525, 925), "DARK TITANIUM TELEMETRY  •  V1.0", font=load_font(18, bold=True), fill=(210, 224, 242, 255), anchor="mm")

    out = os.path.join(ASSETS_DIR, "melaliproject_logo.png")
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Generated {out} ({w}x{h})")


def generate_icon0():
    w, h = 320, 176
    img = Image.new("RGBA", (w, h), (8, 11, 18, 255))
    img = draw_cyber_grid(img, spacing=20, line_col=(0, 240, 255, 18))
    img = draw_glow(img, 76, 88, 130, (0, 240, 255), 190)
    img = draw_glow(img, 255, 125, 135, (139, 92, 246), 175)

    # Dark Titanium frame
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d_ov = ImageDraw.Draw(overlay)
    d_ov.rounded_rectangle([6, 6, w - 6, h - 6], radius=22, fill=(14, 19, 31, 215), outline=(0, 240, 255, 130), width=2)
    d_ov.line([(28, 7), (150, 7)], fill=(0, 240, 255, 255), width=2)
    d_ov.line([(170, h - 7), (292, h - 7)], fill=(139, 92, 246, 240), width=2)
    img = Image.alpha_composite(img, overlay)

    # Emblem on the left
    img = draw_emblem(img, 74, 88, 112)

    draw = ImageDraw.Draw(img)
    draw.text((138, 52), "MelaliProject", font=load_font(25, bold=True), fill=(255, 255, 255, 255), anchor="lm")
    draw.text((138, 79), "OC & FPS STABILIZER", font=load_font(13, bold=True), fill=(0, 240, 255, 245), anchor="lm")

    # Mini telemetry stats bar
    draw.rounded_rectangle([138, 98, 298, 122], radius=8, fill=(22, 29, 46, 235), outline=(139, 92, 246, 140), width=1)
    draw.ellipse([146, 106, 154, 114], fill=(16, 185, 129, 255))
    draw.text((160, 110), "PS3 HEN  •  ZERO-DROP", font=load_font(11, bold=True), fill=(225, 236, 250, 255), anchor="lm")

    # Subtle bottom bar
    draw.text((138, 140), "FAN LOCK  |  CACHE  |  HUD", font=load_font(10, bold=False), fill=(138, 154, 182, 240), anchor="lm")

    out = os.path.join(PKGFILES, "ICON0.PNG")
    img.convert("RGBA").save(out, "PNG")
    print(f"Generated {out} ({w}x{h})")


def generate_pic1():
    w, h = 1920, 1080
    img = Image.new("RGBA", (w, h), (7, 10, 16, 255))
    img = draw_cyber_grid(img, spacing=60, line_col=(0, 240, 255, 14))
    img = draw_glow(img, 1420, 320, 700, (0, 240, 255), 165)
    img = draw_glow(img, 1180, 800, 680, (139, 92, 246), 165)
    img = draw_glow(img, 360, 760, 520, (16, 185, 129), 90)

    # Right Cyber Telemetry Hero Card
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d_ov = ImageDraw.Draw(overlay)
    d_ov.rounded_rectangle([1010, 180, 1800, 900], radius=36, fill=(14, 19, 30, 224), outline=(0, 240, 255, 125), width=2)
    d_ov.line([(1060, 181), (1460, 181)], fill=(0, 240, 255, 255), width=4)
    d_ov.line([(1460, 181), (1750, 181)], fill=(139, 92, 246, 245), width=4)
    img = Image.alpha_composite(img, overlay)

    img = draw_emblem(img, 1135, 305, 165)

    draw = ImageDraw.Draw(img)
    draw.text((1238, 274), "MelaliProject", font=load_font(62, bold=True), fill=(255, 255, 255, 255), anchor="lm")
    draw.text((1238, 336), "PS3 HEN OVERCLOCK & FPS STABILIZER", font=load_font(22, bold=True), fill=(0, 240, 255, 240), anchor="lm")

    draw.rectangle([1070, 412, 1740, 414], fill=(255, 255, 255, 26))

    cards = [
        ("ANTI-THROTTLE FAN ENGINE", "Direct LV2 Syscall 389 + webMAN MOD Dynamic Sync", (0, 240, 255, 255)),
        ("LIVE CYBER TELEMETRY HUD", "Real-Time CELL CPU, RSX GPU, Fan Duty & Waveform", (139, 92, 246, 255)),
        ("HDD STUTTER & CACHE PURGE", "1-Click Safe Temp Cleanup for Zero-Drop Frame Pacing", (16, 185, 129, 255)),
        ("WEBMAN MIN-RAM & FPS HUD", "Maximize Free Game RAM + Instant In-Game FPS Overlay", (245, 158, 11, 255)),
    ]
    cy = 448
    for title, desc, accent in cards:
        draw.rounded_rectangle([1070, cy, 1740, cy + 88], radius=18, fill=(21, 28, 44, 220), outline=(255, 255, 255, 28), width=1)
        draw.rounded_rectangle([1070, cy + 16, 1076, cy + 72], radius=3, fill=accent)
        draw.text((1102, cy + 31), title, font=load_font(22, bold=True), fill=(248, 252, 255, 255), anchor="lm")
        draw.text((1102, cy + 61), desc, font=load_font(18, bold=False), fill=(154, 168, 194, 245), anchor="lm")
        cy += 104

    out = os.path.join(PKGFILES, "PIC1.PNG")
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Generated {out} ({w}x{h})")


def generate_font_atlas():
    atlas_w, atlas_h = 512, 256
    font_size = 24
    font = load_font(font_size, bold=False)

    atlas = Image.new("L", (atlas_w, atlas_h), 0)
    draw = ImageDraw.Draw(atlas)

    glyphs = []
    pen_x, pen_y = 2, 2
    row_h = 0

    for code in range(32, 127):
        ch = chr(code)
        bbox = font.getbbox(ch)
        if bbox is None:
            bx0, by0, bx1, by1 = 0, 0, 0, 0
        else:
            bx0, by0, bx1, by1 = bbox
        gw = max(0, bx1 - bx0)
        gh = max(0, by1 - by0)
        adv = int(round(font.getlength(ch)))

        if pen_x + gw + 4 >= atlas_w:
            pen_x = 2
            pen_y += row_h + 4
            row_h = 0

        if gw > 0 and gh > 0:
            draw.text((pen_x - bx0, pen_y - by0), ch, font=font, fill=255)

        glyphs.append({
            "code": code,
            "x": pen_x,
            "y": pen_y,
            "w": gw,
            "h": gh,
            "xoff": bx0,
            "yoff": by0,
            "adv": adv,
        })

        pen_x += gw + 4
        if gh > row_h:
            row_h = gh

    h_path = os.path.join(INCLUDE_DIR, "font_atlas.h")
    with open(h_path, "w") as f:
        f.write("""#ifndef MELALI_FONT_ATLAS_H
#define MELALI_FONT_ATLAS_H

#include <stdint.h>

#define FONT_ATLAS_W 512
#define FONT_ATLAS_H 256
#define FONT_BASE_SIZE 24
#define FONT_FIRST_CHAR 32
#define FONT_LAST_CHAR 126
#define FONT_NUM_CHARS 95

typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t  w;
    uint8_t  h;
    int8_t   xoff;
    int8_t   yoff;
    uint8_t  adv;
} FontGlyph;

extern const FontGlyph g_font_glyphs[FONT_NUM_CHARS];
extern const uint8_t   g_font_alpha[FONT_ATLAS_W * FONT_ATLAS_H];

#endif
""")

    c_path = os.path.join(SOURCE_DIR, "font_atlas.c")
    pixels = list(atlas.getdata())
    with open(c_path, "w") as f:
        f.write('#include "font_atlas.h"\n\n')
        f.write("const FontGlyph g_font_glyphs[FONT_NUM_CHARS] = {\n")
        for g in glyphs:
            f.write(
                f"    {{ {g['x']}, {g['y']}, {g['w']}, {g['h']}, {g['xoff']}, {g['yoff']}, {g['adv']} }},\n"
            )
        f.write("};\n\n")
        f.write("const uint8_t g_font_alpha[FONT_ATLAS_W * FONT_ATLAS_H] = {\n")
        for i in range(0, len(pixels), 24):
            chunk = pixels[i:i + 24]
            f.write("    " + ",".join(str(p) for p in chunk) + ",\n")
        f.write("};\n")

    print(f"Generated font atlas ({atlas_w}x{atlas_h})")


if __name__ == "__main__":
    generate_logo_hires()
    generate_icon0()
    generate_pic1()
    generate_font_atlas()
