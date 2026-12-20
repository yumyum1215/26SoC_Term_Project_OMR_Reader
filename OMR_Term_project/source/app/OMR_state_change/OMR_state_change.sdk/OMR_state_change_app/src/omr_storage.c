#include "omr_storage.h"
#include "ff.h"
#include "omr_demo_keys.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FATFS sd;

#define DATA_DIR "0:/DATA"
#define STUDENT_SLOTS 30000U
#define NO_SCORE 0xffffU

static void subject_path(char root[16], unsigned subject)
{
    snprintf(root, 16, DATA_DIR "/S%02u", subject);
}

static int subject_directory(const char *name)
{
    return strlen(name) == 3 && name[0] == 'S' && omr_subject_supported(10 * (name[1] - '0') + (name[2] - '0')) &&
           isdigit((unsigned char)name[1]) && isdigit((unsigned char)name[2]);
}

static unsigned student_slot(const char *id)
{
    return (unsigned)(id[1] - '1') * 10000U +
           (unsigned)(id[3] - '0') * 1000U + (unsigned)(id[4] - '0') * 100U +
           (unsigned)(id[6] - '0') * 10U + (unsigned)(id[7] - '0');
}

static int student_record(const char *id)
{
    return strlen(id) == 8 && (id[0] == 'G' || id[0] == 'B' || id[0] == 'T') &&
           id[1] >= '1' && id[1] <= '3' && id[2] == 'C' && id[5] == 'N' &&
           isdigit((unsigned char)id[3]) && isdigit((unsigned char)id[4]) &&
           isdigit((unsigned char)id[6]) && isdigit((unsigned char)id[7]);
}

static void record_path(char path[48], const char *root, const char *id, const char *file)
{
    if (file)
        snprintf(path, 48, "%s/%s/%s", root, id, file);
    else
        snprintf(path, 48, "%s/%s", root, id);
}

static int is_missing(FRESULT status)
{
    return status == FR_NO_FILE || status == FR_NO_PATH;
}

/* Remove only files owned by the application. */
static int remove_record(const char *root, const char *id)
{
    static const char *const files[] = {"FRONT.BMP", "BACK.BMP", "RESULT.TXT", "REVIEW.TXT"};
    char path[48];
    for (unsigned i = 0; i < sizeof files / sizeof files[0]; ++i) {
        record_path(path, root, id, files[i]);
        const FRESULT status = f_unlink(path);
        if (status != FR_OK && !is_missing(status))
            return 0;
    }
    record_path(path, root, id, NULL);
    const FRESULT status = f_unlink(path);
    return status == FR_OK || is_missing(status);
}

static int recover_record(const char *root, const char *backup_id)
{
    char id[9], live[48], backup[48];
    FILINFO info;
    strcpy(id, backup_id);
    id[0] = 'G';
    record_path(live, root, id, NULL);
    record_path(backup, root, backup_id, NULL);
    const FRESULT status = f_stat(live, &info);
    if (is_missing(status))
        return f_rename(backup, live) == FR_OK;
    return status == FR_OK && (info.fattrib & AM_DIR) && remove_record(root, backup_id);
}
static int read_text(const char *path, char *text, UINT capacity)
{
    FIL file;
    UINT size = 0;
    if (f_open(&file, path, FA_READ) != FR_OK)
        return 0;
    const FRESULT read_status = f_read(&file, text, capacity - 1U, &size);
    const FRESULT close_status = f_close(&file);
    text[size] = 0;
    return read_status == FR_OK && close_status == FR_OK && size < capacity - 1U;
}

static int layout_valid(long first, long step)
{
    return first >= 2500 && first <= 5500 && step >= 800 && step <= 1700;
}

static int parse_layout(char *text, OmrLayout *layout)
{
    char *end;
    const long first = strtol(text, &end, 10);
    if (end == text)
        return 0;
    char *second = end;
    const long step = strtol(second, &end, 10);
    if (end == second || !layout_valid(first, step))
        return 0;
    *layout = (OmrLayout){(int)first, (int)step};
    return 1;
}
/* TEST uses the original unversioned 10+2 format. Regular subjects use OMR3. */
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

static int clear_directory(const char *root)
{
    DIR dir;
    FILINFO item;
    if (f_opendir(&dir, root) != FR_OK)
        return 0;

    FRESULT status;
    int ok = 1;
    while ((status = f_readdir(&dir, &item)) == FR_OK && item.fname[0]) {
        if (!(item.fattrib & AM_DIR))
            continue;
        if (student_record(item.fname)) {
            if (!remove_record(root, item.fname))
                ok = 0;
        } else if (strcmp(root, DATA_DIR) == 0 && subject_directory(item.fname)) {
            char folder[48];
            record_path(folder, root, item.fname, NULL);
            if (!clear_directory(folder))
                ok = 0;
        }
    }
    return f_closedir(&dir) == FR_OK && status == FR_OK && ok;
}

