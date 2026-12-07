import numpy as np
from PIL import Image
palette=np.array([0x1084,0x20e7,0x318a,0xffff,0xad98,0x559f,0x364f,0xfe45,0xb51f,0x263a,0xfc4b],dtype=np.uint32)
def render(name):
    buf=np.fromfile('work/forms/'+name+'.bin',dtype=np.uint8)
    v=palette[np.stack([buf>>4,buf&15],axis=1).reshape(272,480)]
    a=np.stack(((v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31),axis=2)
    return Image.fromarray(a.astype('u1'))
out=Image.new('RGB',(480,544));out.paste(render('score'));out.paste(render('summary'),(0,272));out.save('work/forms/dash.png')
