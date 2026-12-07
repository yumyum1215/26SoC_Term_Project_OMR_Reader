from pathlib import Path
import ctypes as c
import numpy as np
from subjects import keys
lib=c.CDLL(str(Path('work/grading32.dll').resolve()))
layout=(c.c_int*2)(4200,1220)
def run(frame):
    im=np.array(frame,copy=True)
    im[:32]=0; im[240:]=0; im[:,:24]=0; im[:,456:]=0
    ptr=im.ctypes.data_as(c.POINTER(c.c_uint16))
    grade=(c.c_uint*3)();diag=(c.c_int*56)()
    valid=lib.omr_identity(ptr,layout,grade,diag)
    subject=lib.omr_subject(ptr,layout)
    n=15 if subject==2 else 20
    answers=(c.c_int*20)()
    front=lib.omr_front(ptr,layout,n,answers)
    return valid,subject,list(answers)[:n] if front else [],list(diag)[:6]
for i in range(1,7):
    a=np.fromfile(f'work/forms/front{i}.bin','<u2').reshape(272,480)
    for factor,offset in [(1,0),(.8,55),(.82,0)]:
        rgb=np.stack(((a>>11)*255//31,((a>>5)&63)*255//63,(a&31)*255//31),axis=2)
        r,g,b=np.clip(rgb*factor+offset,0,255).astype('u2').transpose(2,0,1)
        valid,subject,ans,_=run(((r>>3)<<11)|((g>>2)<<5)|(b>>3))
        assert valid and subject==i and ans==list(map(int,keys[i-1].replace(' ','')))
print('PASS 18 form/exposure cases')
for name in ['math-front-live','math-front-retest','math-latest-front','math-latest-back']:
    result=run(np.fromfile('work/'+name+'.bin','<u2').reshape(272,480))
    print(name,result)
    if 'latest' in name:assert result[0] and result[1]==2
back=np.fromfile('work/frame.bin','<u2').reshape(272,480)[::-1]
valid,subject,_,_=run(back);assert not valid and subject!=2
print('PASS original back image accepted by side guard; repeated front rejected')
