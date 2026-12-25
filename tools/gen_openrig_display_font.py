#!/usr/bin/env python3
"""Generates the bitmap fonts of the OpenRig UI from the variable fonts in tools/fonts
(both SIL Open Font License 1.1):

- source/main/openrig_display_font.c: Orbitron weight 700, tuner note only.
- source/main/openrig_bold_font.c: Montserrat Bold (weight 700), everything else.

Each font holds only the glyphs the UI shows with it. Requires Pillow with FreeType variable
font support (the PyPI wheels have it). Run from anywhere:
    python tools/gen_openrig_display_font.py
"""

import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
FONTS_DIR = os.path.join(ROOT, "tools", "fonts")
WEIGHT = 700
ASCII = "".join(chr(code) for code in range(0x20, 0x7F))
OUTPUTS = [
    {
        "out": "openrig_display_font.c",
        "ttf": "Orbitron-VariableFont_wght.ttf",
        "credit": ["Orbitron weight 700, 4 bpp. Orbitron is Copyright 2018 The Orbitron Project Authors",
                   "(https://github.com/theleagueof/orbitron) and licensed under the SIL Open Font License 1.1;",
                   "see tools/fonts/Orbitron-OFL.txt."],
        "fonts": [
            # Tuner note and octave.
            ("openrig_font_display_112", 112, "-0123456789ABCDEFG"),
            # Tuner sharp sign.
            ("openrig_font_display_56", 56, "#"),
        ],
    },
    {
        "out": "openrig_bold_font.c",
        "ttf": "Montserrat-VariableFont_wght.ttf",
        "credit": ["Montserrat Bold (weight 700), 4 bpp. Montserrat is Copyright 2024 The Montserrat.Git",
                   "Project Authors (https://github.com/JulietaUla/Montserrat) and licensed under the SIL Open",
                   "Font License 1.1; see tools/fonts/Montserrat-OFL.txt."],
        "fonts": [
            # Stage BIG preset number.
            ("openrig_bold_280", 280, "-0123456789"),
            # Stage preset number.
            ("openrig_bold_160", 160, "-0123456789"),
            # Stage preset name.
            ("openrig_bold_62", 62, ASCII),
            # Preset grid numbers, big values.
            ("openrig_bold_44", 44, ASCII),
            ("openrig_bold_28", 28, ASCII),
            ("openrig_bold_22", 22, ASCII),
            ("openrig_bold_18", 18, ASCII),
            ("openrig_bold_16", 16, ASCII),
        ],
    },
]


def render(font, size, char):
    # Draw on a roomy canvas and crop to the inked pixels for an exact glyph box.
    origin_x, baseline = size, 2 * size
    canvas = Image.new("L", (3 * size, 3 * size), 0)
    ImageDraw.Draw(canvas).text((origin_x, baseline), char, font=font, fill=255, anchor="ls")
    advance = int(round(font.getlength(char) * 16))
    box = canvas.getbbox()
    if box is None:
        return {"bitmap": b"", "adv_w": advance, "box_w": 0, "box_h": 0, "ofs_x": 0, "ofs_y": 0}
    x0, y0, x1, y1 = box
    width, height = x1 - x0, y1 - y0
    image = canvas.crop(box)
    pixels = [image.getpixel((x, y)) >> 4 for y in range(height) for x in range(width)]
    if len(pixels) % 2:
        pixels.append(0)
    packed = bytes((pixels[i] << 4) | pixels[i + 1] for i in range(0, len(pixels), 2))
    return {"bitmap": packed, "adv_w": advance, "box_w": width, "box_h": height,
            "ofs_x": x0 - origin_x, "ofs_y": baseline - y1}


def char_comment(char):
    return "'\\''" if char == "'" else ("'\\\\'" if char == "\\" else "'%s'" % char)


