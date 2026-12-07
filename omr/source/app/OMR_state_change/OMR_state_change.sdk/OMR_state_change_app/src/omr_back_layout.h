#ifndef OMR_BACK_LAYOUT_H
#define OMR_BACK_LAYOUT_H
#include "omr_grading.h"

typedef enum { BACK_UNKNOWN, BACK_STOCK, BACK_PDF } BackLayout;
BackLayout omr_locate_math_back(const uint16_t *frame, OmrBox boxes[5]);
typedef struct {
    BackLayout layout;
    OmrBox boxes[5];
    int answers[5];
} BackReading;
/* Returns 0 when complete, -1 for motion, or a one-based unresolved item. */
int omr_back_consensus(const BackReading readings[], int count, int answers[5]);
#endif
