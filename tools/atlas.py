"""Build the SDL glyph atlas and language catalog. See locales/README.md."""
from pathlib import Path
import argparse, json, re, struct, sys
from PIL import Image, ImageDraw, ImageFont
root=Path(__file__).resolve().parents[1]
if sys.argv[1:]==['--icon']:
    icon=Image.new('RGBA',(300,300));d=ImageDraw.Draw(icon)
    d.rounded_rectangle((50,50,250,250),radius=43,fill='#1d2425',outline='#a6ae9f',width=3)
    for i in range(3):
        for j in range(3):
            X,Y=85+i*46,85+j*46
            d.rounded_rectangle((X,Y,X+36,Y+36),radius=5,fill=('#ff9570' if (i,j)==(1,1) else '#c9d7a4' if i==j else '#47534f'))
    icon.save(root/'app'/'icon.png')
    sys.exit(0)
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('jp',type=Path)
parser.add_argument('sc',type=Path)
args=parser.parse_args()
catalog={}
for line in (root/'locales/interface.txt').read_text().splitlines():
    if not line or line.startswith('#'): continue
    key,*values=line.split('|')
    assert key not in catalog and len(values)==5,key
    catalog[key]=values
russian=dict(re.findall(r'\{"([^"]*)","([^"]*)"\}',(root/'src/russian.inc').read_text()))
for key in list(russian):
    if key in catalog: continue
    if key[-1:] in ('?','.') and key[:-1] in catalog:
        catalog[key]=[s+key[-1] for s in catalog[key[:-1]]];continue
    if key.upper()==key and key.title() in catalog:
        catalog[key]=catalog[key.title()];continue
    parts=re.split(r' {3,}(?=(?:[ABXYLRF]|SELECT|MENU|START|D-pad|Left|Right|Up|Down|Hold|Touch))',key)
    for i,part in enumerate(parts):
        m=re.fullmatch(r'(.+?) {2,}(.+)',part)
        if not m or not re.fullmatch(r'[A-Z0-9+ /]+|D-pad.*|Left/right.*|Up/down|Right|Hold R \+ pad|Touch pads / X-Y|[A-Z0-9+ /]+Down|SELECT \+ direction|R3 \+ pad|SELECT\+Left / Right',m[1]): break
        action=m[2]; val=catalog.get(action) or catalog.get(action.capitalize())
        if not val: val=[action]*5
        button=m[1].replace('Left/right','←→').replace('Up/down','↑↓').replace('SELECT+Down','SELECT+↓')
        button={'Right':'→','SELECT+Left / Right':'SELECT+←→'}.get(button,button)
        parts[i]=[button+' '+v for v in val]
    else:
        catalog[key]=['   '.join(p[i] for p in parts) for i in range(5)]
fields=re.compile(r'%(?:[-+.0-9]*[diufs]|%)')
for k,vs in catalog.items():
    for s in vs: assert fields.findall(k)==fields.findall(s),(k,s)
quote=lambda s:json.dumps(s,ensure_ascii=False)
(root/'src/languages.inc').write_text(''.join('    {'+quote(k)+',{'+','.join(map(quote,vs))+'}},\n' for k,vs in sorted(catalog.items())))
names='简体中文한국어日本語ČeštinaFrançais–'
latin=list(map(chr,[*range(32,127),*range(0x410,0x450),0x401,0x451]))
chars=set(names+''.join(v for vs in catalog.values() for v in vs)+''.join(russian.values()))-set(latin)
extra=sorted(chars,key=ord)
# Japanese uses its own Han outlines; Simplified Chinese uses regional outlines.
regional=sorted({c for v in catalog.values() for c in v[0] if 0x3400<=ord(c)<=0x9fff}|set('简体中文'),key=ord)
glyphs=latin+extra+regional
meta=root/'src/glyphs.inc'
meta.write_text('#define GLYPH_COUNT '+str(len(glyphs))+'\n#define WESTERN_COUNT '+str(len(latin))+'\nstatic const unsigned int extra_codes[]={'+','.join(hex(ord(c)) for c in extra)+'};\nstatic const unsigned int chinese_codes[]={'+','.join(hex(ord(c)) for c in regional)+'};\n')
im=Image.new('L',(2048,2048));draw=ImageDraw.Draw(im);x=y=h=0
def put(font,c,size):
    global x,y,h
    advance=round(font.getlength(c));w=max(advance,font.getbbox(c)[2])+3;cell=size+11
    if x+w>im.width:x=0;y+=h;h=0
    assert y+cell<=im.height,'atlas overflow'
    draw.text((x,y),c,font=font,fill=255)
    ret=(x,y,w,cell,advance);x+=w;h=max(cell,h);return ret
shared={}
regional_shapes={}
records=[]
for face,(family,size) in enumerate([('Mono-Regular',16),('Mono-Regular',20),('Sans-SemiBold',24),('Sans-SemiBold',42)]):
    font=ImageFont.truetype(str(root/'vendor/fonts'/('IBMPlex'+family+'.ttf')),size)
    cjk=[ImageFont.truetype(str(p),26) for p in (args.jp,args.sc)]
    for i,c in enumerate(glyphs):
        if i<len(latin) or ord(c)<0x3000 and not (0x1100<=ord(c)<0x1200):
            record=put(font,c,size)
        else:
            if i not in shared:
                font_region=cjk[i>=len(latin)+len(extra)]
                # Identical Chinese and Japanese outlines can share one cell.
                shape=(c,font_region.getbbox(c),font_region.getlength(c),bytes(font_region.getmask(c)))
                if shape not in regional_shapes:regional_shapes[shape]=put(font_region,c,26)
                shared[i]=regional_shapes[shape]
            record=shared[i]
        records.append(struct.pack('<5H',*record))
height=1<<(y+h-1).bit_length()
with meta.open('a') as f:f.write(f'#define ATLAS_HEIGHT {height}\n')
(root/'app/text.atlas').write_bytes(b''.join(records)+im.crop((0,0,2048,height)).tobytes())
print(len(catalog),'localized strings;',len(glyphs),'glyphs;',y+h,'atlas rows')
