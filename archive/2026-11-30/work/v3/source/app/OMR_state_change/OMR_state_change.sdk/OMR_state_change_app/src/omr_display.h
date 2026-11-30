#ifndef OMR_DISPLAY_H
#define OMR_DISPLAY_H
#include "omr_storage.h"
void dashboard_score(unsigned subject, const OmrExam *exam, const int *answers, int final, int review);
void dashboard_summary(const OmrSummary *totals);
extern unsigned char dashboard_pixels[480*272/2];
#endif
