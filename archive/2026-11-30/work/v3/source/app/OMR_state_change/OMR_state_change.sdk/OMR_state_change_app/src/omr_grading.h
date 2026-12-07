#ifndef OMR_GRADING_H
#define OMR_GRADING_H

#include <stdint.h>

enum { OMR_WIDTH = 480, OMR_HEIGHT = 272, OMR_MAX_ANSWERS = 20, OMR_MAX_BACK = 5 };
enum { OMR_BLANK = -1, OMR_REVIEW = -2 };

/* Vertical distances in thousandths of the printed timing-bar pitch. */
typedef struct {
    int first_row_pitch, row_step_pitch;
} OmrLayout;

typedef struct {
    int left, top, right, bottom;
} OmrBox;

typedef struct {
    unsigned grade, class_number, student_number;
} OmrIdentity;

int omr_identity(const uint16_t *frame, const OmrLayout *layout, OmrIdentity *identity);
int omr_subject(const uint16_t *frame, const OmrLayout *layout);
int omr_front(const uint16_t *frame, const OmrLayout *layout,
              unsigned count, int *answers);
void omr_back(const uint16_t *frame, const OmrBox *boxes, unsigned count, int *answers);

#endif

