from pathlib import Path
exec(Path('work/check33.py').read_text().split('pdf=Image.open')[0])
oldlib=lib
newlib=ct.CDLL(str(Path('work/math343-native.dll').resolve()))
labels={'math342-last-back':('17','105','707','12','15'),
        **{n:key for n in ('v321-real-back','v323-92-back','v324-back')}}
tally=Counter()
for name,want in labels.items():
    original=np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
    photo=rgb_image(original)
    for angle in (0,1,-1,2,-2,4,-4):
        for dx,dy in [(0,0),(-5,-4),(5,4)]:
            frame=original if (angle,dx,dy)==(0,0,0) else to565(photo.rotate(angle,Image.Resampling.BILINEAR,translate=(dx,dy)))
            lib=oldlib
            old=read(frame)
            lib=newlib
            new=read(frame)
            tally[name,'old']+=old==(True,want)
            tally[name,'new']+=new==(True,want)
            if old==(True,want) and old!=new:print('regression',name,angle,dx,dy,old,new)
            if (angle,dx,dy)==(0,0,0):
                bx=Boxes()
                form=lib.omr_locate_math_back(frame.ctypes.data_as(ct.POINTER(ct.c_uint16)),bx)
                print(name,form,[v[0] for v in bx],old,new,flush=True)
            if name=='math342-last-back' and new!=(True,want):print('current transformed',angle,dx,dy,new)
            if name=='math342-last-back' and angle==1 and dx==0:frame.tofile('work/math343-shifted.bin')
print(dict(tally))
doc=Image.open('work/back33-pdf.png')
for img in [doc,doc.rotate(2,Image.Resampling.BILINEAR,translate=(4,3))]:
    f=to565(img);ptr=f.ctypes.data_as(ct.POINTER(ct.c_uint16))
    a,bx=Boxes(),Boxes()
    assert oldlib.omr_locate_math_back(ptr,a)==newlib.omr_locate_math_back(ptr,bx)==2
    assert bytes(a)==bytes(bx)
print('PDF regions identical.')
