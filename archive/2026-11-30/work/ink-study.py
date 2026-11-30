from pathlib import Path
from ctypes import CDLL,POINTER,c_uint16,c_int
import numpy as np
lib=CDLL('./work/front32-debug.dll')
def read(path):
    a=np.fromfile(path,'<u2').reshape(272,480)
    xs=(c_int*270)();ys=(c_int*270)()
    if not lib.coordinates(a.ctypes.data_as(POINTER(c_uint16)),(c_int*2)(4200,1220),xs,ys):
        return
    t=a.astype(int)
    lum=(t>>11)*2+((t>>5)&63)+(t&31)*2
    result=[]
    for x,y in zip(xs,ys):
        center=lum[y-4:y+5,x-2:x+3]
        left=lum[y-4:y+5,x-6:x-1];right=lum[y-4:y+5,x+2:x+7]
        bg=np.minimum(left,right)
        diff=bg-center
        is_ink=(bg>=85)&(diff>=np.where(bg>=145,19,(bg+3)//8))
        dense=is_ink[:-1,:-1]&is_ink[1:,:-1]&is_ink[:-1,1:]&is_ink[1:,1:]
        result.append([is_ink.sum(), ((diff>=30)&(bg>=85)).sum(),((diff>=40)&(bg>=85)).sum(),dense.sum(),np.sum(np.where(is_ink,diff,0)),x,y])
    return np.array(result).reshape(27,10,-1)
if __name__=='__main__':
    for n in ['v322-repeated-number-front','v321-number-front','v32-error-front','math-front-retest']:
        s=read('work/'+n+'.bin')
        print(n)
        print('number units',s[4,:,:5].T)
        print('number tens',s[3,:,:5].T)
