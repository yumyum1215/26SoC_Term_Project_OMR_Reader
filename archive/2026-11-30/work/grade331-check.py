from pathlib import Path
from collections import Counter
from PIL import Image
exec(Path('work/grade331-study.py').read_text().split("if __name__")[0])
new=c.CDLL('./work/grade331.dll')
def rgb(a):
    t=a.astype('u4')
    return Image.fromarray(np.uint8(np.stack(((t>>11)*255//31,((t>>5)&63)*255//63,(t&31)*255//31),axis=2)))
def u16(im):
    r,g,b=np.array(im,dtype='u2').transpose(2,0,1)
    out=np.ascontiguousarray((r>>3)<<11|(g>>2)<<5|(b>>3))
    out[:32]=0;out[240:]=0;out[:,:24]=0;out[:,456:]=0
    return out
def load(name):return np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
real=['grade33-front','math-front-retest','math-latest-front','v32-error-front','v321-number-front','v322-repeated-number-front','v323-60-front','v324-front']
tot=Counter();example=None
for name in real:
    a=load(name); im=rgb(a)
    for theta in [-1.5,-1,-.5,0,.5,1,1.5]:
        for shift in [(0,0),(-4,3),(5,-3)]:
            f=u16(im.rotate(theta,resample=Image.Resampling.BILINEAR,translate=shift,fillcolor=(0,0,0)))
            oo=identity(old,f);nn=identity(new,f)
            assert nn[3][1:]==oo[3][1:]
            if any(v<0 for v in oo[3][1:]):continue
            tot['readable_metadata']+=1
            tot['old_grade_3']+=oo[3][0]==3
            tot['new_grade_3']+=nn[3][0]==3
            assert nn[3][0] not in [1,2],(name,theta,shift,oo,nn)
            if oo[3][0]!=3 and nn[3][0]==3:
                tot['recovered']+=1
                if example is None or oo[2]==[0,1,8]:
                    example=(name,theta,shift,oo[2],nn[2])
                    f.tofile('work/grade331-recovered.bin')
            elif oo[3][0]==3 and nn[3][0]!=3:
                tot['lost']+=1; print('lost',name,theta,shift,oo[2],nn[2])
print('actual card pose cases',tot,'example',example)
assert tot['recovered'] and not tot['lost']

# Read the original printed grade cell from the unmarked form. Other fields
# come from the same aligned, filled demo sheet. Preserve the printed digits.
import pypdfium2 as pdfium
s=load('forms/front2')
doc=pdfium.PdfDocument(str(next(Path('work/release331/forms').glob('02-*'))))
pg=doc[0].render(scale=3).to_pil().convert('RGB')
l=(210-180)/2;t=(297-194*180/420)/2
crop=pg.crop(tuple(round(q) for q in (l/210*pg.width,t/297*pg.height,(210-l)/210*pg.width,(297-t)/297*pg.height))).resize((420,194),Image.Resampling.LANCZOS)
page=Image.new('RGB',(480,272));page.paste(crop,(30,38));blank=u16(page)
_,coords=centers(s)
for x,y in coords:s[y-5:y+6,x-4:x+5]=blank[y-5:y+6,x-4:x+5]
for idx,rows in enumerate([[],[1],[2],[3],[1,2],[2,3],[1,3],[1,2,3]]):
    for dx,dy in [(0,0),(2,2),(-2,-2),(2,-2),(-2,2)]:
        f=s.copy()
        for r in rows:
            x,y=coords[r-1];f[y-3+dy:y+4+dy,x-1+dx:x+2+dx]=0
        new_grade=identity(new,f)[3][0]
        assert new_grade==(rows[0] if len(rows)==1 else -2 if rows else -1),(rows,dx,dy,new_grade)
    if idx in [0,2,4]:
        f.tofile('work/grade331-demo-%d.bin'%idx)
print('PASS 40 printed-form grade cases (empty, one, two and three marks)')
