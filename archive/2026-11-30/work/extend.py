from subjects import src
def get(n): return (src/n).read_text()
def put(n,s): (src/n).write_text(s)
s=get('omr_grading.h').replace('OMR_QUESTIONS = 10','OMR_MAX_ANSWERS = 20, OMR_MAX_BACK = 5').replace('int answers[OMR_QUESTIONS]','unsigned count, int *answers').replace('const OmrBox boxes[2], int answers[2]','const OmrBox *boxes, unsigned count, int *answers')
put('omr_grading.h',s)
s=get('omr_grading.c').replace('int answers[OMR_QUESTIONS]','unsigned count, int *answers').replace('for (int row = 0; row < OMR_QUESTIONS; ++row)', 'if (count == 0 || count > OMR_MAX_ANSWERS) return 0;\n    for (unsigned row = 0; row < count; ++row)').replace('bars[7 + col], direction, layout, pitch, row','bars[7 + 5*(row/10) + col], direction, layout, pitch, row%10').replace('const OmrBox boxes[2], int answers[2]','const OmrBox *boxes, unsigned count, int *answers').replace('answers[0] = read_number(frame, boxes[0]);\n    answers[1] = read_number(frame, boxes[1]);','for (unsigned i=0; i<count; ++i) answers[i] = read_number(frame, boxes[i]);')
put('omr_grading.c',s)
s=get('omr_storage.h').replace('OmrBox back_boxes[2];','unsigned front_count, back_count;\n    OmrBox back_boxes[OMR_MAX_BACK];').replace('key[12]','key[OMR_MAX_ANSWERS]').replace('points[12]','points[OMR_MAX_ANSWERS]')
a=s.index('} OmrSummary;'); b=s.index('int omr_storage_open',a)
s=s[:a]+'''    unsigned complete, review;
    unsigned count[6], sum[6];
} OmrSummary;

'''+s[b:]
s=s.replace('const int answers[12]', 'const OmrExam *exam, const int *answers')
put('omr_storage.h',s)
s=get('omr_storage.c').replace('#include "ff.h"','#include "ff.h"\n#include "omr_demo_keys.h"')
a=s.index('static int parse_exam');b=s.index('static int clear_directory',a)
s=s[:a]+'''/* TEST uses the original unversioned 10+2 format. Regular subjects use OMR3. */
static int parse_exam(char *text, unsigned subject, OmrExam *exam)
{
    unsigned nf = subject == 2 ? 15 : 20, nb = subject == 2 ? 5 : 0;
    if (subject == OMR_TEST_SUBJECT) { nf=10; nb=2; }
    else {
        int used=0;
        unsigned front=0, back=0;
        if (sscanf(text,"OMR3 %u %u%n",&front,&back,&used)!=2 || !used || front!=nf || back!=nb)
            return 0;
        text+=used;
    }
    int values[2+4*OMR_MAX_BACK+2*OMR_MAX_ANSWERS];
    unsigned length=2+4*nb+2*(nf+nb);
    for (unsigned i=0; i<length; ++i) {
        char *end;
        long value=strtol(text,&end,10);
        if (end==text || value<0 || value>9999) return 0;
        values[i]=(int)value;
        text=end;
    }
    while (isspace((unsigned char)*text)) ++text;
    if (*text || !layout_valid(values[0],values[1])) return 0;
    exam->layout=(OmrLayout){values[0],values[1]};
    exam->front_count=nf; exam->back_count=nb;
    unsigned offset=2;
    for (unsigned i=0;i<nb;++i,offset+=4) {
        OmrBox b={values[offset],values[offset+1],values[offset+2],values[offset+3]};
        if (b.left<24 || b.top<16 || b.right>456 || b.bottom>256 ||
            b.right-b.left<16 || b.bottom-b.top<16) return 0;
        exam->back_boxes[i]=b;
    }
    unsigned maximum=0;
    for (unsigned i=0;i<nf+nb;++i) {
        exam->key[i]=values[offset+i];
        exam->points[i]=(unsigned)values[offset+nf+nb+i];
        if (exam->key[i]<(i<nf ? 1 : 0) || exam->key[i]>(i<nf ? 5 : 999)) return 0;
        maximum+=exam->points[i];
    }
    return subject==OMR_TEST_SUBJECT ? maximum<=9999 : maximum==100;
}

'''+s[b:]
s=s.replace('if (is_missing(file_status))\n            continue;', '''if (is_missing(file_status)) {
            if (subject) {
                record_path(path,root,item.fname,"REVIEW.TXT");
                FRESULT review_status=f_stat(path,&info);
                if (review_status==FR_OK) ++((OmrSummary *)context)->review;
                else if (!is_missing(review_status)) ok=0;
            }
            continue;
        }''',1)
s=s.replace("code[9] != '0' || code[10] < '1' || code[10] > '6'","code[9] != '0' || code[10] < '1' || code[10] > '6'") # newline + SUBJECT= occupies 9 bytes
a=s.index('static uint16_t graph_scores');b=s.index('static void count_result',a);s=s[:a]+s[b:]
a=s.index('    graph_scores[slot]');b=s.index('    total->total_points',a)
s=s[:a]+'''    ++total->complete;
    ++total->count[subject-1];
    total->sum[subject-1]+=score;
'''+s[b:]
s=s.replace('OmrSummary result = {0, 0};','OmrSummary result = {0};').replace('    memset(graph_scores, 0xff, sizeof graph_scores);\n    graph_scale = 100;\n','')
a=s.index('int omr_storage_next_graph');b=s.index('int omr_storage_open',a);s=s[:a]+s[b:]
s=s.replace('char path[16], settings[320];','char path[32], settings[512];').replace('OmrExam loaded;', 'OmrExam loaded={0};')
a=s.index('    snprintf(path, sizeof path, "0:/KEY%02u.TXT"');b=s.index('    *exam = loaded;',a)
s=s[:a]+'''    if (subject==OMR_TEST_SUBJECT) {
        if (!read_text("0:/KEY10.TXT",settings,sizeof settings)) return 0;
    } else {
        snprintf(path,sizeof path,"0:/EXAMS/KEY%02u.TXT",subject);
        FILINFO info;
        FRESULT status=f_stat(path,&info);
        if (is_missing(status)) strcpy(settings,demo_keys[subject-1]);
        else if (status!=FR_OK || !read_text(path,settings,sizeof settings)) return 0;
    }
    if (!parse_exam(settings,subject,&loaded)) return 0;
'''+s[b:]
s=s.replace('const int answers[12]','const OmrExam *exam, const int *answers').replace('if (!save_bmp(path, back))','if (exam->back_count && !save_bmp(path, back))')
s=s.replace('const int size = snprintf(record','int size = snprintf(record')
a=s.index('        "STATUS=%s');b=s.index('    record_path(path, root, stage_id, review',a)
s=s[:a]+'''        "STATUS=%s\\r\\nANSWER=",
        score,id,name,identity->grade,identity->class_number,identity->student_number,
        subject,timestamp,review ? "REVIEW" : "GRADED");
    for (unsigned i=0;i<exam->front_count+exam->back_count;++i) {
        if (size<0 || size>=(int)sizeof record) return 0;
        int n=snprintf(record+size,sizeof record-(unsigned)size,"%s%d",
                       i==exam->front_count ? " / " : i ? " " : "",answers[i]);
        if (n<0) return 0;
        size+=n;
    }
    if (size<0 || size+2>=(int)sizeof record) return 0;
    record[size++]='\\r'; record[size++]='\\n'; record[size]=0;
'''+s[b:]
put('omr_storage.c',s)
