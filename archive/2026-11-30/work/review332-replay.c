#include "omr_grading.h"
#include "xil_cache.h"
#include <stdio.h>

int main(void)
{
    char *log=(char *)0xa00000;
    int used=0;
    OmrLayout layout={4200,1220};
    for (int i=0;i<6;++i) {
        const uint16_t *frame=(const uint16_t *)(0xb00000+i*0x40000);
        int answers[20],count=i==2?15:20;
        unsigned multiple=0;
        int ok=omr_front_marks(frame,&layout,count,answers,&multiple);
        used+=snprintf(log+used,1024-used,"%d %d %x",i,ok,multiple);
        for (int q=0;ok && q<count;++q) used+=snprintf(log+used,1024-used," %d",answers[q]);
        used+=snprintf(log+used,1024-used,"\n");
    }
    Xil_DCacheFlush();
    *(volatile unsigned *)0xa00400=0x4f4d5258U;
    Xil_DCacheFlush();
    for (;;) {}
}
