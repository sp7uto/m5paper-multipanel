"""Generate packed monochrome reader glyphs from seven open font families."""
import os
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont
Import("env")
root = Path(env.subst("$PROJECT_DIR"))
font_dir = Path(os.environ.get("MP_FONT_DIR", "/usr/share/fonts/truetype"))
families = [("DejaVu Serif","DejaVuSerif.ttf"),("DejaVu Sans","DejaVuSans.ttf"),("DejaVu Sans Mono","DejaVuSansMono.ttf"),("Liberation Serif","LiberationSerif-Regular.ttf"),("Liberation Sans","LiberationSans-Regular.ttf"),("Noto Serif","NotoSerif-Regular.ttf"),("Noto Sans","NotoSans-Regular.ttf")]
sizes = [16, 20, 24, 28, 32, 36, 40]
extra = sorted(set(map(ord, "ĄĆĘŁŃÓŚŹŻąćęłńóśźż–—‘’“”„…€•")) - set(range(32, 256)))
points = list(range(32, 256)) + extra
out = ["#pragma once", "#include <stdint.h>",
       "struct ReaderGlyph {uint32_t offset; uint8_t width;};",
       "struct ReaderFont {const ReaderGlyph* glyph; const uint8_t* bits; uint8_t height;};",
       "static const uint16_t readerExtra[]={"+",".join(map(str,extra))+"};"]
names = []
out.append("static const char* const readerFamilyNames[]={"+",".join('"'+name+'"' for name,_ in families)+"};")
ui_names = []
for family, (family_name, filename) in enumerate(families + [("DejaVu Sans Bold UI","DejaVuSans-Bold.ttf")]):
    matches = sorted(font_dir.rglob(filename))
    if not matches:
        raise RuntimeError("Missing font: "+filename)
    path = matches[0]
    with TTFont(path) as tt:
        cmap = tt.getBestCmap()
        assert all(ord(c) in cmap and cmap[ord(c)] != ".notdef" for c in "ĄĆĘŁŃÓŚŹŻąćęłńóśźż"), family_name
    for size in (sizes if family < len(families) else [16, 20, 24]):
        font = ImageFont.truetype(str(path), size)
        boxes = [font.getbbox(chr(cp), anchor="ls") for cp in points]
        top = min(b[1] for b in boxes)
        bottom = max(b[3] for b in boxes)
        height = bottom - top
        assert 0 < height < 80
        bits, glyphs = bytearray(), []
        for cp, (left, _, right, _) in zip(points, boxes):
            width = max(1, int(font.getlength(chr(cp)) + 0.5), right - min(0,left))
            assert width < 100
            im = Image.new("1", (width, height))
            ImageDraw.Draw(im).text((-min(0,left), -top), chr(cp), font=font, fill=1, anchor="ls")
            if cp in map(ord,"ĄĆĘŁŃÓŚŹŻąćęłńóśźż"):
                assert im.getbbox(), f"Missing glyph U+{cp:04X}"
            glyphs.append("{%d,%d}" % (len(bits), width))
            bits.extend(im.tobytes())
        name = f"rf_{family}_{size}"
        (names if family < len(families) else ui_names).append("{"+name+"_g,"+name+"_b,"+str(height)+"}")
        out.append("static const ReaderGlyph "+name+"_g[]={"+",".join(glyphs)+"};")
        out.append("static const uint8_t "+name+"_b[]={")
        out.extend(",".join(map(str,bits[i:i+48]))+"," for i in range(0,len(bits),48))
        out.append("};")
out.append("static const ReaderFont readerFonts[]={"+",".join(names)+"};")
assert len(names) == 49 and len(ui_names) == 3
out.append("static const ReaderFont readerButtonFonts[]={"+",".join(ui_names)+"};")
dest = root / "include" / "reader_fonts_generated.h"
content = "\n".join(out)+"\n"
if not dest.exists() or dest.read_text() != content:
    dest.write_text(content)
print("READER_FONT_GENERATION_OK=1")
