#ifndef OMR_STORAGE_H
#define OMR_STORAGE_H

#include "omr_grading.h"

enum { OMR_FIRST_SUBJECT = 1, OMR_LAST_SUBJECT = 6, OMR_TEST_SUBJECT = 10 };

static inline int omr_subject_supported(int subject)
{
    return (subject >= OMR_FIRST_SUBJECT && subject <= OMR_LAST_SUBJECT) ||
           subject == OMR_TEST_SUBJECT;
}

typedef struct {
    OmrLayout layout;
    unsigned front_count, back_count;
    OmrBox back_boxes[OMR_MAX_BACK];
    int key[OMR_MAX_ANSWERS];
    unsigned points[OMR_MAX_ANSWERS];
} OmrExam;

typedef struct {
    unsigned graded;
    unsigned total_points;
    unsigned complete, review;
    unsigned count[6], sum[6];
} OmrSummary;

int omr_storage_open(OmrLayout *subject_layout, OmrSummary *summary);
int omr_storage_load_subject(unsigned subject, OmrExam *exam);
int omr_storage_summary(OmrSummary *summary);
int omr_storage_clear(void);
int omr_storage_save(const char *id, const char *name,
                     const char *timestamp, const OmrIdentity *identity,
                     unsigned subject, unsigned score, int review,
                     const OmrExam *exam, const int *answers, const uint16_t *front,
                     const uint16_t *back);

#endif
