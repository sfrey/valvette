#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The app icon: the glowing valve from the FM-1's splash screen (vt_draw_tube, fully warm), drawn larger.
python3 tools/make_icon.py  ->  web/icons/icon.svg, icon-192.png, icon-512.png, apple-touch-icon.png, social-card.png"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

BG, GLASS, SLATE, BRASS, AMBER, GLOW, CREAM, MUTED = (
    "#24160d", "#b8a890", "#5f5a52", "#c99a4a", "#f0b040", "#ffcf70", "#f6ead6", "#a08a6a")
VIEW = 200                                # the icon is drawn in a 200 x 200 box


def svg():
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {VIEW} {VIEW}" role="img" aria-label="Valvette: a glowing valve">
<title>Valvette</title>
<defs><radialGradient id="g" cx="0.5" cy="0.58" r="0.5"><stop offset="0" stop-color="{GLOW}" stop-opacity="0.95"/>
<stop offset="0.45" stop-color="{AMBER}" stop-opacity="0.45"/><stop offset="1" stop-color="{AMBER}" stop-opacity="0"/></radialGradient></defs>
<rect width="{VIEW}" height="{VIEW}" rx="36" fill="{BG}"/>
<circle cx="100" cy="112" r="62" fill="url(#g)"/>
<path d="M66 150 V62 a34 34 0 0 1 68 0 V150 Z" fill="none" stroke="{GLASS}" stroke-width="5"/>
<rect x="78" y="70" width="10" height="70" rx="2" fill="{SLATE}"/><rect x="112" y="70" width="10" height="70" rx="2" fill="{SLATE}"/>
<path d="M100 66 V136" stroke="{GLOW}" stroke-width="7" stroke-linecap="round"/>
<path d="M93 66 H107" stroke="{GLOW}" stroke-width="5" stroke-linecap="round"/>
<rect x="58" y="150" width="84" height="22" rx="4" fill="{BRASS}"/><rect x="58" y="158" width="84" height="2" fill="{SLATE}"/>
<g fill="{MUTED}"><rect x="72" y="172" width="5" height="12"/><rect x="88" y="172" width="5" height="12"/><rect x="107" y="172" width="5" height="12"/><rect x="123" y="172" width="5" height="12"/></g>
</svg>
"""


def png(size, rounded=True):
    ss = 4
    S = size * ss
    sc = S / VIEW
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if rounded:
        d.rounded_rectangle([0, 0, S - 1, S - 1], radius=int(36 * sc), fill=BG)
    else:
        d.rectangle([0, 0, S, S], fill=BG)
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))   # the warm halo inside the glass
    gd = ImageDraw.Draw(glow)
    for r, a in ((58, 70), (44, 110), (30, 160)):
        gd.ellipse([(100 - r) * sc, (112 - r) * sc, (100 + r) * sc, (112 + r) * sc], fill=(240, 176, 64, a))
    glow = glow.filter(ImageFilter.GaussianBlur(10 * sc))
    im.alpha_composite(glow)
    if rounded:                                # (keep the halo inside the rounded square)
        mask = Image.new("L", (S, S), 0)
        ImageDraw.Draw(mask).rounded_rectangle([0, 0, S - 1, S - 1], radius=int(36 * sc), fill=255)
        im.putalpha(mask)
    d = ImageDraw.Draw(im)
    w = int(5 * sc)
    d.arc([66 * sc, 28 * sc, 134 * sc, 96 * sc], 180, 360, fill=GLASS, width=w)
    d.line([66 * sc, 62 * sc, 66 * sc, 150 * sc], fill=GLASS, width=w)
    d.line([134 * sc, 62 * sc, 134 * sc, 150 * sc], fill=GLASS, width=w)
    d.rounded_rectangle([78 * sc, 70 * sc, 88 * sc, 140 * sc], radius=int(2 * sc), fill=SLATE)
    d.rounded_rectangle([112 * sc, 70 * sc, 122 * sc, 140 * sc], radius=int(2 * sc), fill=SLATE)
    d.line([100 * sc, 66 * sc, 100 * sc, 136 * sc], fill=GLOW, width=int(7 * sc))
    d.line([93 * sc, 66 * sc, 107 * sc, 66 * sc], fill=GLOW, width=int(5 * sc))
    d.rounded_rectangle([58 * sc, 150 * sc, 142 * sc, 172 * sc], radius=int(4 * sc), fill=BRASS)
    d.rectangle([58 * sc, 158 * sc, 142 * sc, 160 * sc], fill=SLATE)
    for x in (72, 88, 107, 123):
        d.rectangle([x * sc, 172 * sc, (x + 5) * sc, 184 * sc], fill=MUTED)
    return im.resize((size, size), Image.LANCZOS)


def social(fonts="/usr/share/fonts/opentype/inter"):
    """the link preview (Open Graph / Twitter card), 1200 x 630: the valve and the name (Inter, OFL)"""
    from PIL import ImageFont
    im = Image.new("RGB", (1200, 630), BG)
    im.paste(png(440, rounded=False).convert("RGB"), (50, 95))
    d = ImageDraw.Draw(im)
    big = ImageFont.truetype(f"{fonts}/Inter-Bold.otf", 112)
    reg = ImageFont.truetype(f"{fonts}/Inter-Regular.otf", 36)
    d.text((540, 150), "VALVETTE", font=big, fill=BRASS)
    d.text((544, 290), "A singing tube keyboard", font=reg, fill=GLOW)
    d.text((544, 336), "and a little dance band.", font=reg, fill=GLOW)
    d.text((544, 410), "Firmware for the M-VAVE FM-1", font=reg, fill=CREAM)
    d.text((544, 456), "and a studio in your browser.", font=reg, fill=CREAM)
    return im


if __name__ == "__main__":
    out = Path(__file__).resolve().parent.parent / "web" / "icons"
    (out / "icon.svg").write_text(svg(), encoding="utf-8")
    png(192).save(out / "icon-192.png")
    png(512).save(out / "icon-512.png")
    png(180, rounded=False).convert("RGB").save(out / "apple-touch-icon.png")   # iOS rounds it itself
    social().save(out / "social-card.png", optimize=True)
    print("icons ->", out)
