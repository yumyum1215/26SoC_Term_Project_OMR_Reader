#include "ff.h"
#include "omr_fpga_back.h"
#include "xil_cache.h"
#include <stdio.h>
#include <string.h>

int old_read(const uint16_t *, const OmrBox *, char *);
static FATFS fs;
char report[512];
volatile unsigned finished;
static uint16_t frame[OMR_WIDTH*OMR_HEIGHT];

int main(void)
{
    int loaded=-1;
    if (f_mount(&fs,"0:",1)==FR_OK) loaded=omr_fpga_model_load_sd();
    snprintf(report,sizeof report,"model=%d\n",loaded);
    if (!loaded) {
        const uint16_t *raw=(const uint16_t *)0x00800000;
        for (int row=0; row<OMR_HEIGHT; ++row)
            memcpy(frame+row*OMR_WIDTH, raw+(OMR_HEIGHT-1-row)*OMR_WIDTH, OMR_WIDTH*2);
        const OmrBox boxes[]={{62,89,216,111},{62,122,216,144},{62,155,216,177},
                              {275,89,365,111},{62,86,216,108}};
        for (unsigned i=0; i<sizeof boxes/sizeof boxes[0]; ++i) {
            char text[4];
            int old=old_read(frame,&boxes[i],text);
            int now=omr_fpga_read_answer(frame,&boxes[i],text);
            size_t n=strlen(report);
            snprintf(report+n,sizeof report-n,"region%u old=%d new=%d\n",i+1,old,now);
        }
    }
    Xil_DCacheFlush();
    finished=0x4f4d5258U;
    Xil_DCacheFlush();
    for (;;) {}
}
