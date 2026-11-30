#include "ff.h"
#include "omr_score.h"
#include "xil_cache.h"
#include <stdio.h>
#include <string.h>
static FATFS card;
int main(void)
{
    char *log=(char *)0xa00000;
    int pos=0;
    OmrExam exam;
    OmrLayout layout={4200,1220};
    if (f_mount(&card,"0:",1)==FR_OK && omr_storage_load_subject(2,&exam) &&
        exam.front_count==15 && exam.back_count==5) {
        for (int j=0;j<3;++j) {
            int answers[20];
            memcpy(answers,(const void *)0xc00000,sizeof answers);
            const uint16_t *image=(const uint16_t *)(0xb00000+j*0x40000);
            unsigned multiple;
            if (!omr_front_marks(image,&layout,15,answers,&multiple)) continue;
            OmrScore score=omr_score_exam(&exam,answers,1);
            pos+=snprintf(log+pos,512-pos,"FRAME %d Q9=%d Q10=%d OBJ=%u WR=%u TOTAL=%u MULTI=%x REVIEW=%x WRONG=%x\n",
                         j,answers[8],answers[9],score.front,score.back,score.front+score.back,
                         multiple,(unsigned)score.review,(unsigned)score.wrong);
        }
    }
    Xil_DCacheFlush();
    *(volatile unsigned *)0xa00400=0x3434524fU;
    Xil_DCacheFlush();
    for (;;) {}
}
