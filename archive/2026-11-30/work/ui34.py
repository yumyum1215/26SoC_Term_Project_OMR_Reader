from pathlib import Path
from PIL import Image, ImageFont, ImageDraw

root = Path("work/release34")
src = next((root/"source/app").rglob("omr_display.c")).parent
labels = []
for name, caption in {"wrong_items":"틀린 문항","none":"없음","confirmed":"확정 점수","cleared":"채점 기록을 지웠어요"}.items():
    font = ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf",16)
    width = int(font.getlength(caption)+1)
    im = Image.new("1",(width,22))
    ImageDraw.Draw(im).text((0,0),caption,font=font,fill=1)
    labels.append("/* "+caption+" */\nstatic const uint8_t bits_"+name+"[]={"+",".join(map(str,im.tobytes()))+"};")
    labels.append(f"static const Label l_{name}={{{width},bits_{name}}};")
p=src/"omr_labels.h"
p.write_text(p.read_text(encoding="utf-8")+"\n"+"\n".join(labels)+"\n",encoding="utf-8")

p=src/"omr_display.c"
t=p.read_text(encoding="utf-8").replace("num(404,19,question","num(371,19,question")
start=t.index("void dashboard_score(")
end=t.index("void dashboard_summary", start)
t=t[:start]+'''/* Show up to ten printed question numbers per row.  With twenty questions
 * the two categories together occupy at most three rows, including empties. */
static int question_rows(int y, const Label *title, uint32_t mask, unsigned color)
{
    label(28,y,title,4,1);
    if (!mask) label(124,y,&l_none,4,1);
    unsigned count=0;
    for (unsigned q=0;q<OMR_MAX_ANSWERS;++q) {
        if (!(mask & (1U<<q))) continue;
        int x=124+33*(count%10);
        if (count && count%10==0) y+=27;
        rect(x,y,29,23,2);
        num(x+(q<9 ? 10 : 4),y,q+1,1,color);
        ++count;
    }
    return y+31;
}

void dashboard_score(unsigned subject,const OmrScore *score,int final,int has_back)
{
    memset(dashboard_pixels,0,sizeof dashboard_pixels);
    unsigned accent=subject==OMR_TEST_SUBJECT ? 6 : subject+4;
    const Label *status=score->review ? &l_pending : final ? &l_done : &l_wait;
    rect(16,10,5,26,accent);
    label(31,11,subject==OMR_TEST_SUBJECT ? &l_test : subjects[subject-1],3,1);
    label(424-status->width,11,status,score->review ? 7 : 6,1);

    rect(16,47,448,91,1);
    label(28,52,score->review ? &l_confirmed : final ? &l_total : &l_front,4,1);
    int end=num(28,77,score->front+score->back,2,3);
    end=label(end+6,96,&l_slash,4,1);
    num(end+2,96,score->front_max+(final ? score->back_max : 0),1,4);
    rect(239,59,2,65,2);
    label(254,62,&l_objective,4,1);
    pair(321,62,score->front,score->front_max);
    label(254,96,&l_written,4,1);
    if (!has_back || !final) label(321,96,&l_dash,4,1);
    else pair(321,96,score->back,score->back_max);

    rect(16,146,448,111,1);
    int y=question_rows(157,&l_wrong_items,score->wrong,10);
    question_rows(y,&review_items,score->review,7);
}

void dashboard_cleared(void)
{
    memset(dashboard_pixels,0,sizeof dashboard_pixels);
    rect(16,78,448,116,1);
    rect(28,110,4,48,6);
    label(48,116,&l_cleared,3,1);
}
'''+t[end:]
p.write_text(t,encoding="utf-8")
