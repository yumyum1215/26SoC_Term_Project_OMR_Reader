from pathlib import Path
path=next(Path('work/release33/source/app').rglob('main.c'))
s=path.read_text()
start=s.index('static void read_back_answers')
end=s.index('static int save_score',start)
s=s[:start]+'''static unsigned decode_back_frame(int model, const OmrBox *boxes, int *result)
{
    unsigned glare=0;
    if (model==1) omr_back(back,boxes,exam.back_count,result);
    for (unsigned i=0;i<exam.back_count;++i) {
        if (model==0) {
            char text[4];
            result[i]=omr_fpga_read_answer(back,&boxes[i],text);
        }
        if (result[i]==OMR_BLANK && clipped_percent(back,boxes[i])>=98) {
            glare |= 1U<<i;
            result[i]=OMR_REVIEW;
        }
    }
    return glare;
}

static void log_back_answers(void)
{
    unsigned subtotal=0,maximum=0;
    for (unsigned i=0;i<exam.back_count;++i) {
        unsigned index=exam.front_count+i;
        int value=answers[index];
        unsigned points=value==exam.key[index]?exam.points[index]:0;
        char line[96],text[16];
        if (value==OMR_REVIEW) strcpy(text,"REVIEW");
        else if (value==OMR_BLANK) strcpy(text,"BLANK");
        else snprintf(text,sizeof text,"%d",value);
        snprintf(line,sizeof line,"BACK Q%u READ=%s KEY=%d POINTS=%u/%u\\r\\n",
                 i+1,text,exam.key[index],points,exam.points[index]);
        serial(line);
        subtotal+=points;
        maximum+=exam.points[index];
    }
    char line[64];
    snprintf(line,sizeof line,"BACK SUBTOTAL %u/%u\\r\\n",subtotal,maximum);
    serial(line);
}

/* A published math form must identify itself on the back. Explicit SD
 * coordinates and the older test subject retain their configured boxes. */
static int scan_back(int model)
{
    static const OmrBox demo[5]={{62,87,211,110},{62,122,211,145},{62,157,211,180},
                                {264,87,413,110},{264,122,413,145}};
    const int standard=active_subject==2 && exam.back_count==5 &&
                       memcmp(exam.back_boxes,demo,sizeof demo)==0;
    BackReading readings[3];
    unsigned glare[3]={0};
    if (model<0) {
        notice(NOTICE_MODEL,"BACK MODEL ERROR","CHECK OMRCNN.BIN",0);
        return 0;
    }
    for (int i=0;i<3;++i) {
        if (i) {
            /* Wait for release of the previous frozen camera frame before
             * asking the camera to freeze the next completed frame. */
            if (!wait_video(STAT_HELD,0,450) || !capture_aligned(back)) {
                notice(NOTICE_CAP_BACK,"BACK RETAKE","ALIGN / PRESS 2",0);
                return 0;
            }
            video_write(video_command & CMD_READ);
        }
        OmrIdentity id;
        if (omr_subject(back,&subject_layout)==(int)active_subject ||
            omr_identity(back,&subject_layout,&id,NULL)) {
            notice(NOTICE_WRONG_SIDE,"FRONT IS VISIBLE","CHECK SERVO",0);
            serial("BACK RETAKE: FRONT SIDE VISIBLE\\r\\n");
            return 0;
        }
        if (!standard) {
            (void)decode_back_frame(model,exam.back_boxes,answers+exam.front_count);
            log_back_answers();
            return 1;
        }
        BackReading *r=&readings[i];
        r->layout=omr_locate_math_back(back,r->boxes);
        if (r->layout==BACK_UNKNOWN) {
            notice(NOTICE_BACK_LAYOUT,"BACK TABLE ERROR","REALIGN / BTN 2",0);
            serial("BACK RETAKE: UNRECOGNIZED LAYOUT\\r\\n");
            return 0;
        }
        glare[i]=decode_back_frame(model,r->boxes,r->answers);
        if (!i) continue;
        int issue=omr_back_consensus(readings,i+1,answers+exam.front_count);
        if (!issue) {
            serial(r->layout==BACK_STOCK ? "BACK LAYOUT: STOCK 4+1\\r\\n" : "BACK LAYOUT: PDF 3+2\\r\\n");
            serial(i==1 ? "BACK CONFIRMED: 2 FRAMES\\r\\n" : "BACK CONFIRMED: 3 FRAMES\\r\\n");
            log_back_answers();
            return 1;
        }
        if (i==2) {
            if (issue<0) notice(NOTICE_MOTION,"CARD MOVING","RETRY BUTTON 2",0);
            else {
                unsigned bit=1U<<(issue-1);
                unsigned bright=((glare[0]&glare[1])|(glare[0]&glare[2])|(glare[1]&glare[2]))&bit;
                notice(bright?NOTICE_BACK_LIGHT:NOTICE_BACK_OCR,"BACK UNCLEAR","RETRY BUTTON 2",exam.front_count+issue);
            }
            serial(issue<0 ? "BACK RETAKE: UNSTABLE TABLE\\r\\n" : "BACK RETAKE: DIGIT DISAGREEMENT\\r\\n");
        }
    }
    return 0;
}

'''+s[end:]
def replace(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)
replace('OMR six-subject v3.2.5 / GUIDE MASK / STOCK TABLE','OMR six-subject v3.3 / KOREAN TFT / BACK REGISTRATION')
for a,b in [
 ('screen("SAVE FAILED","CHECK SD CARD"); tft_view(4);','notice(NOTICE_SAVE,"SAVE FAILED","CHECK SD CARD",0);'),
 ('screen("IRQ INIT ERROR", "CHECK HARDWARE");','notice(NOTICE_IRQ,"IRQ INIT ERROR","CHECK HARDWARE",0);'),
 ('screen("SUMMARY FAILED", "CHECK SD DATA");','notice(NOTICE_SUMMARY,"SUMMARY FAILED","CHECK SD DATA",0);'),
 ('screen("CLEAR FAILED", "CHECK SD CARD");','notice(NOTICE_CLEAR,"CLEAR FAILED","CHECK SD CARD",0);'),
 ('screen("CARD TOO BRIGHT","REDUCE GLARE");','notice(NOTICE_BRIGHT,"CARD TOO BRIGHT","REDUCE GLARE",0);'),
 ('screen("SUBJECT CODE ERR", "USE 01-06 OR 10");','notice(NOTICE_SUBJECT,"SUBJECT CODE ERR","USE 01-06 OR 10",0);'),
 ('screen("CHECK ANSWER KEY", key_name);','notice(NOTICE_KEY,"CHECK ANSWER KEY",key_name,0);'),
 ('screen("FRONT MARK ERROR", "REALIGN AND TRY");','notice(NOTICE_FRONT_MARK,"FRONT MARK ERROR","REALIGN AND TRY",0);'),
 ('screen(id_diag.error == OMR_ID_NO_TIMING ? "TIMING BAR ERROR" : "STUDENT ID ERROR",\n                           id_error_hint(&id_diag));','''KoreanNotice field = id_diag.error==OMR_ID_NO_TIMING ? NOTICE_TIMING :
                                        id_diag.error==OMR_ID_GRADE ? NOTICE_GRADE :
                                        id_diag.error==OMR_ID_CLASS ? NOTICE_CLASS : NOTICE_NUMBER;
                    notice(field,id_diag.error==OMR_ID_NO_TIMING ? "TIMING BAR ERROR" : "STUDENT ID ERROR",
                           id_error_hint(&id_diag),0);'''),
 ('                if (camera_failed)\n                    screen("CAMERA NO FRAME", "CHECK CAMERA1");','''                if (camera_failed)
                    notice(NOTICE_CAMERA,"CAMERA NO FRAME","CHECK CAMERA1",0);'''),
 ('screen("SD / KEY ERROR", "CHECK KEY.TXT");','notice(NOTICE_SD,"SD / KEY ERROR","CHECK KEY.TXT",0);'),
 ('                old_ready = ready;','''                if (!camera_failed && sd_ready && (video_command >> VIDEO_VIEW_SHIFT)==6)
                    tft_view(0);
                old_ready = ready;'''),
 ('        if (state == FRONT_IDLE || state == BACK_ALIGN) {','''        if (state==BACK_RETRY && (passed(until) || (events & (BUTTON_BACK|BUTTON_CLEAR_CANCEL)))) {
            tft_view(0);
            state=BACK_ALIGN;
            old_ready=-1;
            until=after_ms(0);
        }
        if (state==BACK_RETRY) continue;
        if (state == FRONT_IDLE || state == BACK_ALIGN) {'''),
 ('                    until = after_ms(CAPTURE_DISPLAY_MS);\n                }','''                    until = after_ms(CAPTURE_DISPLAY_MS);
                } else {
                    notice(front_side?NOTICE_CAP_FRONT:NOTICE_CAP_BACK,"CAPTURE FAILED","REALIGN AND TRY",0);
                    state=front_side?ERROR:BACK_RETRY;
                    until=after_ms(RESULT_DISPLAY_MS);
                }'''),
 ('        if (state == ERROR && (video_command >> VIDEO_VIEW_SHIFT) != 4U)\n            tft_view(4);','')]:
    replace(a,b)
s=s.replace('screen("CANCELLED", "RETURNING FRONT");','notice(NOTICE_CANCEL,"CANCELLED","RETURNING FRONT",0);')
i=s.index('                OmrIdentity still_front;')
j=s.index('                finish_exam();',i)
s=s[:i]+'''                if (!scan_back(model_status)) {
                    state=BACK_RETRY;
                    until=after_ms(RESULT_DISPLAY_MS);
                    continue;
                }
'''+s[j:]
path.write_text(s)
