#!/usr/bin/env python3
"""
Melaliproject v2.0 (PS3 Overclock Utility) - Monochrome PS3 XMB Luxury Asset & Font Generator
Generates:
  1. assets/melaliproject_logo.png (1024x1024) - Obsidian & Luminous White Crown-M Emblem
  2. pkgfiles/ICON0.PNG            (320x176)   - PS3 XMB Monochrome Luxury Icon
  3. pkgfiles/PIC1.PNG             (1920x1080) - PS3 XMB Full-HD Obsidian Silk Wave Wallpaper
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
os.makedirs(os.path.join(PKGFILES, "USRDIR", "plugins"), exist_ok=True)
os.makedirs(INCLUDE_DIR, exist_ok=True)
os.makedirs(SOURCE_DIR, exist_ok=True)

FONT_BOLD_CANDS = [
    "/system/fonts/Roboto-Bold.ttf",
    "/system/fonts/Roboto-Medium.ttf",
    "/system/fonts/Roboto-Regular.ttf",
]
FONT_ITALIC_CANDS = [
    "/system/fonts/Roboto-BoldItalic.ttf",
    "/system/fonts/Roboto-Italic.ttf",
    "/system/fonts/Roboto-Bold.ttf",
]
FONT_REG_CANDS = [
    "/system/fonts/Roboto-Regular.ttf",
    "/system/fonts/DroidSans.ttf",
]


def find_font(cands):
    for p in cands:
        if os.path.exists(p):
            return p
    return None


F_BOLD = find_font(FONT_BOLD_CANDS)
F_ITAL = find_font(FONT_ITALIC_CANDS) or F_BOLD
F_REG  = find_font(FONT_REG_CANDS) or F_BOLD


def load_font(size, style="reg"):
    p = F_BOLD if style == "bold" else (F_ITAL if style == "italic" else F_REG)
    if p:
        return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def draw_soft_glow(base, cx, cy, radius, color_rgb, max_alpha):
    overlay = Image.new("RGBA", base.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    r, g, b = color_rgb
    steps = 26
    for i in range(steps, 0, -1):
        frac = i / steps
        rad = int(radius * frac)
        alpha = int(max_alpha * ((1.0 - frac) ** 2.2) * 0.18)
        if alpha > 0 and rad > 0:
            draw.ellipse([cx - rad, cy - rad, cx + rad, cy + rad], fill=(r, g, b, alpha))
    return Image.alpha_composite(base, overlay)


def draw_xmb_silk_waves(img, amp_mul=1.0):
    w, h = img.size
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    waves = [
        (0.58, 0.08 * amp_mul, 2.2, 0.0, 26, 22),
        (0.64, 0.10 * amp_mul, 1.8, 1.3, 34, 16),
        (0.72, 0.07 * amp_mul, 2.6, 2.4, 22, 14),
        (0.50, 0.06 * amp_mul, 1.5, 0.7, 18, 10),
    ]
    for y_frac, a_frac, freq, phase, thick, alpha in waves:
        pts_top = []
        pts_bot = []
        steps = 64
        for i in range(steps + 1):
            t = i / steps
            x = t * w
            y = h * y_frac + math.sin(t * math.pi * freq + phase) * (h * a_frac)
            dy = thick * (0.45 + 0.55 * math.sin(t * math.pi))
            pts_top.append((x, y - dy))
            pts_bot.append((x, y + dy))
        poly = pts_top + list(reversed(pts_bot))
        draw.polygon(poly, fill=(235, 240, 250, alpha))
        draw.line(pts_top, fill=(255, 255, 255, min(255, alpha * 2)), width=1)
    return Image.alpha_composite(img, overlay)


def draw_crown_m(base, cx, cy, size, fill=(255, 255, 255, 255)):
    """Signature crisp geometric White Crown-M emblem matching reference UI."""
    overlay = Image.new("RGBA", base.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    s = size * 0.5

    # Outer Crown-M silhouette (sharp angular crown peaks + inner cutout)
    outer = [
        (cx - s * 0.96, cy - s * 0.76),  # top-left outer spike
        (cx - s * 0.36, cy - s * 0.14),  # left valley
        (cx,            cy - s * 0.84),  # center crown peak
        (cx + s * 0.36, cy - s * 0.14),  # right valley
        (cx + s * 0.96, cy - s * 0.76),  # top-right outer spike
        (cx + s * 0.62, cy + s * 0.72),  # bottom-right
        (cx + s * 0.28, cy + s * 0.40),  # inner right arch
        (cx,            cy + s * 0.78),  # bottom center V
        (cx - s * 0.28, cy + s * 0.40),  # inner left arch
        (cx - s * 0.62, cy + s * 0.72),  # bottom-left
    ]
    draw.polygon(outer, fill=fill)

    # Crisp dark center diamond negative space for razor definition
    inner = [
        (cx,            cy - s * 0.34),
        (cx + s * 0.24, cy + s * 0.08),
        (cx,            cy + s * 0.30),
        (cx - s * 0.24, cy + s * 0.08),
    ]
    draw.polygon(inner, fill=(8, 10, 14, 245))

    return Image.alpha_composite(base, overlay)


def generate_logo_hires():
    w, h = 1024, 1024
    img = Image.new("RGBA", (w, h), (5, 6, 8, 255))
    img = draw_xmb_silk_waves(img, amp_mul=1.15)
    img = draw_soft_glow(img, 512, 410, 420, (255, 255, 255), 140)
    img = draw_crown_m(img, 512, 395, 420)

    draw = ImageDraw.Draw(img)
    draw.text((512, 710), "Melaliproject", font=load_font(94, "italic"), fill=(255, 255, 255, 255), anchor="mm")
    draw.text((512, 790), "PS3 OVERCLOCK UTILITY", font=load_font(32, "reg"), fill=(190, 198, 212, 240), anchor="mm")

    draw.rounded_rectangle([296, 845, 728, 902], radius=28, fill=(14, 16, 20, 220), outline=(255, 255, 255, 190), width=2)
    draw.text((512, 874), "PS3  |  OVERCLOCK  •  FPS HUD  •  V2.0", font=load_font(20, "bold"), fill=(245, 248, 255, 255), anchor="mm")

    out = os.path.join(ASSETS_DIR, "melaliproject_logo.png")
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Generated {out} ({w}x{h})")


def generate_icon0():
    w, h = 320, 176
    img = Image.new("RGBA", (w, h), (5, 6, 8, 255))
    img = draw_xmb_silk_waves(img, amp_mul=1.1)
    img = draw_soft_glow(img, 76, 86, 120, (255, 255, 255), 145)

    ov = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d_ov = ImageDraw.Draw(ov)
    d_ov.rounded_rectangle([6, 6, w - 6, h - 6], radius=20, fill=(10, 12, 16, 195), outline=(255, 255, 255, 165), width=2)
    d_ov.line([(122, 34), (122, 142)], fill=(255, 255, 255, 55), width=1)
    img = Image.alpha_composite(img, ov)

    img = draw_crown_m(img, 66, 88, 78)

    draw = ImageDraw.Draw(img)
    draw.text((138, 56), "Melaliproject", font=load_font(26, "italic"), fill=(255, 255, 255, 255), anchor="lm")
    draw.text((138, 84), "PS3 Overclock Utility", font=load_font(13, "reg"), fill=(186, 194, 206, 240), anchor="lm")

    draw.rounded_rectangle([138, 106, 298, 132], radius=13, fill=(22, 25, 32, 240), outline=(255, 255, 255, 175), width=1)
    draw.text((218, 119), "PS3  |  OC & FPS HUD", font=load_font(12, "bold"), fill=(255, 255, 255, 250), anchor="mm")

    out = os.path.join(PKGFILES, "ICON0.PNG")
    img.convert("RGBA").save(out, "PNG")
    print(f"Generated {out} ({w}x{h})")


def generate_pic1():
    w, h = 1920, 1080
    img = Image.new("RGBA", (w, h), (5, 6, 8, 255))
    img = draw_xmb_silk_waves(img, amp_mul=1.05)
    img = draw_soft_glow(img, 1400, 420, 620, (255, 255, 255), 115)

    ov = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d_ov = ImageDraw.Draw(ov)
    d_ov.rounded_rectangle([1010, 190, 1800, 890], radius=32, fill=(10, 12, 16, 210), outline=(255, 255, 255, 140), width=2)
    img = Image.alpha_composite(img, ov)

    img = draw_crown_m(img, 1135, 305, 124)

    draw = ImageDraw.Draw(img)
    draw.text((1220, 282), "Melaliproject", font=load_font(66, "italic"), fill=(255, 255, 255, 255), anchor="lm")
    draw.text((1222, 342), "PS3 Overclock Utility  •  Push Your PS3 Limits", font=load_font(23, "reg"), fill=(185, 192, 205, 240), anchor="lm")
    draw.rectangle([1070, 405, 1740, 407], fill=(255, 255, 255, 55))

    rows = [
        ("OVERCLOCK & RSX PROFILE", "Auto-sync RSX Core/VRAM + Persistent In-Game Fan Lock"),
        ("BUILT-IN IN-GAME FPS COUNTER", "Bundled VshFpsCounter.sprx (Tekan L3 + R3 di Dalam Game)"),
        ("VSH MIN-RAM & XMB DE-BLOAT", "320KB Min-RAM Footprint + Disable Startup Scan & Bloat"),
        ("LIVE THERMAL WAVEFORM & CLEANER", "Real-Time CELL/RSX Monitor + 1-Click Safe HDD Cache Purge"),
    ]
    ry = 445
    for title, desc in rows:
        draw.rounded_rectangle([1070, ry, 1740, ry + 86], radius=16, fill=(20, 23, 30, 245), outline=(255, 255, 255, 110), width=1)
        draw.text((1102, ry + 30), title, font=load_font(22, "bold"), fill=(255, 255, 255, 255), anchor="lm")
        draw.text((1102, ry + 60), desc, font=load_font(18, "reg"), fill=(182, 190, 202, 240), anchor="lm")
        ry += 102

    out = os.path.join(PKGFILES, "PIC1.PNG")
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Generated {out} ({w}x{h})")


def generate_font_atlas():
    atlas_w, atlas_h = 512, 256
    font_size = 24
    font = load_font(font_size, "reg")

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
