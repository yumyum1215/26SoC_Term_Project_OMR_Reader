from pathlib import Path
exec(Path('work/validate32.py').read_text().replace('grading32.dll', 'grading322.dll'))
from PIL import Image
import pypdfium2 as pdfium
model = Path('work/model.py').read_text().split('im=np.array')[0]
model = model[:model.index('data=next')] + "data=Path('outputs/OMR-six-3.2/sd/OMRCNN.BIN').read_bytes()\n" + model[model.index('w=np.frombuffer'):]
exec(model)
def ptr(a): return a.ctypes.data_as(c.POINTER(c.c_uint16))
box_array = (c.c_int*4)*5
def get_boxes(a):
    boxes=box_array()
    return lib.omr_stock_back_boxes(ptr(a),boxes), boxes
a=np.fromfile('work/v321-number-front.bin','<u2').reshape(272,480)
print('latest real front',run(a))
bad=a.copy()
bad[32:58,109:121]=65535
print('front without first timing bar',run(bad)[:2])
a=np.fromfile('work/v321-real-back.bin','<u2').reshape(272,480)
ok,boxes=get_boxes(a)
assert ok
for roi in boxes:
    normalized=np.zeros((32,128),dtype='u1')
    cnt=lib.omr_prepare_digits(ptr(a),roi,normalized.ctypes.data_as(c.POINTER(c.c_uint8)))
    print(list(roi),cnt,predict(normalized))
doc=pdfium.PdfDocument('outputs/OMR-six-3.2/forms/02-수학.pdf')
im=doc[1].render(scale=3).to_pil().convert('RGB')
page_mm=210
left,top=(210-180)/2,(297-194*180/420)/2
box=(left/210*im.width,top/297*im.height,(210-left)/210*im.width,(297-top)/297*im.height)
crop=im.crop(tuple(round(x) for x in box)).resize((420,194),Image.Resampling.LANCZOS)
result=Image.new('RGB',(480,272),(0,0,0)); result.paste(crop,(30,38))
arr=np.array(result,dtype='u2'); r,g,b=arr.transpose(2,0,1)
assert not get_boxes(np.ascontiguousarray(((r>>3)<<11)|((g>>2)<<5)|(b>>3)))[0]
print('PDF back retains configured boxes')