int omr_storage_clear(void)
{
    return clear_directory(DATA_DIR);
}

static int recover_directory(const char *root)
{
    DIR dir;
    FILINFO item;
    FRESULT status = f_opendir(&dir, root);
    if (is_missing(status))
        return 1;
    if (status != FR_OK)
        return 0;

    int ok = 1;
    while ((status = f_readdir(&dir, &item)) == FR_OK && item.fname[0]) {
        if ((item.fattrib & AM_DIR) && student_record(item.fname) &&
            item.fname[0] == 'B' && !recover_record(root, item.fname))
            ok = 0;
    }
    return f_closedir(&dir) == FR_OK && status == FR_OK && ok;
}

typedef void (*ResultReader)(const char *id, unsigned subject, unsigned score, void *context);

static int scan_results(const char *root, unsigned subject, ResultReader read_result, void *context)
{
    DIR dir;
    FILINFO item;
    FRESULT status = f_opendir(&dir, root);
    if (is_missing(status))
        return 1;
    if (status != FR_OK)
        return 0;

    int ok = 1;
    char path[48], record[400];
    while ((status = f_readdir(&dir, &item)) == FR_OK && item.fname[0]) {
        if (!(item.fattrib & AM_DIR) || item.fname[0] != 'G' || !student_record(item.fname))
            continue;
        record_path(path, root, item.fname, "RESULT.TXT");
        FILINFO info;
        FRESULT file_status = f_stat(path, &info);
        if (is_missing(file_status)) {
            if (subject) {
                record_path(path,root,item.fname,"REVIEW.TXT");
                FRESULT review_status=f_stat(path,&info);
                if (review_status==FR_OK) ++((OmrSummary *)context)->review;
                else if (!is_missing(review_status)) ok=0;
            }
            continue;
        }
        if (file_status != FR_OK || !read_text(path, record, sizeof record)) {
            ok = 0;
            continue;
        }
        char *end;
        const unsigned long score = strtoul(record, &end, 10);
        if (score > 9999U || end == record || (*end != '\r' && *end != '\n')) {
            ok = 0;
            continue;
        }

        unsigned recorded_subject = subject;
        if (subject == 0) {
            /* Earlier firmware stored a single record directly under DATA. */
            const char *code = strstr(record, "\nSUBJECT=");
            if (!code || code[9] != '0' || code[10] < '1' || code[10] > '6')
                continue;
            recorded_subject = (unsigned)(code[10] - '0');
            char modern[16];
            subject_path(modern, recorded_subject);
            record_path(path, modern, item.fname, NULL);
            file_status = f_stat(path, &info);
            if (file_status == FR_OK)
                continue; /* A current review record also replaces a legacy score. */
            if (!is_missing(file_status)) {
                ok = 0;
                continue;
            }
        }
        read_result(item.fname, recorded_subject, (unsigned)score, context);
    }
    return f_closedir(&dir) == FR_OK && status == FR_OK && ok;
}

static unsigned char counted_students[(STUDENT_SLOTS + 7U) / 8U];
static void count_result(const char *id, unsigned subject, unsigned score, void *context)
{
    OmrSummary *total = context;
    const unsigned slot = student_slot(id), mask = 1U << (slot & 7U);
    if (!(counted_students[slot / 8U] & mask)) {
        counted_students[slot / 8U] |= (unsigned char)mask;
        ++total->graded;
    }
    ++total->complete;
    ++total->count[subject-1];
    total->sum[subject-1]+=score;
    total->total_points += score;
}

int omr_storage_summary(OmrSummary *summary)
{
    OmrSummary result = {0};
    memset(counted_students, 0, sizeof counted_students);
    for (unsigned subject = OMR_FIRST_SUBJECT; subject <= OMR_LAST_SUBJECT; ++subject) {
        char root[16];
        subject_path(root, subject);
        if (!recover_directory(root) || !scan_results(root, subject, count_result, &result))
            return 0;
    }
    char test_root[16];
    subject_path(test_root, OMR_TEST_SUBJECT);
    if (!recover_directory(test_root) || !recover_directory(DATA_DIR) ||
        !scan_results(DATA_DIR, 0, count_result, &result))
        return 0;
    *summary = result;
    return 1;
}

