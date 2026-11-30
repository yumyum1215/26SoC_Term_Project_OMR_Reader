from model import *
def prep(v,mode,h,factor):
    a=im[v-9:v+30,62:216,:3]
    # Intensity relative to the paper. Blue/colored form lines are weak in the brightest channel.
    a=(a.max(axis=2) if mode==0 else a[:,:,1])
    paper=np.percentile(a,90)
    ink=(paper-a).clip(0,255)
    ys,xs=np.where(ink>=max(32,ink.max()*.28))
    crop=ink[ys.min():ys.max()+1,xs.min():xs.max()+1]
    black=np.percentile(crop[crop>=32],85)
    crop=np.uint8(((crop-12)*255/max(1,black-12)).clip(0,255))
    w=min(120,round(crop.shape[1]*h/crop.shape[0]*factor))
    glyph=np.array(Image.fromarray(crop).resize((w,h),Image.Resampling.BILINEAR))
    image=np.zeros((32,128),dtype='u1')
    x=(128-w)//2
    image[(32-h)//2:(32-h)//2+h,x:x+w]=glyph
    return predict(image)
for mode in (0,1):
 for h in (18,22,24,26,28):
    for f in (1,1.25,1.5):
        print(mode,h,f,[prep(v,mode,h,f) for v in (89,122,155)])
