from pathlib import Path
import numpy as np
from PIL import Image
from itertools import groupby
from numpy.lib.stride_tricks import sliding_window_view
data=next(Path('..').parent.glob('nothing_omr'), None)
data=next(Path('../../2026-11-23').glob('*/OMR*/sd-test/OMRCNN.BIN')).read_bytes()
w=np.frombuffer(data,dtype='i1',count=21160,offset=12).astype('i4')
b=np.frombuffer(data,dtype='<i4',count=123,offset=21172)
exp=np.frombuffer(data,dtype='i1',offset=21664)
def predict(image):
    x=(image.astype('i4')*128+127)//255
    x=x[None,:,:]
    wi=bi=0
    for oc,sy,sx,k in [(8,2,2,3),(16,2,2,3),(24,2,1,3),(32,2,1,3),(32,1,1,3),(11,1,1,1)]:
        n=oc*x.shape[0]*k*k
        filt=w[wi:wi+n].reshape(oc,-1)
        z=np.pad(x,((0,0),(k//2,k//2),(k//2,k//2)))
        z=sliding_window_view(z,(k,k),axis=(1,2))[:,::sy,::sx,:,:].transpose(1,2,0,3,4)
        y=z.reshape(*z.shape[:2],-1)@filt.T+b[bi:bi+oc]
        y=np.rint(np.ldexp(y.astype(float), exp[bi:bi+oc])).clip(0 if k==3 else -32768,255 if k==3 else 32767)
        x=y.astype('i4').transpose(2,0,1)
        bi+=oc
        wi+=n
    return ''.join(str(i-1) for i,_ in groupby(x.sum(axis=1).argmax(axis=0)) if i)
im=np.array(Image.open('work/sample.png')).astype(int)
if __name__=='__main__':
 for v in [89,122,155]:
    raw=im[v-10:v+22,62:216,:3].max(axis=2)
    m=255-raw
    print(v,np.percentile(raw,[0,1,5,50,90,100]))
    for t in [48,64,80]:
        ys,xs=np.where(m>t)
        print(t,(xs.min(),ys.min(),xs.max(),ys.max()))
    for row in (m>64):
        print(''.join('#' if j else '.' for j in row)[35:125])