int omr_storage_open(OmrLayout *subject_layout, OmrSummary *summary)
{
    char settings[320];
    if (f_mount(&sd, "0:", 1) != FR_OK ||
        !read_text("0:/KEY.TXT", settings, sizeof settings) ||
        !parse_layout(settings, subject_layout))
        return 0;

    const FRESULT status = f_mkdir(DATA_DIR);
    return (status == FR_OK || status == FR_EXIST) && omr_storage_summary(summary);
}
int omr_storage_load_subject(unsigned subject, OmrExam *exam)
{
    char path[32], settings[512];
    OmrExam loaded={0};
    if (!omr_subject_supported((int)subject))
        return 0;
    if (subject==OMR_TEST_SUBJECT) {
        if (!read_text("0:/KEY10.TXT",settings,sizeof settings)) return 0;
    } else {
        snprintf(path,sizeof path,"0:/EXAMS/KEY%02u.TXT",subject);
        FILINFO info;
        FRESULT status=f_stat(path,&info);
        if (is_missing(status)) strcpy(settings,demo_keys[subject-1]);
        else if (status!=FR_OK || !read_text(path,settings,sizeof settings)) return 0;
    }
    if (!parse_exam(settings,subject,&loaded)) return 0;
    *exam = loaded;
    return 1;
}
static int write_bytes(FIL *file, const void *data, UINT length)
{
    UINT written = 0;
    return f_write(file, data, length, &written) == FR_OK && written == length;
}

static void little32(unsigned char *header, unsigned offset, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        header[offset + i] = (unsigned char)(value >> (i * 8));
}

static int save_bmp(const char *path, const uint16_t *frame)
{
    FIL file;
    unsigned char header[66] = {'B', 'M'};
    little32(header, 2, sizeof header + OMR_WIDTH * OMR_HEIGHT * 2);
    little32(header, 10, sizeof header);
    little32(header, 14, 40);
    little32(header, 18, OMR_WIDTH);
    little32(header, 22, OMR_HEIGHT);
    header[26] = 1;
    header[28] = 16;
    header[30] = 3;
    little32(header, 34, OMR_WIDTH * OMR_HEIGHT * 2);
    little32(header, 54, 0xf800);
    little32(header, 58, 0x07e0);
    little32(header, 62, 0x001f);

    if (f_open(&file, path, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK)
        return 0;
    int ok = write_bytes(&file, header, sizeof header);
    for (int y = OMR_HEIGHT - 1; y >= 0 && ok; --y)
        ok = write_bytes(&file, frame + y * OMR_WIDTH, OMR_WIDTH * 2);
    return f_close(&file) == FR_OK && ok;
}

int omr_storage_save(const char *id, const char *name,
                     const char *timestamp, const OmrIdentity *identity,
                     unsigned subject, unsigned score, int review,
                     const OmrExam *exam, const int *answers, const uint16_t *front,
                     const uint16_t *back)
{
    char root[16], path[48], live[48], staging[48], backup[48], record[370];
    char stage_id[9], backup_id[9];
    FIL file;
    FILINFO info;
    if (!student_record(id) || id[0] != 'G' ||
        !omr_subject_supported((int)subject))
        return 0;
    subject_path(root, subject);
    const FRESULT folder_status = f_mkdir(root);
    if (folder_status != FR_OK && folder_status != FR_EXIST)
        return 0;
    strcpy(stage_id, id);
    strcpy(backup_id, id);
    stage_id[0] = 'T';
    backup_id[0] = 'B';
    record_path(live, root, id, NULL);
    record_path(staging, root, stage_id, NULL);
    record_path(backup, root, backup_id, NULL);

    const FRESULT backup_status = f_stat(backup, &info);
    if (!is_missing(backup_status) &&
        (backup_status != FR_OK || !(info.fattrib & AM_DIR) || !recover_record(root, backup_id)))
        return 0;
    if (!remove_record(root, stage_id) || f_mkdir(staging) != FR_OK)
        return 0;

    record_path(path, root, stage_id, "FRONT.BMP");
    if (!save_bmp(path, front))
        return 0;
    record_path(path, root, stage_id, "BACK.BMP");
    if (exam->back_count && !save_bmp(path, back))
        return 0;

    int size = snprintf(record, sizeof record,
        "%u\r\nID=%s\r\nNAME=%s\r\nGRADE=%u\r\nCLASS=%02u\r\nNUMBER=%02u\r\nSUBJECT=%02u\r\nRTC=%s\r\n"
        "STATUS=%s\r\nANSWER=",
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
    record[size++]='\r'; record[size++]='\n'; record[size]=0;
    record_path(path, root, stage_id, review ? "REVIEW.TXT" : "RESULT.TXT");
    if (size < 0 || size >= (int)sizeof record ||
        f_open(&file, path, FA_CREATE_NEW | FA_WRITE) != FR_OK)
        return 0;
    const int wrote = write_bytes(&file, record, (UINT)size);
    const FRESULT closed = f_close(&file);
    if (!wrote || closed != FR_OK)
        return 0;

    const FRESULT live_status = f_stat(live, &info);
    const int replacing = live_status == FR_OK;
    if ((!replacing && !is_missing(live_status)) ||
        (replacing && (!(info.fattrib & AM_DIR) || f_rename(live, backup) != FR_OK)))
        return 0;
    if (f_rename(staging, live) != FR_OK) {
        if (replacing)
            (void)f_rename(backup, live);
        return 0;
    }
    if (replacing)
        (void)remove_record(root, backup_id);
    return 1;
}