def emit(ttf, name, size, glyphs):
    font = ImageFont.truetype(ttf, size)
    font.set_variation_by_axes([WEIGHT])
    ascent, descent = font.getmetrics()
    chars = sorted(set(glyphs), key=ord)
    rendered = [render(font, size, char) for char in chars]
    first = ord(chars[0])
    contiguous = (ord(chars[-1]) - first + 1) == len(chars)

    lines = ["// %s: %dpx, %d glyphs" % (name, size, len(chars)), "",
             "static LV_ATTRIBUTE_LARGE_CONST const uint8_t %s_bitmap[] =" % name, "{"]
    offsets = []
    offset = 0
    for char, glyph in zip(chars, rendered):
        offsets.append(offset)
        data = glyph["bitmap"]
        if data:
            lines.append("    /* %s */" % char_comment(char))
        for start in range(0, len(data), 16):
            lines.append("    " + ", ".join("0x%02x" % b for b in data[start:start + 16]) + ",")
        offset += len(data)
    lines += ["    0x00", "};", "",
              "static const lv_font_fmt_txt_glyph_dsc_t %s_glyph_dsc[] =" % name, "{",
              "    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},"]
    for char, glyph, start in zip(chars, rendered, offsets):
        lines.append("    {.bitmap_index = %d, .adv_w = %d, .box_w = %d, .box_h = %d, .ofs_x = %d, "
                     ".ofs_y = %d}, /* %s */" % (start, glyph["adv_w"], glyph["box_w"], glyph["box_h"],
                                                 glyph["ofs_x"], glyph["ofs_y"], char_comment(char)))
    lines += ["};", ""]
    if not contiguous:
        lines += ["static const uint16_t %s_unicode_list[] =" % name, "{",
                  "    " + ", ".join(str(ord(char) - first) for char in chars), "};", ""]
    lines += ["static const lv_font_fmt_txt_cmap_t %s_cmaps[] =" % name, "{", "    {",
              "        .range_start = %d, .range_length = %d, .glyph_id_start = 1," %
              (first, ord(chars[-1]) - first + 1)]
    if contiguous:
        lines += ["        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0,",
                  "        .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY"]
    else:
        lines += ["        .unicode_list = %s_unicode_list, .glyph_id_ofs_list = NULL, .list_length = %d," %
                  (name, len(chars)),
                  "        .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY"]
    lines += ["    }", "};", "",
              "static lv_font_fmt_txt_glyph_cache_t %s_cache;" % name, "",
              "static const lv_font_fmt_txt_dsc_t %s_dsc =" % name, "{",
              "    .glyph_bitmap = %s_bitmap," % name,
              "    .glyph_dsc = %s_glyph_dsc," % name,
              "    .cmaps = %s_cmaps," % name,
              "    .kern_dsc = NULL,",
              "    .kern_scale = 0,",
              "    .cmap_num = 1,",
              "    .bpp = 4,",
              "    .kern_classes = 0,",
              "    .bitmap_format = 0,",
              "    .cache = &%s_cache" % name,
              "};", "",
              "const lv_font_t %s =" % name, "{",
              "    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,",
              "    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,",
              "    .line_height = %d," % (ascent + descent),
              "    .base_line = %d," % descent,
              "    .subpx = LV_FONT_SUBPX_NONE,",
              "    .underline_position = -%d," % (size // 10),
              "    .underline_thickness = %d," % max(1, size // 20),
              "    .dsc = &%s_dsc" % name,
              "};", ""]
    return lines, offset


def main():
    for output in OUTPUTS:
        lines = ["// Generated by tools/gen_openrig_display_font.py - do not edit."]
        lines += ["// " + line for line in output["credit"]]
        lines += ["", '#include "lvgl.h"', ""]
        ttf = os.path.join(FONTS_DIR, output["ttf"])
        total = 0
        for name, size, glyphs in output["fonts"]:
            font_lines, size_bytes = emit(ttf, name, size, glyphs)
            lines += font_lines
            total += size_bytes
            print("%s: %d glyphs, %d bitmap bytes" % (name, len(set(glyphs)), size_bytes))

        path = os.path.join(ROOT, "source", "main", output["out"])
        with open(path, "w", newline="\n") as handle:
            handle.write("\n".join(lines))
        print("wrote %s (%d bitmap bytes)" % (path, total))


if __name__ == "__main__":
    main()
