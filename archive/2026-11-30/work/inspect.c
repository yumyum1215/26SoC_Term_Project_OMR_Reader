#include "ff.h"
#include "xil_cache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FATFS fs;
unsigned char bmp[480*272*2+68];
char details[1024];
volatile unsigned finished, bmp_size;
static unsigned rank, timestamp;

static int load(const char *path, void *data, unsigned limit)
{
    FIL f;
    UINT n = 0;
    if (f_open(&f, path, FA_READ) != FR_OK) return 0;
    FRESULT rc = f_read(&f, data, limit, &n);
    f_close(&f);
    return rc == FR_OK ? (int)n : 0;
}

static void scan(const char *root, unsigned subject)
{
    DIR d;
    FILINFO item, info;
    if (f_opendir(&d,root) != FR_OK) return;
    while (f_readdir(&d,&item)==FR_OK && item.fname[0]) {
        if (!(item.fattrib & AM_DIR) || item.fname[0]!='G') continue;
        char path[96], row[512]={0}, key[320]={0};
        snprintf(path,sizeof path,"%s/%s/RESULT.TXT",root,item.fname);
        if (!load(path,row,sizeof row-1) || f_stat(path,&info)!=FR_OK) continue;
        unsigned date=((unsigned)info.fdate<<16)|info.ftime;
        char *answers=strstr(row,"ANSWER=");
        if (answers) answers[strcspn(answers,"\r\n")]=0;
        unsigned score=(unsigned)strtoul(row,NULL,10);
        unsigned priority=1+(subject==10)+2*(score==40);
        if (priority<rank || (priority==rank && date<timestamp)) continue;
        snprintf(path,sizeof path,"%s/%s/BACK.BMP",root,item.fname);
        if (f_stat(path,&info)!=FR_OK || info.fsize>sizeof bmp) continue;
        int n=load(path,bmp,sizeof bmp);
        if (!n || (unsigned)n!=info.fsize) continue;
        bmp_size=(unsigned)n;
        snprintf(path,sizeof path,"0:/KEY%02u.TXT",subject);
        load(path,key,sizeof key-1);
        snprintf(details,sizeof details,"SUBJECT=%u SCORE=%u %s\nKEY FILE\n%s",subject,score,answers?answers:"",key);
        rank=priority;
        timestamp=date;
    }
    f_closedir(&d);
}

int main(void)
{
    strcpy(details,"No matching saved BACK.BMP and RESULT.TXT");
    if (f_mount(&fs,"0:",1)==FR_OK) {
        for (unsigned i=1;i<=10;i++) {
            char root[32];
            snprintf(root,sizeof root,"0:/DATA/S%02u",i);
            scan(root,i);
        }
        scan("0:/DATA",0);
    } else strcpy(details,"SD mount failed");
    Xil_DCacheFlush();
    finished=0x4f4d5258U;
    Xil_DCacheFlush();
    for (;;) {}
}
