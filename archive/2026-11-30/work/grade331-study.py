from pathlib import Path
import ctypes as c
import numpy as np
from PIL import Image,ImageDraw
old=c.CDLL('./work/libomr33.dll')
geo=c.CDLL('./work/grade33-geom.dll')
layout=(c.c_int*2)(4200,1220)
def ptr(a):return a.ctypes.data_as(c.POINTER(c.c_uint16))
def identity(lib,a):
    ident=(c.c_uint*3)();d=(c.c_int*56)()
    ok=lib.omr_identity(ptr(a),layout,ident,d)
    return ok,list(ident),list(d)[7:10],list(d)[1:6]
def centers(a):
    x=(c.c_int*270)(); y=(c.c_int*270)()
    pitch=geo.coordinates(ptr(a),layout,x,y)
    return pitch,list(zip(x[1:4],y[1:4]))
def shifted_grade(a,row,dx,dy):
    out=a.copy();pitch,xy=centers(a);x,y=xy[row-1]
    # Move just this bubble's 11x13 neighbourhood, filling with sampled paper.
    patch=a[y-6:y+7,x-5:x+6].copy()
    out[y-6:y+7,x-5:x+6]=np.median(patch)
    out[y-6+dy:y+7+dy,x-5+dx:x+6+dx]=patch
    return out
if __name__=='__main__':
    images=[]
    for name in ['grade33-front','v324-front','v321-number-front','forms/front2','math-front-live']:
        a=np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
        pitch,xy=centers(a)
        if not pitch:continue
        color=a.astype('u4')
        im=Image.fromarray(np.uint8(np.stack(((color>>11)*255//31,((color>>5)&63)*255//63,(color&31)*255//31),axis=2)))
        draw=ImageDraw.Draw(im)
        for x,y in xy:draw.rectangle((x-2,y-4,x+2,y+4),outline=(220,30,30))
        x,y=xy[1]; images.append(im.crop((x-12,y-23,x+25,y+23)).resize((111,138),Image.Resampling.NEAREST))
        print(name,pitch,xy,identity(old,a))
    panel=Image.new('RGB',(len(images)*111,138))
    for i,im in enumerate(images):panel.paste(im,(111*i,0))
    panel.save('work/grade331-overlay.png')
