from pathlib import Path
import ctypes as c, numpy as np
from PIL import Image
exec(Path('work/test_back_pose325.py').read_text().split('counts=defaultdict')[0].replace("Path('work/back-pose-325.dll')","Path('work/libomr33.dll')").replace('lib.omr_stock_back_boxes(ptr,boxes)','lib.omr_locate_math_back(ptr,boxes)'))
pdf=Image.open('work/back33-pdf.png')
for name,img in [('pdf',pdf)]+[(n,rgb_image(np.fromfile('work/'+n+'.bin','<u2').reshape(272,480))) for n in ('v321-real-back','v323-92-back','v324-back')]:
    tally=Counter()
    for angle in (0,-2,2,-4,4):
        for dx,dy in [(0,0),(-8,-6),(8,6)]:
            raw=to565(img.rotate(angle,Image.Resampling.BILINEAR,translate=(dx,dy)))
            boxes=Boxes(); kind=lib.omr_locate_math_back(raw.ctypes.data_as(ct.POINTER(ct.c_uint16)),boxes)
            tally[kind]+=1
            if kind: assert kind==(2 if name=='pdf' else 1),(name,kind)
            if not angle and not dx:assert kind
            if kind==1:tally['perfect']+=read(raw)[1]==key
    print(name,dict(tally))
for raw in [np.zeros((272,480),'u2'),np.full((272,480),65535,'u2'),np.fromfile('work/v323-60-front.bin','<u2').reshape(272,480)]:
    print('negative layout',lib.omr_locate_math_back(raw.ctypes.data_as(ct.POINTER(ct.c_uint16)),Boxes()))
colors=np.array([0x1084,0x20e7,0x318a,0xffff,0xad98,0x559f,0x364f,0xfe45,0xb51f,0x263a,0xfc4b],dtype='u4')
buf=np.frombuffer((c.c_ubyte*(480*272//2)).in_dll(lib,'dashboard_pixels'),dtype=np.uint8)
for index in [2,8,10]:
    lib.dashboard_notice(index,17 if index==10 else 0)
    pal=colors[np.stack((buf>>4,buf&15),axis=1).reshape(272,480)]
    rgb_image(pal).save('work/screen33-'+str(index)+'.png')
