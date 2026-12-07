from pathlib import Path
from collections import Counter
import ctypes as c
import numpy as np
from PIL import Image,ImageDraw
diag=c.CDLL('./work/review332-diag.dll');old=c.CDLL('./work/grade331.dll')
lay=(c.c_int*2)(4200,1220)
def ptr(a):return a.ctypes.data_as(c.POINTER(c.c_uint16))
def raw(name):return np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
def rgb(t):
    t=t.astype('u4')
    return Image.fromarray(np.uint8(np.stack(((t>>11)*255//31,((t>>5)&63)*255//63,(t&31)*255//31),axis=2)))
def u16(im):
    r,g,b=np.array(im,dtype='u2').transpose(2,0,1)
    out=np.ascontiguousarray((r>>3)<<11|(g>>2)<<5|(b>>3))
    out[:32]=0;out[240:]=0;out[:,:24]=0;out[:,456:]=0
    return out
def cells(a):
    z=(c.c_int*600)();p=diag.cells(ptr(a),lay,z)
    return (np.array(z).reshape(20,5,6) if p else None)
def read(lib,a,n):
    z=(c.c_int*20)();ok=lib.omr_front(ptr(a),lay,n,z)
    return np.array(z[:n]) if ok else np.full(n,-99)
if __name__=='__main__':
    saved=np.fromfile('work/review331-answers.bin','<i4')
    print('board stored',saved)
    print('demo key',Path('work/release331/sd/EXAMS/KEY05.TXT').read_text())
    for name in ['review331-front','grade33-front','v324-front']:
        a=raw(name); grid=cells(a)
        print(name,read(old,a,20))
        if grid is None:continue
        im=rgb(a).resize((960,544),Image.Resampling.NEAREST);d=ImageDraw.Draw(im)
        for r,choices in enumerate(grid):
            for x,y,ink,patch,dx,dy in choices:
                d.rectangle((x*2-4,y*2-8,x*2+4,y*2+8),outline=(50,140,220),width=1)
            if r in [0,1,8,9,10,17,18,19]:
                print(r+1,'old/patch',choices[:,2:4].tolist(),'offsets',choices[np.argmax(choices[:,3]),4:6])
        im.save('work/review332-'+name+'.png')
