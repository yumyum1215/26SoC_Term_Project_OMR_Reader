#include "omr_display.h"
#include <string.h>
#include <stdio.h>
typedef struct { int width; const uint8_t *bits; } Label;
#include "omr_labels.h"
#include "omr_notice.h"
#include "omr_notice_labels.h"
unsigned char dashboard_pixels[480*272/2];
static const Label *const subjects[]={&l_korean,&l_math,&l_english,&l_history,&l_social,&l_science};
static const Label *const digits[]={&l_0,&l_1,&l_2,&l_3,&l_4,&l_5,&l_6,&l_7,&l_8,&l_9};
static void pixel(int x,int y,unsigned color)
{
    if ((unsigned)x>=480 || (unsigned)y>=272) return;
    unsigned char *p=&dashboard_pixels[y*240+x/2];
    *p=x%2 ? (*p&0xf0)|color : (*p&15)|(color<<4);
}
static void rect(int x,int y,int w,int h,unsigned color)
{
    for (int j=0;j<h;++j)
        for (int i=0;i<w;++i) pixel(x+i,y+j,color);
}
static int label(int x,int y,const Label *l,unsigned color,int scale)
{
    for (int j=0;j<22;++j)
        for (int i=0;i<l->width;++i)
            if (l->bits[j*((l->width+7)/8)+i/8] & (128>>(i%8)))
                rect(x+i*scale,y+j*scale,scale,scale,color);
    return x+(l->width+1)*scale;
}
static int num(int x,int y,unsigned n,int scale,unsigned color)
{
    char text[12];
    snprintf(text,sizeof text,"%u",n);
    for (const char *p=text;*p;++p) x=label(x,y,digits[*p-'0'],color,scale);
    return x;
}
static void pair(int x,int y,unsigned n,unsigned max)
{
    x=num(x,y,n,1,3);
    x=label(x+3,y,&l_slash,4,1);
    num(x+3,y,max,1,4);
}

void dashboard_notice(KoreanNotice notice, unsigned question)
{
    const Label *const *lines=notices[notice];
    memset(dashboard_pixels,0,sizeof dashboard_pixels);
    rect(16,18,5,24,7);
    label(32,19,lines[0],7,1);
    rect(16,58,448,126,1);
    label(30,77,lines[1],3,1);
    label(30,129,lines[2],4,1);
    rect(16,199,448,54,2);
    label(30,215,lines[3],3,1);
    if (question) {
        int end=num(371,19,question,1,7);
        label(end,19,&question_suffix,7,1);
    }
}
/* Show up to ten printed question numbers per row.  With twenty questions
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
    label(254,96,has_back ? &l_written : &l_count,4,1);
    if (!has_back) pair(321,96,score->correct,score->front_count);
    else if (!final) label(321,96,&l_dash,4,1);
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
void dashboard_summary(const OmrSummary *s)
{
    memset(dashboard_pixels,0,sizeof dashboard_pixels);
    label(16,7,&l_avg,3,1);
    const Label *head[]={&l_students,&l_done,&l_review};
    const unsigned values[]={s->graded,s->complete,s->review};
    for (int i=0;i<3;++i) {
        int x=16+151*i; rect(x,37,145,48,1);
        label(x+8,38,head[i],4,1); num(x+8,59,values[i],1,i==2?7:3);
    }
    rect(16,94,448,161,1);
    for (int i=0;i<6;++i) {
        int x=22+73*i;
        unsigned n=s->count[i], avg=n ? (s->sum[i]+n/2)/n : 0;
        int h=avg>100 ? 63 : (int)(avg*63/100);
        if (n) num(x+13,100,avg,1,3);
        else label(x+13,100,&l_dash,4,1);
        rect(x+11,122,29,63,2);
        if (h) rect(x+11,185-h,29,h,(unsigned)i+5);
        label(x+2,189,subjects[i],3,1);
        int end=num(x+2,220,n,1,4); label(end,220,&l_unit,4,1);
    }
}
