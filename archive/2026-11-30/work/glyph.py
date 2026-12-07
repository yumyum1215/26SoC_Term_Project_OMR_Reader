from model import *
def glyphs(v):
    a=im[v-10:v+22,62:216,1]
    ink=(np.percentile(a,90)-a).clip(0,255)
    mask=ink>35
    glyphs=[]
    for y,x in np.argwhere(mask):
        if not mask[y,x]: continue
        stack=[(y,x)]
        mask[y,x]=False
        points=[]
        while stack:
            yy,xx=stack.pop()
            points.append((yy,xx))
            for i in range(max(0,yy-1),min(yy+2,len(a))):
                for j in range(max(0,xx-1),min(xx+2,a.shape[1])):
                    if mask[i,j]: stack.append((i,j)); mask[i,j]=False
        if len(points)<6: continue
        ys,xs=np.array(points).T
        if ys.max()-ys.min()<4: continue
        c=np.zeros((ys.ptp()+1,xs.ptp()+1)) if False else np.zeros((np.ptp(ys)+1,np.ptp(xs)+1))
        c[ys-ys.min(),xs-xs.min()]=ink[ys,xs]
        glyphs.append((xs.min(),c))
    return [c for _,c in sorted(glyphs,key=lambda z:z[0])]
def render(c,h,wfloor):
    w=min(30,max(wfloor,round(c.shape[1]*h/c.shape[0])))
    g=np.uint8((c*255/max(1,np.percentile(c[c>0],75))).clip(0,255))
    return np.array(Image.fromarray(g).resize((w,h), Image.Resampling.BILINEAR))
if __name__=='__main__':
 for v in (89,122,155):
    cs=glyphs(v)
    print(v,[c.shape for c in cs])
    for h in (18,22,24,26):
      for floor in (4,8,12):
        image=np.zeros((32,128),dtype='u1')
        glyph=[render(c,h,floor) for c in cs]
        x=(128-sum(g.shape[1] for g in glyph)-6*(len(glyph)-1))//2
        solo=[]
        for g in glyph:
            single=np.zeros_like(image); left=(128-g.shape[1])//2
            single[(32-h)//2:(32-h)//2+h,left:left+g.shape[1]]=g;solo.append(predict(single))
            image[(32-h)//2:(32-h)//2+h,x:x+g.shape[1]]=g;x+=g.shape[1]+6
        print(h,floor,solo,predict(image))

