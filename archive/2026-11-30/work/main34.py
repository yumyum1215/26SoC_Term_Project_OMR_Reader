from pathlib import Path
root=Path("work/release34")
p=next((root/"source/app").rglob("main.c"))
t=p.read_text(encoding="utf-8")
def sub(before,after,count=1):
    global t
    assert t.count(before)==count,(before,t.count(before))
    t=t.replace(before,after)
sub("#define VIDEO_GRAPH_VIEW 5U\n#define GRAPH_DISPLAY_MS 14000U",
    "#define CMD_TIMER (1U << 28)\n#define TIMER_DIGIT_SHIFT 20U\n#define SUMMARY_DISPLAY_MS 10000U")
t=t[:t.index("static u32 bcd4(")]+t[t.index("static void video_write("):]
ix=t.index("static void tft_view(")
t=t[:ix]+'''/* The very same deadline drives the transition and the visible seconds.
 * Idle and servo settling have no screen expiry. Never change the frame/read bits. */
static void update_countdown(State state, XTime until)
{
    unsigned seconds=0;
    if (state!=FRONT_IDLE && state!=BACK_ALIGN) {
        XTime now;
        XTime_GetTime(&now);
        if (now<until)
            seconds=1U+(unsigned)((until-now-1)/COUNTS_PER_SECOND);
    }
    const u32 fields=CMD_TIMER | (15U<<TIMER_DIGIT_SHIFT);
    const u32 timer=seconds ? CMD_TIMER | (seconds<<TIMER_DIGIT_SHIFT) : 0U;
    if ((video_command & fields)!=timer)
        video_write((video_command & ~fields) | timer);
}

'''+t[ix:]
sub('                    summary_digits();\n                    serial("Total saved.', '                    serial("Total saved.')
start=t.index("static void show_score(")
end=t.index("static unsigned decode_back_frame",start)
t=t[:start]+'''static void log_questions(const char *label,uint32_t mask)
{
    serial(label);
    if (!mask) serial(" NONE");
    for (unsigned i=0;i<OMR_MAX_ANSWERS;++i) {
        if (mask & (1U<<i)) {
            char number[8];
            snprintf(number,sizeof number," %u",i+1);
            serial(number);
        }
    }
    serial("\\r\\n");
}

static void show_score(const OmrScore *score,int final)
{
    char line[64];
    const int pending=exam.back_count && !final;
    snprintf(line,sizeof line,"%s %u",final ? "TOTAL" : "FRONT",score->front+score->back);
    if (score->review) screen("REVIEW ANSWERS","CHECK MARKS");
    else screen(student_id,line);
    serial(line);
    serial("\\r\\n");
    Xil_Out32(FND,omr_score_digits(score,pending));
    snprintf(line,sizeof line,"SCORE OBJECTIVE %u WRITTEN %u%s\\r\\n",
             score->front,score->back,pending ? " (pending)" : "");
    serial(line);
    log_questions("WRONG QUESTIONS",score->wrong);
    if (score->review) log_questions("REVIEW QUESTIONS",score->review);
    dashboard_score(active_subject,score,final,exam.back_count!=0);
    display_dashboard();
}

'''+t[end:]
start=t.index("static int save_score(")
end=t.index("    rtc_timestamp(stamp);",start)
t=t[:start]+'''static int save_score(const OmrScore *score)
{
    char stamp[32];
'''+t[end:]
sub("active_subject, *score, review, &exam","active_subject, score->front+score->back, score->review!=0, &exam")
start=t.index("    return review ? -1 : 1;")
end=t.index('        notice(NOTICE_SAVE',start)
t=t[:start]+'''    return 1;
}

static void finish_exam(void)
{
    const OmrScore score=omr_score_exam(&exam,answers,1);
    if (save_score(&score)) show_score(&score,1);
    else {
'''+t[end:]
sub('    video_write(0);\n    summary_digits();','    video_write(0);\n    Xil_Out32(FND,0xffffffffU);')
sub('v3.3.2 / REGISTERED ANSWER GROUPS','v3.4.0 / SPLIT SCORES AND TFT COUNTDOWN')
sub('        uart_input(state == FRONT_IDLE);','        update_countdown(state,until);\n        uart_input(state == FRONT_IDLE);')
sub('(video_command >> VIDEO_VIEW_SHIFT)==6','((video_command >> VIDEO_VIEW_SHIFT)&7U)==6')
sub('                    snprintf(count, sizeof count, "COUNT %u", totals.graded);',
    '                    if (expected_count) snprintf(count,sizeof count,"COUNT %u/%u",totals.graded,expected_count);\n                    else snprintf(count,sizeof count,"COUNT %u",totals.graded);')
sub('                    summary_digits();\n                    dashboard_summary','                    dashboard_summary')
sub('GRAPH_DISPLAY_MS','SUMMARY_DISPLAY_MS')
sub('                    summary_digits();\n                    tft_view(3);','                    Xil_Out32(FND,0xffffffffU);\n                    dashboard_cleared();\n                    display_dashboard();')
sub('                notice(NOTICE_CANCEL','                Xil_Out32(FND,0xffffffffU);\n                notice(NOTICE_CANCEL',2)
sub('                if (capture_aligned(front_side ? front : back)) {','                if (capture_aligned(front_side ? front : back)) {\n                    if (front_side) Xil_Out32(FND,0xffffffffU);')
start=t.index('                    unsigned score = 0;')
end=t.index('                        state=FRONT_RESULT;',start)
t=t[:start]+'''                    if (exam.back_count) {
                        const OmrScore score=omr_score_exam(&exam,answers,0);
                        show_score(&score,0);
'''+t[end:]
sub('                summary_digits();\n','')
sub('            summary_digits();\n','')
p.write_text(t,encoding="utf-8")
for n in ("build","upload"):
    src=Path("work")/(n+"332.ps1")
    (Path("work")/(n+"34.ps1")).write_text(src.read_text(encoding="utf-8-sig").replace("release332","release34").replace("v332-","v34-"),encoding="utf-8")
