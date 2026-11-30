from pathlib import Path
exec(Path('work/check33.py').read_text().split('pdf=Image.open')[0])

def profiles(frame,boxes,side):
    g=((frame.astype('i4')>>5)&63)
    first,last=(boxes[4],boxes[4]) if side else (boxes[0],boxes[3])
    y0=first[1]-2
    y1=y0+boxes[3][1]-boxes[0][1]+12
    width=first[2]-first[0]
    mid=round((first[0]+last[0])/2)
    pos=np.arange(mid-width//3,mid+width//9+1)
    samples=np.arange(y0,y1,2);cy=(samples[0]+samples[-1])//2
    ranks=[]
    for slope in np.arange(-12,13,1)/100:
        xx=pos[:,None]+np.rint((samples-cy)*slope).astype(int)
        def val(delta):return g[samples,xx+delta]
        line=np.clip(np.minimum(val(-3),val(3))-val(0),-7,7)
        means=np.stack([a.mean(axis=1) for a in np.array_split(line,4,axis=1)])
        vals=np.sort(means,axis=0)[1:3].mean(axis=0)
        for a in range(len(pos)):
            for gap in range(round(width*.09),round(width*.15)+1):
                c=a+gap
                if c>=len(pos) or abs(pos[c]-mid)>width*.16: continue
                oa,ib=vals[a],vals[c]
                if oa<0.7 or ib<0.65: continue
                rank=min(oa,ib)+0.28*max(oa,ib)
                ranks.append((round(rank,2),pos[a],pos[c],round(slope,2),round(oa,2),round(ib,2)))
    return sorted(ranks,reverse=True)[:4]
if __name__=='__main__':
    for name in ['math342-last-back','v321-real-back','v323-92-back','v324-back','back33-pair0']:
        f=np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
        boxes=Boxes()
        if lib.omr_locate_math_back(f.ctypes.data_as(ct.POINTER(ct.c_uint16)),boxes)!=1:continue
        print(name)
        for side in (0,1):print(profiles(f,boxes,side)[:2])
