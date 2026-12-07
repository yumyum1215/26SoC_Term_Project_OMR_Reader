from subjects import src,names
from PIL import Image, ImageFont, ImageDraw
labels=dict(zip(('korean','math','english','history','social','science'),names))
labels.update(test='테스트',avg='전체 과목별 평균',front='객관식 중간 점수',total='최종 점수',done='채점 완료',review='재확인',students='채점 학생',objective='객관식',written='주관식',count='정답 수',wait='다음   뒷면 촬영',unit='명',outof='점 만점',record='응시 건수',pending='판독 재확인')
labels.update({str(i):str(i) for i in range(10)},slash='/',dash='-',dot='.',pct='%')
out=['/* Rasterized UI labels. Each bitmap stores one bit per pixel. */']
for name,string in labels.items():
    font=ImageFont.truetype('C:/Windows/Fonts/malgunbd.ttf',16)
    size=int(font.getlength(string)+1)
    im=Image.new('1',(size,22))
    ImageDraw.Draw(im).text((0,0),string,font=font,fill=1,stroke_width=0)
    data=im.tobytes()
    out+=['static const uint8_t bits_'+name+'[]={'+','.join(map(str,data))+'};',f'static const Label l_{name}={{{size},bits_{name}}};']
(src/'omr_labels.h').write_text('\n'.join(out)+'\n')
