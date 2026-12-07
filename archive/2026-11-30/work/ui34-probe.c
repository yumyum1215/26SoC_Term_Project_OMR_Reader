#define main omr_normal_boot
#include "main.c"
#undef main

/* Bench fixture. Only RAM, TFT, text LCD, UART and FND are touched. */
int main(void)
{
    XUartPs_Config *cfg=XUartPs_LookupConfig(XPAR_PS7_UART_1_DEVICE_ID);
    if (!cfg || XUartPs_CfgInitialize(&uart,cfg,cfg->BaseAddress)!=XST_SUCCESS ||
        XUartPs_SetBaudRate(&uart,115200)!=XST_SUCCESS) return 1;
    active_subject=2;
    strcpy(student_id,"TFT TEST");
    exam.front_count=15;
    exam.back_count=5;
    for (unsigned i=0;i<20;++i) {
        exam.points[i]=i<15 ? 4 : 8;
        answers[i]=exam.key[i]=i<15 ? 1 : 17;
    }
    answers[2]=4;
    answers[16]=24;
    answers[18]=OMR_BLANK;
    volatile uint32_t *report=(volatile uint32_t *)0xa00400;
    for (int final=0;final<=1;++final) {
        const OmrScore score=omr_score_exam(&exam,answers,final);
        show_score(&score,final);
        report[1+final]=omr_score_digits(&score,!final);
        report[3+final]=score.wrong;
        // If the hardware supports output readback, capture that independently.
        report[5+final]=Xil_In32(FND);
        XTime until=after_ms(1200);
        while (!passed(until)) update_countdown(RESULT,until);
    }
    report[0]=0x34304450;
    Xil_DCacheFlushRange((INTPTR)report,7*sizeof *report);
    while (1) {}
}
