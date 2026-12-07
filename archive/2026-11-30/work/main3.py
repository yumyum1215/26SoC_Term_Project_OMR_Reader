from subjects import src
p=src/'main.c';s=p.read_text()
s=s.replace('#include "omr_storage.h"','#include "omr_storage.h"\n#include "omr_display.h"').replace('static int answers[12];','static int answers[OMR_MAX_ANSWERS];')
s=s.replace('#define GRAPH_DISPLAY_MS 2000U','#define GRAPH_DISPLAY_MS 14000U')
a=s.index('static void graph_write');b=s.index('static u32 video_status',a)
s=s[:a]+'''static void display_dashboard(void)
{
    const u32 command=(video_command & CMD_READ) | (6U<<VIDEO_VIEW_SHIFT);
    for (unsigned i=0; i<sizeof dashboard_pixels; ++i)
        Xil_Out32(VIDEO,command | (1U<<27) | (i<<8) | dashboard_pixels[i]);
    video_write(command);
}
/* All three channels must be at the sensor ceiling to count as clipped. */
static unsigned clipped_percent(const uint16_t *frame, OmrBox box)
{
    unsigned clipped=0, count=0;
    for (int y=box.top; y<box.bottom; y+=2)
        for (int x=box.left; x<box.right; x+=2) {
            clipped+=frame[y*OMR_WIDTH+x]==0xffff;
            ++count;
        }
    return count ? (100*clipped)/count : 0;
}
'''+s[b:]
s=s.replace('    tft_view(1);','    dashboard_score(active_subject,&exam,answers,strcmp(stage,"TOTAL")==0,0);\n    display_dashboard();')
s=s.replace('char decoded[2][4]','char decoded[OMR_MAX_BACK][4]').replace('omr_back(back, exam.back_boxes, answers + OMR_QUESTIONS);','omr_back(back, exam.back_boxes, exam.back_count, answers + exam.front_count);')
s=s.replace('i < 2; ++i) {\n        const unsigned index = OMR_QUESTIONS + i;', 'i < exam.back_count; ++i) {\n        const unsigned index = exam.front_count + i;')
s=s.replace('        const int answer = answers[index];','''        if (answers[index]==OMR_BLANK && clipped_percent(back,exam.back_boxes[i])>=98) {
            serial("BACK GLARE: check lighting and rescan\\r\\n");
            answers[index]=OMR_REVIEW;
        }
        const int answer = answers[index];''')
s=s.replace('i < 12; ++i)', 'i < exam.front_count+exam.back_count; ++i)').replace('active_subject, *score, review, answers, front, back)', 'active_subject, *score, review, &exam, answers, front, exam.back_count ? back : NULL)')
a=s.index('int main(void)')
s=s[:a]+'''static void finish_exam(void)
{
    unsigned score;
    int saved=save_score(&score);
    if (saved==1) show_score(student_id,"TOTAL",score);
    else if (saved<0) {
        screen("REVIEW ANSWERS","CHECK MARKS");
        dashboard_score(active_subject,&exam,answers,1,1);
        display_dashboard();
        serial("REVIEW ANSWERS\\r\\n");
    } else {
        screen("SAVE FAILED","CHECK SD CARD"); tft_view(4);
        serial("SAVE FAILED\\r\\n");
    }
}

'''+s[a:]
s=s.replace('OMR 2026-11-30 ink-v2','OMR six-subject v3 / OV5640 AE target 40').replace('    OmrGraph graph = {0};\n','')
a=s.index('                    graph.student =');b=s.index('                    snprintf(count, sizeof count, "POINTS',a)
s=s[:a]+'''                    dashboard_summary(&totals);
                    display_dashboard();
                    for (unsigned i=0;i<6;++i) {
                        char line[72];
                        snprintf(line,sizeof line,"SUMMARY S%02u N=%u SUM=%u\\r\\n",i+1,
                                 totals.count[i],totals.sum[i]);
                        serial(line);
                    }
'''+s[b:]
s=s.replace('totals = (OmrSummary){0, 0};','totals = (OmrSummary){0};').replace('if (!candidate_id[0]) {','''unsigned clipped=clipped_percent(front,(OmrBox){60,62,415,213});
                char light_line[48];
                snprintf(light_line,sizeof light_line,"FRONT CLIPPED %u%%\\r\\n",clipped);
                serial(light_line);
                if ((!candidate_id[0] || !omr_subject_supported(subject)) && clipped>=85) {
                    screen("CARD TOO BRIGHT","REDUCE GLARE");
                    serial("RETAKE: CARD TOO BRIGHT\\r\\n");
                } else if (!candidate_id[0]) {''').replace('omr_front(front, &exam.layout, answers)','omr_front(front, &exam.layout, exam.front_count, answers)')
s=s.replace('i < OMR_QUESTIONS;', 'i < exam.front_count;')
s=s.replace('                    show_score(student_id, "FRONT", score);\n                    state = FRONT_RESULT;','''                    if (exam.back_count) {
                        show_score(student_id,"FRONT",score);
                        state=FRONT_RESULT;
                    } else {
                        finish_exam();
                        state=RESULT;
                    }''')
a=s.index('                unsigned score;',s.index('                read_back_answers(model_status);'))
b=s.index('                Xil_Out32(SERVO',a)
s=s[:a]+'                finish_exam();\n'+s[b:]
a=s.index('        } else if (state == SUMMARY && graph.student');b=s.index('        } else if (passed(until)) {',a)
s=s[:a]+s[b:]
p.write_text(s)
