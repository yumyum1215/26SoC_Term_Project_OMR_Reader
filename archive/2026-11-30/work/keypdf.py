from subjects import *
from reportlab.lib.pagesizes import A4
from reportlab.pdfgen import canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.colors import HexColor
import pypdfium2 as pdfium
for n,f in [('K','malgun'),('KB','malgunbd')]:pdfmetrics.registerFont(TTFont(n,'C:/Windows/Fonts/'+f+'.ttf'))
p=Path('outputs/OMR-six/시연용-정답표.pdf')
c=canvas.Canvas(str(p),pagesize=A4);W,H=A4
def text(x,y,s,size=12,bold=False,color='#213849'):
    c.setFillColor(HexColor(color));c.setFont('KB' if bold else 'K',size);c.drawString(x,H-y,s)
def rect(x,y,w,h,color):
    c.setFillColor(HexColor(color));c.rect(x,H-y-h,w,h,fill=1,stroke=0)
text(44,76,'6과목 시연용 정답표',25,True)
text(45,107,'각 묶음은 왼쪽부터 다섯 문항의 보기 번호입니다.',12)
rect(41,145,513,34,'#20384b')
for x,s in zip([51,184,278,371,465],['과목','1–5','6–10','11–15','16–20']): text(x,167,s,11,True,'#ffffff')
for i,row in enumerate(keys):
    y=180+i*51
    rect(41,y,513,50,'#f1f5f6' if i%2==0 else '#ffffff')
    text(51,y+30,'%02d  %s'%(i+1,names[i]),13,True)
    groups=row.split()
    for j,x in enumerate([184,278,371,465]):
        text(x,y+30,' '.join(groups[j]) if j<len(groups) else '주관식',11.5)
rect(41,524,513,98,'#e7f1f2')
text(56,551,'수학 주관식',14,True)
for j,z in enumerate(written):
    x=57+j*101
    text(x,578,f'{16+j}번',10);text(x,608,str(z),18,True)
text(43,674,'만점 100점',15,True)
text(43,705,'수학은 객관식 15문항 × 4점과 주관식 5문항 × 8점을 합산합니다.',11)
text(43,727,'다른 다섯 과목은 객관식 20문항 × 5점입니다.',11)
text(43,775,'기존 과목코드 10은 별도의 10+2 시험용 양식을 사용합니다.',10)
c.save()
pdfium.PdfDocument(str(p))[0].render(scale=.95).to_pil().save('work/forms/key-preview.png')
