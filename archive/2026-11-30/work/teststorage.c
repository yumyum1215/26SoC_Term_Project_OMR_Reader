#include "omr_storage.h"
#include "omr_display.h"
#include "ff.h"
#include "diskio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define SECTORS 32768U
static unsigned char disk[SECTORS][512];
DSTATUS disk_initialize(BYTE p){return p?1:0;}
DSTATUS disk_status(BYTE p){return p?1:0;}
DRESULT disk_ioctl(BYTE p,BYTE op,void *buf){
    if(p) return RES_PARERR;
    if(op==GET_SECTOR_COUNT) *(DWORD*)buf=SECTORS;
    if(op==GET_SECTOR_SIZE) *(WORD*)buf=512;
    if(op==GET_BLOCK_SIZE) *(DWORD*)buf=1;
    return RES_OK;
}
DRESULT disk_read(BYTE p,BYTE *out,DWORD at,UINT n){if(p||at>=SECTORS||n>SECTORS-at)return RES_PARERR;memcpy(out,disk[at],n*512);return RES_OK;}
DRESULT disk_write(BYTE p,const BYTE *in,DWORD at,UINT n){if(p||at>=SECTORS||n>SECTORS-at)return RES_PARERR;memcpy(disk[at],in,n*512);return RES_OK;}
DWORD get_fattime(void){return 0x58410000;}
static uint16_t image[OMR_WIDTH*OMR_HEIGHT];
static void write_text(const char *path,const char *text){FIL f;UINT n;assert(f_open(&f,path,FA_CREATE_ALWAYS|FA_WRITE)==FR_OK);assert(f_write(&f,text,strlen(text),&n)==FR_OK);assert(f_close(&f)==FR_OK);}
static void write_image(const char *path) { FILE *f=fopen(path,"wb");assert(f);assert(fwrite(dashboard_pixels,1,sizeof dashboard_pixels,f)==sizeof dashboard_pixels); fclose(f); }
int main(void){
    BYTE work[4096];FATFS fs;OmrLayout layout;OmrSummary totals;FILINFO info;
    assert(f_mkfs("0:",FM_FAT|FM_SFD,0,work,sizeof work)==FR_OK);
    assert(f_mount(&fs,"0:",1)==FR_OK);write_text("0:/KEY.TXT","4200 1220");
    assert(omr_storage_open(&layout,&totals));assert(!totals.complete);
    OmrIdentity student={1,2,3}; OmrExam exam;
    for(unsigned s=1;s<=6;++s){
        assert(omr_storage_load_subject(s,&exam));
        assert(exam.front_count==(s==2?15U:20U));assert(exam.back_count==(s==2?5U:0U));
        assert(omr_storage_save("G1C02N03","","TEST",&student,s,100,0,&exam,exam.key,image,s==2?image:NULL));
        if(s==2){dashboard_score(s,&exam,exam.key,1,0);write_image("work/forms/score.bin");}
    }
    assert(f_stat("0:/DATA/S01/G1C02N03/BACK.BMP",&info)==FR_NO_FILE);
    assert(f_stat("0:/DATA/S02/G1C02N03/BACK.BMP",&info)==FR_OK);
    assert(omr_storage_load_subject(1,&exam));
    assert(omr_storage_save("G1C02N03","","TEST",&student,1,75,0,&exam,exam.key,image,NULL));
    assert(omr_storage_save("G1C02N04","","TEST",&student,1,0,0,&exam,exam.key,image,NULL));
    assert(omr_storage_save("G1C02N05","","TEST",&student,1,0,1,&exam,exam.key,image,NULL));
    assert(omr_storage_summary(&totals));assert(totals.graded==2 && totals.complete==7 && totals.review==1);
    assert(totals.sum[0]==75 && totals.count[0]==2);
    dashboard_summary(&totals);write_image("work/forms/summary.bin");
    puts("PASS: 6 profiles, front-only and duplex save, replacement, zero, review, per-subject totals, dashboards");
    return 0;
}
