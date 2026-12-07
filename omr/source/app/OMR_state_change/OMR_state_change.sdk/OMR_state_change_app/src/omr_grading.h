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

/* Why the identity columns could not be read. */
typedef enum {
    OMR_ID_OK = 0,
    OMR_ID_NO_TIMING,   /* 27 timing bars not found: framing or lighting */
    OMR_ID_GRADE,
    OMR_ID_CLASS,
    OMR_ID_NUMBER
} OmrIdError;

typedef struct {
    OmrIdError error;
    int value[5];       /* per column: digit, OMR_BLANK or OMR_REVIEW */
    int ink[5][10];     /* per column and row, -1 when outside the frame */
} OmrIdDiag;

/* Returns 1 on success. diag may be NULL. */
int omr_identity(const uint16_t *frame, const OmrLayout *layout, OmrIdentity *identity,
                 OmrIdDiag *diag);
int omr_subject(const uint16_t *frame, const OmrLayout *layout);
int omr_front(const uint16_t *frame, const OmrLayout *layout,
              unsigned count, int *answers);
int omr_front_marks(const uint16_t *frame,const OmrLayout *layout,
                    unsigned count,int *answers,unsigned *multiple);
void omr_back(const uint16_t *frame, const OmrBox *boxes, unsigned count, int *answers);
int omr_stock_back_boxes(const uint16_t *frame, OmrBox boxes[5]);

#endif

