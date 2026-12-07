from pathlib import Path
import numpy as np
from PIL import Image, ImageFont, ImageDraw

src=next(Path("work/release33/source/app").rglob("omr_display.c")).parent
im=np.array(Image.open('work/back33-pdf.png'))[:,:,1].astype(int)//4
anchors=['/* Zero-mean templates from the published math PDF (green channel). */']
entries=[]
for i,(x,y,w,h) in enumerate([(58,62,23,13),(48,100,11,9),(48,135,11,9),(48,170,11,9),(250,100,11,9),(250,135,11,9)]):
    values=im[y-h//2:y+h//2+1,x-w//2:x+w//2+1].flatten()
    weights=values-int(values.mean())
    delta=int(weights.sum())
    if delta: weights[np.argsort(-weights)[:delta]]-=1
    assert weights.sum()==0
    anchors.append('static const signed char anchor%d[]={%s};'%(i,','.join(map(str,weights))))
    entries.append('{%d,%d,%d,%d,anchor%d,%d}'%(x,y,w,h,i,int(weights@weights)))
anchors.append('static const Patch pdf_patches[]={'+','.join(entries)+'};')
(src/'omr_pdf_anchors.h').write_text('\n'.join(anchors)+'\n')

front='앞면 다시 촬영'; back='뒷면 다시 촬영'; device='장치 확인'
front_key='1번 버튼으로 앞면 다시 촬영'; back_key='2번 버튼으로 뒷면만 다시 촬영'
notices={
 'GRADE':(front,'학년을 확인해 주세요','학년 칸에 한 곳만 진하게 표시해 주세요.',front_key),
 'CLASS':(front,'반을 확인해 주세요','반의 십의 자리와 일의 자리를 확인해 주세요.',front_key),
 'NUMBER':(front,'학생 번호를 확인해 주세요','번호의 두 자리에 각각 한 칸씩 표시해 주세요.',front_key),
 'TIMING':(front,'위쪽 기준선을 찾지 못했어요','검은 막대가 모두 가이드 안에 보이게 해 주세요.',front_key),
 'BRIGHT':(front,'카드에 빛이 반사돼요','종이에 닿는 빛의 방향을 바꿔 주세요.',front_key),
 'SUBJECT':(front,'과목 코드를 확인해 주세요','과목 코드 두 자리의 마킹을 확인해 주세요.',front_key),
 'FRONT_MARK':(front,'객관식 답란을 찾지 못했어요','카드를 가이드 안에 반듯하게 맞춰 주세요.',front_key),
 'WRONG_SIDE':(back,'앞면이 보이고 있어요','서보가 카드를 뒷면으로 뒤집었는지 봐 주세요.',back_key),
 'BACK_LAYOUT':(back,'뒷면 표를 찾지 못했어요','답란 전체가 가이드 안에 보이게 맞춰 주세요.',back_key),
 'MOTION':(back,'촬영 중 카드가 움직였어요','카드가 멈춘 뒤 다시 촬영해 주세요.',back_key),
 'BACK_OCR':(back,'손글씨를 다시 확인해 주세요','숫자 사이를 띄우고 반사광을 줄여 주세요.',back_key),
 'BACK_LIGHT':(back,'답란에 빛이 반사돼요','숫자가 선명하게 보이도록 빛을 조절해 주세요.',back_key),
 'CAP_FRONT':(front,'앞면을 촬영하지 못했어요','카드 위치와 카메라 연결을 확인해 주세요.',front_key),
 'CAP_BACK':(back,'뒷면을 촬영하지 못했어요','카드 위치와 카메라 연결을 확인해 주세요.',back_key),
 'CAMERA':(device,'카메라 영상을 받을 수 없어요','카메라 연결 상태를 확인해 주세요.','연결 후 카드를 가이드에 맞춰 주세요'),
 'SD':(device,'SD 카드를 읽지 못했어요','SD 카드와 루트의 KEY.TXT를 확인해 주세요.','확인 후 보드를 다시 시작해 주세요'),
 'KEY':(device,'과목 정답표를 읽지 못했어요','SD 카드에 있는 과목별 정답 파일을 확인해 주세요.',front_key),
 'MODEL':(device,'손글씨 모델을 읽지 못했어요','SD 카드의 OMRCNN.BIN 파일을 확인해 주세요.','파일 확인 후 보드를 다시 시작해 주세요'),
 'SAVE':(device,'채점 결과를 저장하지 못했어요','SD 카드의 연결과 남은 용량을 확인해 주세요.','확인 후 다시 측정해 주세요'),
 'SUMMARY':(device,'집계 결과를 읽지 못했어요','SD 카드의 채점 기록을 확인해 주세요.','3번 버튼으로 다시 조회'),
 'CLEAR':(device,'기록을 지우지 못했어요','SD 카드의 연결 상태를 확인해 주세요.','기존 기록을 확인해 주세요'),
 'IRQ':(device,'버튼을 준비하지 못했어요','보드 연결을 확인해 주세요.','연결 확인 후 다시 시작해 주세요'),
 'CANCEL':('측정 취소','이번 측정을 취소했어요','카드가 앞면 위치로 돌아갑니다.','앞면 대기 화면으로 돌아갑니다'),
}
enum='typedef enum {\n'+''.join('    NOTICE_'+k+',\n' for k in notices)+'} KoreanNotice;\n'
(src/'omr_notice.h').write_text('#ifndef OMR_NOTICE_H\n#define OMR_NOTICE_H\n'+enum+'void dashboard_notice(KoreanNotice notice, unsigned question);\n#endif\n')
labels={}; rows=[]; out=['/* Packed Korean TFT labels. Each row has 22 pixels of height. */']
for k,lines in notices.items():
    names=[]
    for s,size in zip(lines,(16,22,17,17)):
        if (s,size) not in labels:
            f=ImageFont.truetype('C:/Windows/Fonts/malgunbd.ttf',size)
            x0,y0,x1,y1=f.getbbox(s)
            assert x1-x0<=433 and y1-y0<=22,(s,x1-x0,y1-y0)
            w=x1-x0
            a=Image.new('1',(w,22)); ImageDraw.Draw(a).text((-x0,(22-y1+y0)//2-y0),s,font=f,fill=1)
            n='ko_'+str(len(labels));labels[(s,size)]=n
            out.extend(['/* '+s+' */','static const uint8_t '+n+'_bits[]={'+','.join(map(str,a.tobytes()))+'};','static const Label '+n+'={'+str(w)+','+n+'_bits};'])
        names.append('&'+labels[s,size])
    rows.append('    [NOTICE_'+k+']={'+','.join(names)+'},')
out+=['static const Label *const notices[][4]={']+rows+['};']
font=ImageFont.truetype('C:/Windows/Fonts/malgunbd.ttf',16)
suffix=Image.new('1',(18,22));ImageDraw.Draw(suffix).text((0,0),'번',font=font,fill=1)
out.append('static const uint8_t suffix_bits[]={'+','.join(map(str,suffix.tobytes()))+'};')
out.append('static const Label question_suffix={18,suffix_bits};')
(src/'omr_notice_labels.h').write_text('\n'.join(out)+'\n',encoding='utf-8')
