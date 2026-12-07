from PIL import Image
import numpy as np
from pathlib import Path
a=np.fromfile('work/math-front-live.bin','<u2').reshape(272,480).astype(int)
r,g,b=a>>11,a>>5&63,a&31
paper=(r>=22)&(g>=44)&(b>=22)
light=2*r+g+2*b
ink=(np.roll(light,4,axis=1)>=115)&(np.roll(light,-4,axis=1)>=115)&(light+19<=np.roll(light,4,axis=1))&(light+19<=np.roll(light,-4,axis=1))
top=next((i for i in range(16,92) if paper[i,48:320:4].sum()>=42),92)
print('paper top',top)
def findbars(start,end):
    columns=[]
    for x in range(65,455):
        v=ink[start:end,x]
        d=np.diff(np.r_[0,v,0].astype(int))
        ys=np.where(d==1)[0];lens=np.where(d==-1)[0]-ys
        if len(lens) and 3<=max(lens)<=13:
            n=np.argmax(lens)
            columns.append((x,ys[n]+start+(lens[n]//2),lens[n]))
    groups=[]
    for c in columns:
        if not groups or c[0]!=groups[-1][-1][0]+1:groups.append([])
        groups[-1].append(c)
    return [(round(np.average(np.array(j)[:,0],weights=np.array(j)[:,2])),round(np.average(np.array(j)[:,1],weights=np.array(j)[:,2])),len(j)) for j in groups]
print(findbars(max(16,top-7),top+22))
im=Image.open('work/math-front-live.png')
im.crop((86,35,187,220)).resize((303,555)).save('work/math-metadata.png')
