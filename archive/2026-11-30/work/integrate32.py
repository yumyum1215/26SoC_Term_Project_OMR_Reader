from pathlib import Path
root=next(Path('work/v32/source/app').rglob('main.c')).parent
def segment(text, start, end):
    return text[text.index(start):text.index(end,text.index(start))]
def replace_segment(text,start,end,new):
    return text.replace(segment(text,start,end),new,1)
def integrate(name,start,end):
    path=root/name
    p=path.read_text()
    latest=Path('work/hhead-'+name).read_text()
    path.write_text(replace_segment(p,start,end,segment(latest,start,end)))
integrate('omr_grading.c','static int metadata_digit','int omr_front(')
p=root/'omr_grading.c'
s=p.read_text().replace('#include <limits.h>','#include <limits.h>\n#include <stddef.h>')
s=s.replace('    static const int last_row[5] = {3, 2, 9, 7, 9};','''    /* Older 40-question stock has a wide left panel; the six new PDF
     * forms start the timing row about four pitches from the paper edge.
     * Sample six pitches left to distinguish the two printed ID layouts. */
    const int probe_x = bars[0].x - (6*pitch + 500)/1000;
    const int probe_y = bars[0].y + (pitch+500)/1000;
    int paper_votes = 0;
    if (probe_x >= 27 && probe_x <= 452)
        for (int dx=-2; dx<=2; ++dx)
            for (int dy=-2; dy<=2; ++dy)
                paper_votes += paper(frame,probe_x+dx,probe_y+dy);
    const int wide_left_panel = paper_votes >= 13;
    const int last_row[5] = {3, wide_left_panel ? 2 : 9, 9, wide_left_panel ? 7 : 9, 9};''')
p.write_text(s)
p=root/'omr_grading.h'
s=p.read_text()
a=Path('work/hhead-omr_grading.h').read_text()
s=replace_segment(s,'int omr_identity(','int omr_subject(',segment(a,'/* Why the identity','int omr_subject('))
p.write_text(s)
p=root/'main.c';s=p.read_text()
a=Path('work/hhead-main.c').read_text()
s=s.replace('static void show_score(',segment(a,'static const char *id_error_hint','static void show_score(')+'static void show_score(',1)
s=s.replace('                if (omr_identity(front, &subject_layout, &identity))','                OmrIdDiag id_diag;\n                if (omr_identity(front, &subject_layout, &identity, &id_diag))')
s=s.replace('                    screen("STUDENT ID ERROR", "CHECK CARD MARKS");','''                    report_identity(&id_diag);
                    screen(id_diag.error == OMR_ID_NO_TIMING ? "TIMING BAR ERROR" : "STUDENT ID ERROR",
                           id_error_hint(&id_diag));''')
s=s.replace('OMR six-subject v3.1 / OV5640 AE target 40','OMR six-subject v3.2 / GUIDE MASK / PWM MONITOR')
s=s.replace('    int camera_reported=0;', '''    int camera_reported=0;
    unsigned last_pwm_us=~0U;''')
s=s.replace('        if (!camera_reported && (status & STAT_CAMERA)) {','''        const unsigned pwm_us=(status >> 21)*2U;
        if (pwm_us != last_pwm_us) {
            char pulse[48];
            snprintf(pulse,sizeof pulse,"SERVO PWM OUTPUT %u us\\r\\n",pwm_us);
            serial(pulse);
            last_pwm_us=pwm_us;
        }
        if (!camera_reported && (status & STAT_CAMERA)) {''')
s=s.replace('                Xil_Out32(SERVO, BACK_PULSE_US);','                serial("SERVO REQUEST BACK 2400 us\\r\\n");\n                Xil_Out32(SERVO, BACK_PULSE_US);')
s=s.replace('                read_back_answers(model_status);','''                OmrIdentity still_front;
                if (omr_subject(back,&subject_layout)==(int)active_subject ||
                    omr_identity(back,&subject_layout,&still_front,NULL)) {
                    serial("BACK RETAKE: FRONT SIDE VISIBLE / CHECK SERVO\\r\\n");
                    screen("FRONT IS VISIBLE","CHECK SERVO");
                    state=BACK_ALIGN;
                    until=after_ms(1800);
                    old_ready=0;
                    old_camera_failed=camera_failed;
                    continue;
                }
                read_back_answers(model_status);''')
p.write_text(s)
