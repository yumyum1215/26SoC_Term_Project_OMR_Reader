from pathlib import Path
exec(Path('work/check33.py').read_text().split('pdf=Image.open')[0])
class Observation(ct.Structure):
    _fields_=[('layout',ct.c_int),('boxes',Boxes),('answers',ct.c_int*5)]
readings=(Observation*3)(); answer=(ct.c_int*5)(-9,-9,-9,-9,-9)
for i in range(3):
    readings[i].layout=1
    for j in range(5):
        readings[i].boxes[j]=Box(60+j,80+j,90+j,95+j)
        readings[i].answers[j]=17+j
assert lib.omr_back_consensus(readings,2,answer)==0 and answer[4]==21
readings[0].answers[0]=22
assert lib.omr_back_consensus(readings,2,answer)==1
assert lib.omr_back_consensus(readings,3,answer)==0 and answer[0]==17
readings[1].boxes[0][1]+=8
assert lib.omr_back_consensus(readings,2,answer)==-1
readings[1].boxes[0][1]-=8
readings[0].answers[1]=readings[1].answers[1]=-1
readings[0].answers[0]=readings[1].answers[0]=-2
assert lib.omr_back_consensus(readings,2,answer)==1
readings[0].answers[0]=readings[1].answers[0]=17
assert lib.omr_back_consensus(readings,2,answer)==0 and answer[1]==-1
readings[1].layout=2
assert lib.omr_back_consensus(readings,2,answer)==-1
print('PASS multi-frame agreement, disagreement, motion, blank and form mismatch')
frame=np.fromfile('work/v321-real-back.bin','<u2').reshape(272,480)
src=rgb_image(frame)
for scale_angle in (2,-2,4,-4):
    for shift in [(0,0),(-4,-3),(4,3)]:
        for i,(dx,dy) in enumerate([shift,(shift[0]+1,shift[1])]):
            raw=to565(src.rotate(scale_angle,Image.Resampling.BILINEAR,translate=(dx,dy)))
            kind=lib.omr_locate_math_back(raw.ctypes.data_as(ct.POINTER(ct.c_uint16)),readings[i].boxes)
            readings[i].layout=kind
            ans=read(raw)[1]
            if kind!=1 or ans!=key:break
            readings[i].answers=(ct.c_int*5)(*map(int,ans))
            raw.tofile('work/back33-pair%d.bin'%i)
        else:
            if lib.omr_back_consensus(readings,2,answer)==0:
                print('Pair for FPGA',scale_angle,shift,list(answer))
                raise SystemExit
raise AssertionError('Tilted stable pair missing')
