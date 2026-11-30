from pathlib import Path
import ctypes as ct
from collections import Counter, defaultdict
import numpy as np
from PIL import Image

release = Path('outputs/OMR-six-3.2.5')
lib = ct.CDLL(str(Path('work/back-pose-325.dll').resolve()))
source = Path('work/model.py').read_text().split('im=np.array')[0]
source = source[:source.index('data=next')] + "data=(release/'sd/OMRCNN.BIN').read_bytes()\n" + source[source.index('w=np.frombuffer'):]
exec(source)
Box = ct.c_int * 4
Boxes = Box * 5
pdf_boxes = Boxes(*[Box(*roi) for roi in [(62,87,211,110),(62,122,211,145),(62,157,211,180),(264,87,413,110),(264,122,413,145)]])
key = ('17','101','707','42','8')

def rgb_image(arr):
    a = arr.astype('u4')
    return Image.fromarray(np.stack(((a >> 11)*255//31, ((a >> 5)&63)*255//63, (a&31)*255//31), axis=2).astype('u1'))

def to565(image):
    r,g,b = np.array(image,dtype='u2').transpose(2,0,1)
    raw = ((r>>3)<<11) | ((g>>2)<<5) | (b>>3)
    raw[:32]=0; raw[240:]=0; raw[:,:24]=0; raw[:,456:]=0
    return np.ascontiguousarray(raw)

def read(frame):
    ptr=frame.ctypes.data_as(ct.POINTER(ct.c_uint16))
    boxes=Boxes()
    stock=lib.omr_stock_back_boxes(ptr,boxes)
    out=[]
    for box in (boxes if stock else pdf_boxes):
        texts=[]
        for tr in (9,12,14):
            digit=np.zeros((32,128),dtype='u1')
            groups=lib.omr_prepare_digits_at_contrast(ptr,box,tr,digit.ctypes.data_as(ct.POINTER(ct.c_uint8)))
            if groups==0 and tr==9:
                break
            if groups<=0:
                continue
            text=predict(digit)
            if len(text)<groups or len(text)>3: continue
            if text in texts:
                out.append(text)
                break
            texts.append(text)
        else:
            out.append('?')
            continue
        if not groups: out.append('')
    return bool(stock), tuple(out)

counts=defaultdict(Counter)
for name in ('v321-real-back','v323-92-back','v324-back'):
    frame=np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
    src=rgb_image(frame)
    for angle in (0,-2,2,-4,4):
        for dx,dy in [(0,0),(-8,-6),(8,6)]:
            img=src.rotate(angle,Image.Resampling.BILINEAR,translate=(dx,dy),fillcolor=(0,0,0))
            stock, answers=read(to565(img))
            if not angle and not dx: print('original',name,stock,answers)
            for k in ('total',abs(angle)):
                counts[k]['samples']+=1
                counts[k]['found_table']+=stock
                counts[k]['all_correct']+=answers==key
                counts[k]['found_but_digit_issue']+=stock and answers!=key
print(dict(counts))
