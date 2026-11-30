from pathlib import Path
import ctypes as c,numpy as np
from PIL import Image
class Exam(c.Structure):
    _fields_=[('layout',c.c_int*2),('nf',c.c_uint),('nb',c.c_uint),('boxes',(c.c_int*4)*5),('key',c.c_int*20),('points',c.c_uint*20)]
lib=c.CDLL('./work/grade331.dll')
exam=Exam();exam.nf=20
colors=np.array([0x1084,0x20e7,0x318a,0xffff,0xad98,0x559f,0x364f,0xfe45,0xb51f,0x263a,0xfc4b],dtype='u4')
buf=np.frombuffer((c.c_ubyte*(480*272//2)).in_dll(lib,'dashboard_pixels'),dtype=np.uint8)
for desired in [[4,13],list(range(1,21))]:
    ans=(c.c_int*20)(*[(-2 if q in desired else 1) for q in range(1,21)])
    for q in range(20):exam.key[q]=1;exam.points[q]=5
    lib.dashboard_score(1,c.byref(exam),ans,1,1)
    idx=np.stack((buf>>4,buf&15),axis=1).reshape(272,480)
    for i in range(len(desired)):
        x,y=32+(i%10)*41,98+(i//10)*35
        assert (idx[y:y+28,x:x+37]==7).any()
    if len(desired)==2:
        v=colors[idx]
        im=Image.fromarray(np.stack(((v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31),2).astype('u1'))
        im.save('work/review331-example.png')
print('PASS visible question list for 2 and 20 ambiguous answers')
