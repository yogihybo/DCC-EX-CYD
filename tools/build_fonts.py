"""Makes the throttle's text fonts, src/fonts/overpass_*.c, from Overpass.

    pip install fonttools pillow
    python tools/build_fonts.py "Overpass[wght].ttf"      from https://github.com/google/fonts/tree/main/ofl/overpass

Medium weight with equal-width digits, so a changing speed doesn't shift about. Letters are 1 px larger than the
Montserrat they replaced, which makes them look the same size, but line heights and baselines are Montserrat's.
"""
import io, os, sys
from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZES = {11: (11, 2), 13: (15, 3), 15: (16, 3), 17: (18, 3), 29: (30, 5)}    # px: (line height, baseline)
CHARS = [*range(32, 127), 0xB0, 0x2022]                                     # ASCII, degree, bullet (hidden passwords)
FLAT = "BDEFHIKLMNPRTUVWXYZ1"                                               # as tall as H exactly
K = 8                                                                       # drawn this much larger, then averaged

font = instantiateVariableFont(TTFont(sys.argv[1]), {"wght": 500})
UNITS = font["head"].unitsPerEm

# ---- equal-width digits
gsub, swap = font["GSUB"].table, {}
for rec in gsub.FeatureList.FeatureRecord:
    if rec.FeatureTag == "tnum":
        for i in rec.Feature.LookupListIndex:
            for s in gsub.LookupList.Lookup[i].SubTable: swap.update(getattr(getattr(s, "ExtSubTable", s), "mapping", {}))
for t in font["cmap"].tables:
    for c in range(48, 58):
        if c in t.cmap: t.cmap[c] = swap.get(t.cmap[c], t.cmap[c])
cmap = font.getBestCmap()
name = {c: cmap[c] for c in CHARS}
code = {n: i + 1 for i, n in enumerate(name.values())}                      # glyph name: number in our font
advance = {c: font["hmtx"][n][0] for c, n in name.items()}
assert len({advance[c] for c in range(48, 58)}) == 1, "digits differ in width"

# ---- kerning pairs, leaving out those too small to see
gpos, kern = font["GPOS"].table, {}
for i in sorted({i for r in gpos.FeatureList.FeatureRecord if r.FeatureTag == "kern" for i in r.Feature.LookupListIndex}):
    found = {}
    for s in gpos.LookupList.Lookup[i].SubTable:
        s = getattr(s, "ExtSubTable", s)
        if s.LookupType != 2: continue
        cover = {n: k for k, n in enumerate(s.Coverage.glyphs)}
        for a in code:
            if a not in cover: continue
            if s.Format == 1: pairs = [(r.SecondGlyph, r.Value1) for r in s.PairSet[cover[a]].PairValueRecord if r.SecondGlyph in code]
            else:
                row = s.Class1Record[s.ClassDef1.classDefs.get(a, 0)].Class2Record
                pairs = [(b, row[s.ClassDef2.classDefs.get(b, 0)].Value1) for b in code]
            for b, v in pairs: found.setdefault((a, b), getattr(v, "XAdvance", 0) or 0)
    for k, v in found.items(): kern[k] = kern.get(k, 0) + v
kern = sorted((code[a], code[b], v) for (a, b), v in kern.items() if abs(v) >= UNITS * .02)


def saved(f):
    out = io.BytesIO(); f.save(out); return out.getvalue()

plain = saved(font)
# The same stretched sideways: hinting then sharpens heights only, and widths keep their shape when squeezed back
glyphs, wide = font.getGlyphSet(), {}
for c, n in name.items():
    rec, pen = DecomposingRecordingPen(glyphs), TTGlyphPen(None)
    glyphs[n].draw(rec); rec.replay(TransformPen(pen, (K, 0, 0, 1, 0, 0))); wide[n] = pen.glyph()
for n, g in wide.items():
    a, b = font["hmtx"][n]
    font["glyf"][n] = g; font["hmtx"][n] = (min(65535, a * K), b * K)
stretched = saved(font)


def load(data, px): return ImageFont.truetype(io.BytesIO(data), px, layout_engine=ImageFont.Layout.BASIC)

def draw(face, text, w, h, x, y):
    im = Image.new("L", (w, h)); ImageDraw.Draw(im).text((x, y), text, fill=255, font=face, anchor="ls"); return im


