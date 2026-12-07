#ifndef OMR_SCORE_H
#define OMR_SCORE_H
#include "omr_storage.h"

typedef struct {
    unsigned front, back, front_max, back_max, correct, front_count;
    uint32_t wrong, review; /* Bit zero is the printed question 1. */
} OmrScore;

OmrScore omr_score_exam(const OmrExam *exam, const int *answers, int final);
uint32_t omr_score_digits(const OmrScore *score, int back_pending);
#endif
