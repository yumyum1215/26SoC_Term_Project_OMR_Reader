#include "omr_back_layout.h"
#include "omr_fpga_back.h"
#include "omr_score.h"
#include "ff.h"
#include "xil_cache.h"
#include <stdio.h>

static FATFS card;
int main(void)
{
    char *log=(char *)0xa00000;
    BackReading session[2]={0};
    OmrExam exam={0};
    int loaded=f_mount(&card,"0:",1)==FR_OK && omr_fpga_model_load_sd()==0 && omr_storage_load_subject(2,&exam);
    int used=snprintf(log,1024,"MODEL AND MATH KEY %d\n",loaded);
    for (int j=0;loaded && j<3;++j) {
        const uint16_t *frame=(const uint16_t *)(0xb00000+j*0x40000);
        BackReading observation={0};
        observation.layout=omr_locate_math_back(frame,observation.boxes);
        used+=snprintf(log+used,1024-used,"FRAME %d FORM %d:",j,observation.layout);
        for (int q=0;observation.layout && q<5;++q) {
            char digits[4];
            observation.answers[q]=omr_fpga_read_answer(frame,&observation.boxes[q],digits);
            used+=snprintf(log+used,1024-used," %d",observation.answers[q]);
        }
        used+=snprintf(log+used,1024-used,"\n");
        if (j<2) session[j]=observation;
    }
    int all[OMR_MAX_ANSWERS]={0};
    if (loaded && exam.front_count==15 && exam.back_count==5) {
        int unresolved=omr_back_consensus(session,2,all+15);
        OmrScore score=omr_score_exam(&exam,all,1);
        used+=snprintf(log+used,1024-used,"CONSENSUS %d WRITTEN %u/%u\n",unresolved,score.back,score.back_max);
    }
    Xil_DCacheFlush();
    *(volatile unsigned *)0xa00400=0x34334f4bU;
    Xil_DCacheFlush();
    for (;;) {}
}
