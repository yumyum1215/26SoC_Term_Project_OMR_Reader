#include "omr_display.h"
#include <string.h>
#include <stdio.h>
typedef struct { int width; const uint8_t *bits; } Label;
#include "omr_labels.h"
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
void dashboard_score(unsigned subject,const OmrExam *exam,const int *answers,int final,int review)
{
    unsigned front=0,back=0,front_max=0,back_max=0,correct=0;
    for (unsigned i=0;i<exam->front_count+exam->back_count;++i) {
        if (i<exam->front_count) front_max+=exam->points[i];
        else back_max+=exam->points[i];
        if ((!final && i>=exam->front_count) || answers[i]!=exam->key[i]) continue;
        ++correct;
        if (i<exam->front_count) front+=exam->points[i];
        else back+=exam->points[i];
    }
    memset(dashboard_pixels,0,sizeof dashboard_pixels);
    unsigned accent=subject==10 ? 6 : subject+4;
    rect(16,16,6,28,accent);
    label(32,18,subject==10 ? &l_test : subjects[subject-1],3,1);
    label(330,18,review ? &l_pending : final ? &l_done : &l_wait,review ? 7 : 6,1);
    rect(16,57,448,123,1);
    label(32,64,final ? &l_total : &l_front,4,1);
    if (review) label(32,94,&l_pending,7,2);
    else {
        unsigned score=front+back,max=front_max+(final?back_max:0);
        int end=num(32,88,score,3,3);
        label(end+12,118,&l_slash,4,1);
        num(end+25,118,max,1,4);
        rect(32,157,410,7,2);
        if (max) rect(32,157,(int)(410*score/max),7,accent);
    }
    rect(16,191,218,64,1); rect(246,191,218,64,1);
    label(31,196,&l_objective,4,1); pair(31,224,front,front_max);
    label(261,196,back_max ? &l_written : &l_count,4,1);
    if (!final && back_max) label(261,224,&l_dash,4,1);
    else if (back_max) pair(261,224,back,back_max);
    else pair(261,224,correct,exam->front_count);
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
