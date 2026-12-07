from pathlib import Path
import sys
sys.path.insert(0,'work')
from subjects import keys
exec(Path('work/review332-study.py').read_text(encoding='utf-8').split("if __name__")[0])
import pypdfium2 as pdfium
new=c.CDLL('./work/front332.dll')
def report(a,n):
    z=(c.c_int*20)();mask=c.c_uint()
    ok=new.omr_front_marks(ptr(a),lay,n,z,c.byref(mask))
    return (np.array(z[:n]) if ok else np.full(n,-99)),mask.value
def camera_pdf(path):
    doc=pdfium.PdfDocument(str(path))
    pg=doc[0].render(scale=3).to_pil().convert('RGB')
    l=(210-180)/2;t=(297-194*180/420)/2
    box=tuple(round(q) for q in (l/210*pg.width,t/297*pg.height,(210-l)/210*pg.width,(297-t)/297*pg.height))
    out=Image.new('RGB',(480,272));out.paste(pg.crop(box).resize((420,194),Image.Resampling.LANCZOS),(30,38))
    return out
known_math=np.array(list(map(int,keys[1].replace(' ',''))))
known_social=np.array(list(map(int,keys[4].replace(' ',''))))
tally=Counter()
for name,expected in [('review331-front',known_social),('grade33-front',known_social)]+[(n,known_math) for n in ['math-front-retest','math-latest-front','v321-number-front','v322-repeated-number-front','v323-60-front','v324-front']]:
    src=raw(name);im=rgb(src)
    before=read(old,src,len(expected));after,mask=report(src,len(expected))
    print('actual',name,sum(before==expected),sum(after==expected),'/',len(expected),mask)
    assert np.array_equal(after,expected) and not mask,(name,after)
    if name=='review331-front':assert np.array_equal(before,np.fromfile('work/review331-answers.bin','<i4'))
    for angle in (-1.5,-.5,0,.5,1.5):
        for shift in [(-4,3),(0,0),(5,-3)]:
            f=u16(im.rotate(angle,Image.Resampling.BILINEAR,translate=shift))
            before=read(old,f,len(expected));after,mask=report(f,len(expected))
            tally['all']+=1
            tally['before_all']+=np.array_equal(before,expected)
            tally['after_all']+=np.array_equal(after,expected)
            tally['old_wrong_choice']+=np.sum((before>0)&(before!=expected))
            tally['new_wrong_choice']+=np.sum((after>0)&(after!=expected))
            if not np.array_equal(after,expected):print('var',name,angle,shift, np.where(after!=expected)[0]+1,after[after!=expected])
print('pose and translation',tally)

rng=np.random.default_rng(679)
ids=[76+11*(i+(i>=7)+(i>=12)+(i>=17)+(i>=22)) for i in range(27)]
tests=0
for sub in range(1,7):
    count=15 if sub==2 else 20
    blank=camera_pdf(next(Path('work/release332/forms').glob('%02d-*'%sub)))
    for style in ('empty','sparse','random','same','double','slant'):
        for dx,dy in [(0,0),(-2,1),(2,-1)]:
            pic=blank.copy(); d=ImageDraw.Draw(pic)
            expected=[];mask_expected=0
            for r in range(count):
                if style=='empty' or style=='sparse' and r not in [0,8,18]:
                    expected.append(-1);continue
                ans=5 if style=='same' else int(rng.integers(1,6))
                double=style=='double' and (r%3==1 or r==count-1)
                expected.append(-2 if double else ans)
                choices=[ans,ans%5+1] if double else [ans]
                if double:mask_expected|=1<<r
                for val in choices:
                    x=ids[7+5*(r//10)+val-1]+dx
                    y=50+round(11*(4.2+1.22*(r%10)))+dy
                    if style=='slant':x+=round((r%10)*.45);y+=round((r%10)*.25)
                    d.rectangle((x-1,y-3,x+1,y+3),fill=(32,32,32))
            a=u16(pic);answers,mask=report(a,count)
            assert answers.tolist()==expected and mask==mask_expected,(sub,style,dx,dy,answers,expected,mask,mask_expected)
            if sub==5 and dx==0 and style in ('random','double','empty'):
                a.tofile('work/review332-'+style+'.bin')
                Path('work/review332-'+style+'.txt').write_text(' '.join(map(str,expected)))
            tests+=1
print('PASS',tests,'six-subject printed-form cases including wrong, blank and double marks')
