from pathlib import Path
from reportlab.pdfgen import canvas
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.colors import HexColor
from PIL import Image,ImageDraw
import pypdfium2 as pdfium
import numpy as np
from subjects import names, keys, written, boxes

folder=Path('outputs/OMR-six/forms');folder.mkdir(exist_ok=True)
qa=Path('work/forms');qa.mkdir(exist_ok=True)
pdfmetrics.registerFont(TTFont('K','C:/Windows/Fonts/malgun.ttf'))
pdfmetrics.registerFont(TTFont('KB','C:/Windows/Fonts/malgunbd.ttf'))
W,H=A4
S=180*mm/420
left=(W-420*S)/2
top=(H+194*S)/2
paper='#ffffff';navy='#19314A';pale='#bdd3dc';blue='#315C78';gray='#5e7480'
ids=[76+11*(i+(i>=7)+(i>=12)+(i>=17)+(i>=22)) for i in range(27)]
def pos(x,y):return left+(x-30)*S,top-(y-38)*S
def fill(c,color):c.setFillColor(HexColor(color))
def box(c,x,y,w,h,color):
    a,b=pos(x,y+h);fill(c,color);c.rect(a,b,w*S,h*S,stroke=0,fill=1)
def text(c,x,y,s,size,color=navy,bold=False):
    a,b=pos(x,y);fill(c,color);c.setFont('KB' if bold else 'K',size*S);c.drawString(a,b,str(s))
def guide(c):
    for x,dx in [(30,-1),(450,1)]:
        for y,dy in [(38,-1),(232,1)]:
            a,b=pos(x,y); c.setStrokeColor(HexColor(gray));c.setLineWidth(.45)
            c.line(a+2*dx,b,a+10*dx,b);c.line(a,b-2*dy,a,b-10*dy)
def frame(c,i,back):
    fill(c,navy);c.setFont('KB',22);c.drawString(left,H-80,'수학 주관식 답안지' if back else names[i]+' 객관식 답안지')
    c.setFont('K',11);c.drawString(left,H-105,'과목 %02d   |   %s'%(i+1, '뒷면 · 16–20번' if back else ('앞면 · 1–15번' if i==1 else '앞면 · 1–20번')))
    guide(c)
    c.setFont('KB',11);c.drawString(left,top-194*S-48,'인쇄 및 촬영')
    c.setFont('K',10)
    for n,line in enumerate(['A4에서 실제 크기(100%)로 인쇄하고 네 모서리 재단선에 맞춰 카드를 오려 주세요.',
          ('수학은 앞·뒷면을 같은 방향으로 맞붙이거나 양면 인쇄해 한 장으로 사용하세요.' if i==1 else '이 과목은 앞면 한 장만 사용합니다. 1번 버튼을 누르면 채점이 끝납니다.'),
          ('숫자는 진하게, 각 칸 안에 분리해서 쓰세요. READY - PRESS 2에서 촬영하세요.' if back else '학년·반·번호와 각 문항의 답 한 곳을 진하게 채우세요. 과목코드는 인쇄돼 있습니다.'),
          '촬영 시 카드가 초록 가이드 안에 들어오도록 맞추고 반사광을 피해 주세요.']):
        c.drawString(left,top-194*S-69-18*n,line)
    if back:
        text(c,47,66,'수학   /   숫자 단답형',11,navy,True)
        for n,(x,y,r,b) in enumerate(boxes):
            text(c,x-18,y+15,16+n,7,blue,True)
            # Very pale rules do not become pen components.
            box(c,x-1,y-1,r-x+2,.65,'#e9f2f3');box(c,x-1,b,r-x+2,.65,'#e9f2f3')
        return
    for x in ids: box(c,x-1.5,47,3,7,'#151515')
    for n,t in enumerate(['학년','반','번호','코드']):
        text(c,[69,85,108,131][n],69,t,5.5,blue,True)
    for col,x in enumerate(ids[:7]):
        for n in range(10):
            if col==0 and n not in (1,2,3):continue
            y=50+round(11*(4.2+1.22*n))
            marked=(col==5 and n==0) or (col==6 and n==i+1)
            bubble(c,x,y,str(n),marked)
    for group in range(2):
        for j in range(5):text(c,ids[7+5*group+j]-1.9,83,str(j+1),5.5,blue)
        for row in range(10 if group==0 or i!=1 else 5):
            y=50+round(11*(4.2+1.22*row))
            text(c,ids[7+5*group]-10,y+1.7,str(row+1+10*group),4.4,blue)
            for j in range(5):bubble(c,ids[7+group*5+j],y,'',False)
    text(c,311,90,'과목 %02d'%(i+1),7,blue,True)
    text(c,309,119,names[i],17,navy,True)
    text(c,311,143,'객관식 '+('15문항' if i==1 else '20문항'),7,blue)
    text(c,311,161,'앞면 촬영 후 뒤집기' if i==1 else '앞면 촬영으로 완료',6.8,gray)
def bubble(c,x,y,num,marked):
    a,b=pos(x,y);c.setLineWidth(.45*S);c.setStrokeColor(HexColor(pale));fill(c,'#121212' if marked else paper)
    c.roundRect(a-2.2*S,b-3.4*S,4.4*S,6.8*S,1.5*S,fill=1,stroke=not marked)
    if num and not marked:text(c,x-1.4,y+1.5,num,4.2,'#a1bec9')
def camera(page):
    img=page.render(scale=3).to_pil().convert('RGB')
    a,b=pos(30,38);d,e=pos(450,232)
    crop=img.crop((round(3*a),round(3*(H-b)),round(3*d),round(3*(H-e))))
    out=Image.new('RGB',(480,272),(40,40,40))
    out.paste(crop.resize((420,194),Image.Resampling.LANCZOS),(30,38))
    return out
def raw(im,path):
    a=np.asarray(im,dtype='u2');v=((a[:,:,0]>>3)<<11)|((a[:,:,1]>>2)<<5)|(a[:,:,2]>>3)
    path.write_bytes(v.astype('<u2').tobytes())
def mark(draw,x,y):draw.rectangle((x-1,y-3,x+1,y+3),fill=(22,22,22))
previews=[]
for i in range(6):
    path=folder/f'{i+1:02}-{names[i]}.pdf'
    c=canvas.Canvas(str(path),pagesize=A4);c.setTitle(names[i]+' OMR 답안지')
    frame(c,i,False);c.showPage()
    if i==1:frame(c,i,True);c.showPage()
    c.save()
    doc=pdfium.PdfDocument(str(path))
    for idx in range(len(doc)):
        pic=camera(doc[idx]);previews.append(pic)
        if idx:continue
        d=ImageDraw.Draw(pic)
        for k,n in enumerate([1,0,2,0,3]):mark(d,ids[k],50+round(11*(4.2+1.22*n)))
        for q,ans in enumerate(keys[i].replace(' ','')):
            mark(d,ids[7+5*(q//10)+int(ans)-1],50+round(11*(4.2+1.22*(q%10))))
        raw(pic,qa/f'front{i+1}.bin')
    if i==1:doc[0].render(scale=1.15).to_pil().save(qa/'page.png')
m=Image.new('RGB',(2*360,4*204),'white')
for j,img in enumerate(previews):m.paste(img.resize((360,204)),(j%2*360,j//2*204))
m.save(qa/'all.png')
