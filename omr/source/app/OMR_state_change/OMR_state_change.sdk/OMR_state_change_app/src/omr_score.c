#include "omr_score.h"

OmrScore omr_score_exam(const OmrExam *exam, const int *answers, int final)
{
    OmrScore score = {0};
    score.front_count = exam->front_count;
    for (unsigned i = 0; i < exam->front_count + exam->back_count; ++i) {
        const int front = i < exam->front_count;
        if (front) score.front_max += exam->points[i];
        else score.back_max += exam->points[i];
        if (!front && !final) continue;
        if (answers[i] == OMR_REVIEW) score.review |= 1U << i;
        else if (answers[i] != exam->key[i]) score.wrong |= 1U << i;
        else {
            ++score.correct;
            if (front) score.front += exam->points[i];
            else score.back += exam->points[i];
        }
    }
    return score;
}

static uint32_t digits(unsigned value)
{
    uint32_t row = 0xffffU;
    unsigned shift = 0;
    do {
        row = (row & ~(15U << shift)) | ((value % 10U) << shift);
        value /= 10U;
        shift += 4;
    } while (value && shift < 16);
    return row;
}

uint32_t omr_score_digits(const OmrScore *score, int back_pending)
{
    return (digits(score->front) << 16) | (back_pending ? 0xffffU : digits(score->back));
}
