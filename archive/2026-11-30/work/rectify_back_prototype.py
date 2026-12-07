from pathlib import Path
exec(Path('work/test_back_pose325.py').read_text().split('counts=defaultdict')[0])

# Search for a line darker than both of its neighbours over several separated
# spans, so a short pen stroke is unlikely to supply a table edge.
def rule(g,horizontal,along,where):
    delta=3
    a=np.arange(*along,3)
    step=np.arange(-8,8.1,.5)
    slopes=np.tan(np.radians(step))
    shift=np.rint(slopes[:,None]*(a-a.mean())).astype(int)
    p=np.arange(*where)
    v=p[:,None,None]+shift
    if horizontal:
        val=g[v,a]
        contrast=np.minimum(g[v-delta,a],g[v+delta,a])-val
    else:
        v=np.clip(v,delta,479-delta)
        val=g[a,v]
        contrast=np.minimum(g[a,v-delta],g[a,v+delta])-val
    chunks=np.array_split(contrast,4,axis=-1)
    means=np.stack([c.mean(axis=-1) for c in chunks])
    score=.6*np.median(means,axis=0)+.4*np.min(means,axis=0)
    i,j=np.unravel_index(score.argmax(),score.shape)
    return (slopes[j],p[i]-slopes[j]*a.mean(),score[i,j])

def cross(h,v):
    # y=h0*x+h1, x=v0*y+v1
    x=(v[0]*h[1]+v[1])/(1-v[0]*h[0])
    return (x,h[0]*x+h[1])

def estimate(frame):
    g=((frame>>5)&63).astype(int)
    top=rule(g, True,(104,358),(46,107))
    bot=rule(g, True,(104,358),(169,227))
    left=rule(g,False,(94,182),(41,90))
    mid=rule(g,False,(94,182),(207,272))
    right=rule(g,False,(94,182),(387,449))
    rules=top,bot,left,mid,right
    if min(r[2] for r in rules)<1.3: return None
    q=[]
    for l,r in [(left,mid),(mid,right)]:
        corners=np.array([cross(top,l),cross(bot,l),cross(bot,r),cross(top,r)])
        if min(corners[2:,0]-corners[[1,0],0])<144: return None
        if min(corners[[1,2],1]-corners[[0,3],1])<103: return None
        q.append(corners)
    return q

def rectify(im,qs):
    canvas=Image.new('RGB',(480,272))
    for i,quad in enumerate(qs):
        patch=im.transform((185,132),Image.Transform.QUAD,tuple(quad.ravel()),Image.Resampling.BILINEAR)
        canvas.paste(patch,(64+i*185,72))
    return to565(canvas)

def read_fixed(frame,qs=None):
    ptr=frame.ctypes.data_as(ct.POINTER(ct.c_uint16));out=[]
    for i in range(5):
        y=72+round((.19+.23*(0 if i==4 else i))*132)
        x=249 if i==4 else 64
        box=Box(x+30,y-7,x+166,y+8)
        if qs is not None:
            quad=qs[int(i==4)]
            def source_point(u,v):
                a,b,c,d=quad
                return (1-v)*((1-u)*a+u*d)+v*((1-u)*b+u*c)
            mapped=np.array([source_point(u,v) for u in [30/185,166/185]
                             for v in [(y-7-72)/132,(y+8-72)/132]])
            lo=np.floor(mapped.min(axis=0)).astype(int)
            hi=np.ceil(mapped.max(axis=0)).astype(int)
            box=Box(lo[0],lo[1],hi[0],hi[1])
        texts=[]
        for tr in (9,12,14):
            digit=np.zeros((32,128),dtype='u1')
            groups=lib.omr_prepare_digits_at_contrast(ptr,box,tr,digit.ctypes.data_as(ct.POINTER(ct.c_uint8)))
            if groups==0 and tr==9: break
            if groups<=0: continue
            text=predict(digit)
            if len(text)<groups or len(text)>3:continue
            if text in texts:break
            texts.append(text)
        else:
            out.append('?')
            continue
        out.append(text if groups>0 else '')
    return tuple(out)

counts=defaultdict(Counter)
for name in ('v321-real-back','v323-92-back','v324-back'):
    frame=np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
    src=rgb_image(frame)
    for angle in (0,-2,2,-4,4):
        for dx,dy in [(0,0),(-8,-6),(8,6)]:
            img=src.rotate(angle,Image.Resampling.BILINEAR,translate=(dx,dy),fillcolor=(0,0,0))
            raw=to565(img); qs=estimate(raw)
            old=read(raw)[1]
            answers=read_fixed(rectify(rgb_image(raw),qs)) if qs is not None else ()
            direct=read_fixed(raw,qs) if qs is not None else ()
            for k in ('total',abs(angle)):
                counts[k]['samples']+=1;counts[k]['found']+=qs is not None
                counts[k]['original']+=old==key;counts[k]['rectified']+=answers==key
                counts[k]['old_or_rectified']+=old==key or answers==key
                counts[k]['direct_all']+=direct==key
                counts[k]['direct_items']+=sum(x==y for x,y in zip(direct,key))
                counts[k]['correct_digits']+=sum(x==y for x,y in zip(answers,key))
            if old!=key and answers!=key:print(name,angle,dx,answers)
print(dict(counts))
