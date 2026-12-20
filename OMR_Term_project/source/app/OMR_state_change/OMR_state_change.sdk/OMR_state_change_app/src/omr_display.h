#ifndef OMR_DISPLAY_H
#define OMR_DISPLAY_H
#include "omr_score.h"
void dashboard_score(unsigned subject, const OmrScore *score, int final, int has_back);
void dashboard_cleared(void);
void dashboard_summary(const OmrSummary *totals);
extern unsigned char dashboard_pixels[480*272/2];
#endif
