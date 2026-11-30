from pathlib import Path
exec(Path('work/validate322.py').read_text(encoding='utf-8').split("a=np.fromfile('work/v321-number-front.bin'")[0].replace('grading322.dll','grading323.dll'))
test= c.CDLL('./work/ink-variants.dll')
for filename in ['v321-real-back','v323-92-back']:
    image=np.fromfile('work/'+filename+'.bin','<u2').reshape(272,480)
    ok,boxes=get_boxes(image)
    print(filename,ok)
    for threshold in range(6,16):
        hits=[]
        for roi in boxes:
            a=np.zeros((32,128),dtype='u1')
            n=test.prepare_at(threshold,ptr(image),roi,a.ctypes.data_as(c.POINTER(c.c_uint8)))
            hits.append(predict(a) if n>0 else str(n))
        print(threshold,hits)
