#ifndef OMR_INK_H
#define OMR_INK_H
#include "omr_grading.h"
#include "omr_cnn_accel.h"
/* Count of ink groups on the CNN canvas, zero for blank, negative for review. */
int omr_prepare_digits(const uint16_t *frame, const OmrBox *box, uint8_t image[OMR_ACCEL_PIXELS]);
int omr_prepare_digits_at_contrast(const uint16_t *frame, const OmrBox *box,
                                   unsigned contrast, uint8_t image[OMR_ACCEL_PIXELS]);
#endif
