#ifndef OMR_NOTICE_H
#define OMR_NOTICE_H
typedef enum {
    NOTICE_GRADE,
    NOTICE_CLASS,
    NOTICE_NUMBER,
    NOTICE_TIMING,
    NOTICE_BRIGHT,
    NOTICE_SUBJECT,
    NOTICE_FRONT_MARK,
    NOTICE_WRONG_SIDE,
    NOTICE_BACK_LAYOUT,
    NOTICE_MOTION,
    NOTICE_BACK_OCR,
    NOTICE_BACK_LIGHT,
    NOTICE_CAP_FRONT,
    NOTICE_CAP_BACK,
    NOTICE_CAMERA,
    NOTICE_SD,
    NOTICE_KEY,
    NOTICE_MODEL,
    NOTICE_SAVE,
    NOTICE_SUMMARY,
    NOTICE_CLEAR,
    NOTICE_IRQ,
    NOTICE_CANCEL,
} KoreanNotice;
void dashboard_notice(KoreanNotice notice, unsigned question);
#endif
