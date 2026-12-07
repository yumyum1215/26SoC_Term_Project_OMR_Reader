from pathlib import Path
exec(Path('work/check33.py').read_text().split('pdf=Image.open')[0])
from PIL import ImageDraw
import sys
path=Path(sys.argv[1]) if len(sys.argv)>1 else Path('work/math342-last-back.bin')
frame=np.fromfile(path,'<u2').reshape(272,480)
fptr=frame.ctypes.data_as(ct.POINTER(ct.c_uint16))
boxes=Boxes()
kind=lib.omr_locate_math_back(fptr,boxes)
print("layout",kind)
im=rgb_image(frame)
draw=ImageDraw.Draw(im)
for i,box in enumerate(boxes if kind else []):
    x,y,r,bottom=box
    draw.rectangle((x,y,r-1,bottom-1),outline=(255,135,0))
    draw.text((x,y-12),str(i+16),fill="red")
    vals=[]
    for tr in (9,12,14):
        strip=np.zeros((32,128),dtype='u1')
        n=lib.omr_prepare_digits_at_contrast(fptr,box,tr,strip.ctypes.data_as(ct.POINTER(ct.c_uint8)))
        txt=predict(strip) if n>0 else ""
        vals.append((n,txt))
        Image.fromarray(strip).save(f'work/math342-strip-{i+16}-{tr}.png')
    print(i+16,tuple(box),vals)
im.resize((960,544)).save('work/math342-last-overlay.png')
