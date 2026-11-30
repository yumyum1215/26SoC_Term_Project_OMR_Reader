import ctypes as c
from subjects import *
import numpy as np
lib=c.CDLL(str(Path('work/grading3.dll').resolve()))
layout=(c.c_int*2)(4200,1220)
grade=(c.c_int*3)()
def test(i,mode):
    raw=np.fromfile('work/forms/front%d.bin'%i,dtype='u2')
    if mode:
        rgb=np.stack(((raw>>11)*255//31,((raw>>5)&63)*255//63,(raw&31)*255//31),axis=1).astype('i4')
        rgb=np.clip((rgb*.8+55) if mode==1 else rgb*.82,0,255).astype('u2')
        raw=((rgb[:,0]>>3)<<11)|((rgb[:,1]>>2)<<5)|(rgb[:,2]>>3)
    ptr=raw.ctypes.data_as(c.POINTER(c.c_uint16))
    subject=lib.omr_subject(ptr,layout)
    valid=lib.omr_identity(ptr,layout,grade)
    correct=list(map(int,keys[i-1].replace(' ','')))
    a=(c.c_int*20)()
    ok=lib.omr_front(ptr,layout,len(correct),a)
    print(i,mode,subject,valid,list(grade),ok,''.join(map(str,list(a)[:len(correct)])))
    return subject==i and valid and list(grade)==[1,2,3] and ok and list(a)[:len(correct)]==correct
assert all([test(i,m) for i in range(1,7) for m in range(3)])
