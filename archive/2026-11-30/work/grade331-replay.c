#include "omr_grading.h"
#include "xil_cache.h"
#include <stdio.h>

int main(void)
{
    char *report=(char *)0xa00000;
    volatile unsigned *done=(unsigned *)0xa00400;
    OmrLayout layout={4200,1220};
    int used=0;
    for (int i=0;i<5;++i) {
        const uint16_t *frame=(const uint16_t *)(0xb00000+i*0x40000);
        OmrIdentity id;
        OmrIdDiag diag;
        int ok=omr_identity(frame,&layout,&id,&diag);
        used+=snprintf(report+used,1024-used,"SAMPLE %d OK %d GRADE %d INK %d %d %d\n",
                       i,ok,diag.value[0],diag.ink[0][1],diag.ink[0][2],diag.ink[0][3]);
    }
    Xil_DCacheFlush();
    *done=0x4f4d5258U;
    Xil_DCacheFlush();
    for (;;) {}
}
