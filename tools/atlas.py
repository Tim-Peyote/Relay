from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import struct, sys
root=Path(__file__).resolve().parents[1]
fonts=root/'vendor'/'fonts'
im=Image.new('L',(1024,1024)); draw=ImageDraw.Draw(im); x=y=h=0; glyph=[]
for family,size in [('IBMPlexMono-Regular.ttf',16),('IBMPlexMono-Regular.ttf',20),('IBMPlexSans-SemiBold.ttf',24),('IBMPlexSans-SemiBold.ttf',42)]:
    font=ImageFont.truetype(str(fonts/family),size)
    for char in map(chr,[*range(32,127),*range(0x410,0x450),0x401,0x451]):
        w=round(font.getlength(char))+3
        if x+w>im.width: x=0; y+=h;h=0
        cell=size+11
        assert y+cell<=im.height
        draw.text((x,y),char,font=font,fill=255,stroke_width=0)
        glyph.append((x,y,w,cell,round(font.getlength(char))))
        x+=w;h=max(h,cell)
(root/'app'/'text.atlas').write_bytes(b''.join(struct.pack('<5H',*g) for g in glyph)+im.tobytes())
if '--icon' not in sys.argv: sys.exit(0)
icon=Image.new('RGBA',(300,300));d=ImageDraw.Draw(icon)
d.rounded_rectangle((50,50,250,250),radius=43,fill='#1d2425',outline='#a6ae9f',width=3)
for i in range(3):
    for j in range(3):
        X,Y=85+i*46,85+j*46
        d.rounded_rectangle((X,Y,X+36,Y+36),radius=5,fill=('#ff9570' if (i,j)==(1,1) else '#c9d7a4' if i==j else '#47534f'))
icon.save(root/'app'/'icon.png')
