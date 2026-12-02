from pathlib import Path
from PIL import Image,ImageFont,ImageDraw
R=Path(__file__).resolve().parents[1];F=R/'firmware/PixelClock'
chars=set(chr(c) for c in range(32,127))
for p in list(F.glob('*.cpp'))+[F/'weather.h']:
 chars.update(c for c in p.read_text(encoding='utf8') if ord(c)>127)
font=ImageFont.truetype(str(R/'assets/BoutiqueBitmap7x7.ttf'),8)
lines=['#pragma once','#include <stdint.h>','struct PixelGlyph{uint32_t cp;uint8_t advance;uint8_t rows[8];};','static const PixelGlyph PIXEL_FONT[]={']
for c in sorted(chars,key=ord):
 im=Image.new('1',(12,10));d=ImageDraw.Draw(im);d.fontmode='1';d.text((0,0),c,font=font,fill=1)
 rows=[sum((1<<x) for x in range(8) if im.getpixel((x,y))) for y in range(8)]
 lines.append('{%d,%d,{%s}},'%(ord(c),min(8,max(2,round(font.getlength(c)))),','.join(map(str,rows))))
lines.append('};');(F/'font.h').write_text('\n'.join(lines),encoding='utf8');print('Font glyphs:',len(chars))
