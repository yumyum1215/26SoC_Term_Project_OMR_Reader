#include "omr_fpga_back.h"
#include "ff.h"
#include "omr_back_layout.h"
#include "xil_cache.h"
#include <stdio.h>
#include <string.h>

static FATFS card;
int main(void)
{
    char *log=(char *)0xa00000;
    volatile unsigned *done=(unsigned *)0xa00400;
    OmrLayout layout={4200,1220};
    OmrIdentity id;
    int marks[15];
    const uint16_t *front=(const uint16_t *)0x800000;
    int valid=omr_identity(front,&layout,&id,NULL);
    int sub=omr_subject(front,&layout);
    int has_marks=omr_front(front,&layout,15,marks);
    int pos=snprintf(log,1024,"ID %d NUMBER %u SUBJECT %d FRONT ",valid,valid?id.student_number:0,sub);
    for (int i=0;has_marks && i<15;++i)pos+=snprintf(log+pos,1024-pos,"%d",marks[i]);
    int loaded=f_mount(&card,"0:",1)==FR_OK ? omr_fpga_model_load_sd() : -1;
    pos+=snprintf(log+pos,1024-pos,"\nMODEL %d\n",loaded);
    BackReading input[3];
    for(int j=0;!loaded && j<5;j++){
        const uint16_t *back=(const uint16_t *)(0xb00000+j*0x40000);
        OmrBox boxes[5];
        const int found=omr_locate_math_back(back,boxes);
        if (j>=3) {input[j-3].layout=found;memcpy(input[j-3].boxes,boxes,sizeof boxes);}
        pos+=snprintf(log+pos,1024-pos,"BACK %d LAYOUT %d ANSWERS",j+1,found);
        for(int i=0;found && i<5;i++) {
            char text[4];
            int value=omr_fpga_read_answer(back,&boxes[i],text);
            if(j>=3)input[j-3].answers[i]=value;
            pos+=snprintf(log+pos,1024-pos," %d",value);
        }
        log[pos++]='\n'; log[pos]=0;
    }
    if (!loaded) {int out[5]; int confirmed=omr_back_consensus(input,2,out);
    pos+=snprintf(log+pos,1024-pos,"CONSENSUS %d",confirmed);
    if (!confirmed) for(int i=0;i<5;++i)pos+=snprintf(log+pos,1024-pos," %d",out[i]);}
    Xil_DCacheFlush();
    *done=0x4f4d5258U;
    Xil_DCacheFlush();
    for (;;) {}
}
