import ctypes as c
from pathlib import Path
import random
import numpy as np
from PIL import Image

class Box(c.Structure):
    _fields_=[(n,c.c_int) for n in ("l","t","r","b")]
class Exam(c.Structure):
    _fields_=[("layout",c.c_int*2),("nf",c.c_uint),("nb",c.c_uint),("boxes",Box*5),
              ("key",c.c_int*20),("points",c.c_uint*20)]
class Score(c.Structure):
    _fields_=[(n,c.c_uint) for n in ("front","back","front_max","back_max","correct","front_count","wrong","review")]
ui=c.CDLL(str(Path("work/ui34-test.dll").resolve()))
ui.omr_score_exam.argtypes=(c.POINTER(Exam),c.POINTER(c.c_int),c.c_int)
ui.omr_score_exam.restype=Score
ui.omr_score_digits.argtypes=(c.POINTER(Score),c.c_int)
ui.omr_score_digits.restype=c.c_uint32
ui.dashboard_score.argtypes=(c.c_uint,c.POINTER(Score),c.c_int,c.c_int)
rng=random.Random(340)
def bcd(n):
    return int(str(n).rjust(4,'F'),16)
def check(nf,nb,final,ans,points):
    exam=Exam()
    exam.nf,exam.nb=nf,nb
    for i in range(nf+nb):
        exam.key[i]=1 if i<nf else 17
        exam.points[i]=points[i]
    a=(c.c_int*20)(*ans)
    sc=ui.omr_score_exam(c.byref(exam),a,final)
    known=nf+nb if final else nf
    good={i for i in range(known) if ans[i]==exam.key[i]}
    w={i for i in range(known) if ans[i]!=exam.key[i] and ans[i]!=-2}
    r={i for i in range(known) if ans[i]==-2}
    assert (sc.wrong,sc.review)==tuple(sum(1<<i for i in indexes) for indexes in (w,r))
    assert (sc.front,sc.back)==tuple(sum(points[i] for i in good if (i<nf)==front) for front in (True,False))
    assert (sc.front_max,sc.back_max,sc.correct,sc.front_count)==(sum(points[:nf]),sum(points[nf:]),len(good),nf)
    assert ui.omr_score_digits(c.byref(sc),nb and not final)==(bcd(sc.front)<<16 | (65535 if nb and not final else bcd(sc.back)))
    ui.dashboard_score(2 if nb else 5,c.byref(sc),final,nb!=0)
    data=np.ctypeslib.as_array((c.c_uint8*(480*272//2)).in_dll(ui,"dashboard_pixels"))
    img=np.stack((data>>4,data&15),axis=1).reshape(272,480)
    # Count every visible wrong/review chip; check both categories stay in the bottom card.
    for color,count in [(10,len(w)),(7,len(r))]:
        tiles=0
        for y in (157,184,188,215):
            if y not in ([157]+([184] if len(w)>10 else []) if color==10 else
                         [188+27*(len(w)>10)]+([215] if len(r)>10 else [])): continue
            for x in range(124,454,33):
                if np.any(img[y:y+23,x:x+29]==color): tiles+=1
        assert tiles==count,(color,tiles,count)
    assert not img[257:].any()
    return img
def save(p,a):
    palette=[0x1084,0x20e7,0x318a,0xffff,0xad98,0x559f,0x364f,0xfe45,0xb51f,0x263a,0xfc4b]
    colors=np.array([[(c>>11)*255//31,((c>>5)&63)*255//63,(c&31)*255//31] for c in palette],np.uint8)
    Image.fromarray(colors[a]).save("work/"+p+".png")
for n in range(240):
    nf,nb=[(15,5),(20,0),(10,2)][n%3]
    points=([4]*15+[8]*5 if nf==15 else [5]*20 if nf==20 else [800]*10+[500]*2)
    a=[rng.choice([1,1,1,3,-1,-2]) if i<nf else rng.choice([17,17,42,0,-1,-2]) for i in range(nf+nb)]
    check(nf,nb,n%2,a,points)
save("ui34-math",check(15,5,1,[1,1,3]+[1]*12+[17,42,-1,17,-2],[4]*15+[8]*5))
save("ui34-wrong20",check(20,0,1,[-1]*20,[5]*20))
save("ui34-review20",check(20,0,1,[-2]*20,[5]*20))
save("ui34-front",check(15,5,0,[1]*15+[-2]*5,[4]*15+[8]*5))
print("244 fixtures passed: split scores, FND digits, blank / wrong / review masks, TFT question chips.")
