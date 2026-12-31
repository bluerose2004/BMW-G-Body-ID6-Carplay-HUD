#!/usr/bin/env python3
"""src/pipwords.h: the two words of the right column, "다음" and "잔여", 15 px (Pretendard SemiBold), between the baked 14 and 16 px. python3 tools/words15.py"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
R = Path(__file__).resolve().parent.parent
f = ImageFont.truetype(str(R / 'art/fonts/Pretendard-SemiBold.otf'), 15)
o = ['// made by tools/words15.py (Pretendard SemiBold, SIL OFL): 15 px words, one byte a pixel, their foot row last', '#pragma once', 'namespace pipart {', 'struct Word { unsigned char w, h; const unsigned char *a; };']
for n, t in (('Next', '다음'), ('Left', '잔여')):
    im = Image.new('L', (60, 40)); ImageDraw.Draw(im).text((10, 8), t, font=f, fill=255); im = im.crop(im.getbbox())
    o.append('alignas(8) const unsigned char kWord%sA[%d] = {%s};' % (n, im.width * im.height, ','.join(map(str, im.getdata()))))
    o.append('const Word kWord%s = { %d, %d, kWord%sA };' % (n, im.width, im.height, n)); print(t, im.size)
(R / 'src/pipwords.h').write_text('\n'.join(o + ['}']) + '\n')