def build(px, line, base):
    face, large, data = load(stretched, px), load(plain, px * K), []
    dsc = ["    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0}"]
    tall = -face.getbbox("H", anchor="ls")[1]
    smooth = load(plain, tall * K * UNITS / font["OS/2"].sCapHeight)       # as tall as the hinted capitals
    for c in CHARS:
        ch = chr(c)
        x0, y0, x1, y1 = face.getbbox(ch, anchor="ls")
        x0, x1 = x0 // K, -(-x1 // K)
        off = ch in FLAT and (y0, y1) != (-tall, 0)                         # hinted too short or too tall
        if off: y0, y1 = -tall, 0
        w, h = (x1 - x0, y1 - y0) if ch != " " else (0, 0)
        # Hinting flattens curves: leave it out for digits, and for the largest size, which is sharp enough without
        soft = ch.isdigit() or px > 20 and ch != " "
        if soft:
            a, t, r, b = smooth.getbbox(ch, anchor="ls")
            x0, y0, x1, y1 = a // K, t // K, -(-r // K), -(-b // K)
            w, h = x1 - x0, y1 - y0
        dots = []
        if w and h:
            if soft: im = draw(smooth, ch, w * K, h * K, -x0 * K, -y0 * K)
            elif off:
                a, t, r, b = large.getbbox(ch, anchor="ls")
                im = Image.new("L", (w * K, h * K))
                im.paste(draw(large, ch, r - a, b - t, -a, -t).resize((r - a, h * K), Image.BILINEAR), (a - x0 * K, 0))
            else: im = draw(face, ch, w * K, h, -x0 * K, -y0)
            dots = [(p + 8) // 17 for p in im.resize((w, h), Image.BOX).tobytes()]
        else: x0 = y1 = 0
        dots += [0] * (len(dots) % 2)
        dsc.append(f"    {{.bitmap_index = {len(data)}, .adv_w = {round(advance[c] * px * 16 / UNITS)}, .box_w = {w}, .box_h = {h}, .ofs_x = {x0}, .ofs_y = {-y1}}}")
        data += [a << 4 | b for a, b in zip(dots[::2], dots[1::2])]
    unit = px * 16 / UNITS                                                  # font units to 1/16 px
    scale = int(max(abs(v) for *_, v in kern) * unit * 16 / 127) + 1        # so the largest fits in 8 bits
    rows = lambda v, n: ",\n".join("    " + ", ".join(map(str, v[i:i + n])) for i in range(0, len(v), n))
    src = f'''/* Generated by tools/build_fonts.py - do not edit. Overpass Medium, {px} px, 4 bpp.
 *
 * Copyright 2021 The Overpass Project Authors (https://github.com/RedHatOfficial/Overpass)
 * This Font Software is licensed under the SIL Open Font License, Version 1.1.
 * This license is available with a FAQ at: https://scripts.sil.org/OFL
 */
#include <lvgl.h>

static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {{
{rows([f"0x{x:02x}" for x in data], 16)}
}};

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {{
{(","+chr(10)).join(dsc)}
}};

static const uint16_t unicode_list[] = {{0x0000, 0x{0x2022 - 0xB0:04x}}};

static const lv_font_fmt_txt_cmap_t cmaps[] = {{
    {{.range_start = 32, .range_length = 95, .glyph_id_start = 1, .unicode_list = NULL,
     .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY}},
    {{.range_start = 0xb0, .range_length = {0x2022 - 0xB0 + 1}, .glyph_id_start = 96, .unicode_list = unicode_list,
     .glyph_id_ofs_list = NULL, .list_length = 2, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}}
}};

static const uint8_t kern_pairs[] = {{
{rows([f"{a}, {b}" for a, b, _ in kern], 12)}
}};

static const int8_t kern_values[] = {{
{rows([round(v * unit * 16 / scale) for *_, v in kern], 24)}
}};

static const lv_font_fmt_txt_kern_pair_t kerning = {{
    .glyph_ids = kern_pairs, .values = kern_values, .pair_cnt = {len(kern)}, .glyph_ids_size = 0
}};

static const lv_font_fmt_txt_dsc_t font_dsc = {{
    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc, .cmaps = cmaps, .kern_dsc = &kerning, .kern_scale = {scale},
    .cmap_num = 2, .bpp = 4, .kern_classes = 0, .bitmap_format = LV_FONT_FMT_TXT_PLAIN
}};

const lv_font_t overpass_{px} = {{
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,
    .line_height = {line}, .base_line = {base}, .subpx = LV_FONT_SUBPX_NONE, .underline_position = -1, .underline_thickness = 1,
    .dsc = &font_dsc, .fallback = NULL, .user_data = NULL
}};
'''
    open(f"{ROOT}/src/fonts/overpass_{px}.c", "w", encoding="utf8", newline="\n").write(src)
    return len(data) + 8 * len(dsc) + 3 * len(kern)


if __name__ == "__main__":
    print(f"{len(SIZES)} sizes, about {sum(build(px, *v) for px, v in SIZES.items())} bytes on the device")
