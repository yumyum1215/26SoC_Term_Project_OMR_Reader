#include "omr_grading.h"
#include "omr_fpga_back.h"
#include "omr_storage.h"
#include "omr_display.h"
#include "omr_notice.h"
#include "omr_back_layout.h"
#include "xgpio_l.h"
#include "xil_exception.h"
#include "xil_io.h"
#include "xil_cache.h"
#include "xiicps.h"
#include "xparameters.h"
#include "xscugic.h"
#include "xtime_l.h"
#include "xuartps.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUTTONS XPAR_AXI_GPIO_0_BASEADDR
#define VIDEO XPAR_AXI_VIDEO_GPIO_BASEADDR
#define SERVO XPAR_AXI_SERVO_GPIO_BASEADDR
#define FND XPAR_AXI_PANEL_GPIO_BASEADDR
#define LCD XPAR_TEXTLCD_0_S00_AXI_BASEADDR

#define CMD_HOLD (1U << 31)
#define CMD_READ (1U << 30)
#define CMD_REQUIRE_ALIGNED (1U << 29)
#define VIDEO_VIEW_SHIFT 24U
#define CMD_TIMER (1U << 28)
#define TIMER_DIGIT_SHIFT 20U
#define SUMMARY_DISPLAY_MS 10000U
#define STAT_CAMERA_NACK (1U << 20)
#define STAT_ALIGNED (1U << 19)
#define STAT_READ (1U << 18)
#define STAT_CAMERA (1U << 17)
#define STAT_HELD (1U << 16)
#define BUTTON_IRQ 1U
#define BUTTON_FRONT (1U << 0)
#define BUTTON_BACK (1U << 1)
#define BUTTON_SUMMARY (1U << 2)
#define BUTTON_CLEAR_CANCEL (1U << 3)
#define FRONT_PULSE_US 544U
#define BACK_PULSE_US 2400U
#define SETTLE_MS 800U
#define CAPTURE_DISPLAY_MS 5000U
#define RESULT_DISPLAY_MS 5000U

typedef enum { FRONT_IDLE, FRONT_CAPTURED, FRONT_RETRY, FRONT_RESULT, BACK_ALIGN, BACK_CAPTURED, BACK_RETRY, RESULT, SUMMARY, CLEARED, ERROR } State;

static uint16_t front[OMR_WIDTH * OMR_HEIGHT], back[OMR_WIDTH * OMR_HEIGHT];
static int answers[OMR_MAX_ANSWERS];
static OmrExam exam;
static OmrLayout subject_layout;
static unsigned active_subject;
static const char *const subject_names[OMR_LAST_SUBJECT] = {
    "KOREAN", "MATH", "ENGLISH", "KOREAN HISTORY",
    "INTEGRATED SOCIAL STUDIES", "INTEGRATED SCIENCE"
};
static OmrSummary totals;
static XScuGic gic;
static XIicPs rtc;
static XUartPs uart;
static u32 video_command;
static volatile u32 pending_buttons, previous_buttons;
static unsigned expected_count;
static OmrIdentity active_identity;
static char student_id[9], named_student[6], student_name[33];
static int sd_ready, rtc_ready;

static void serial(const char *text)
{
    while (*text)
        XUartPs_SendByte(uart.Config.BaseAddress, *text++);
}

static XTime after_ms(unsigned ms)
{
    XTime t;
    XTime_GetTime(&t);
    return t + (XTime)ms * COUNTS_PER_SECOND / 1000;
}

static int passed(XTime deadline)
{
    XTime t;
    XTime_GetTime(&t);
    return t >= deadline;
}

static void lcd_line(unsigned row, const char *message)
{
    for (unsigned word = 0; word < 4; ++word) {
        u32 packed = 0;
        for (unsigned byte = 0; byte < 4; ++byte) {
            const unsigned char c = *message ? (unsigned char)*message++ : ' ';
            packed |= (u32)c << (24U - 8U * byte);
        }
        Xil_Out32(LCD + 16U * row + 4U * word, packed);
    }
}

static void screen(const char *line1, const char *line2)
{
    lcd_line(0, line1);
    lcd_line(1, line2);
}

static void video_write(u32 command)
{
    video_command = command;
    Xil_Out32(VIDEO, command);
}

/* The very same deadline drives the transition and the visible seconds.
 * Idle and servo settling have no screen expiry. Never change the frame/read bits. */
static void update_countdown(State state, XTime until)
{
    unsigned seconds=0;
    if (state!=FRONT_IDLE && state!=BACK_ALIGN) {
        XTime now;
        XTime_GetTime(&now);
        if (now<until)
            seconds=1U+(unsigned)((until-now-1)/COUNTS_PER_SECOND);
    }
    const u32 fields=CMD_TIMER | (15U<<TIMER_DIGIT_SHIFT);
    const u32 timer=seconds ? CMD_TIMER | (seconds<<TIMER_DIGIT_SHIFT) : 0U;
    if ((video_command & fields)!=timer)
        video_write((video_command & ~fields) | timer);
}

static void tft_view(unsigned view)
{
    video_write((video_command & CMD_READ) | ((u32)view << VIDEO_VIEW_SHIFT));
}

static void display_dashboard(void)
{
    if (video_command & CMD_HOLD) video_write(video_command & CMD_READ);
    const u32 next_page=(Xil_In32(VIDEO+8U) & 1U) ^ 1U;
    const u32 command=(video_command & CMD_READ) | (6U<<VIDEO_VIEW_SHIFT) | (next_page<<29);
    for (unsigned i=0; i<sizeof dashboard_pixels; ++i)
        Xil_Out32(VIDEO,command | (1U<<27) | (i<<8) | dashboard_pixels[i]);
    video_write(command);
    // Wait for a vertical blank before reusing the previous page.
    const XTime deadline=after_ms(50);
    while ((Xil_In32(VIDEO+8U) & 1U)!=next_page) {
        if (passed(deadline)) {
            serial("TFT PAGE SYNC TIMEOUT\r\n");
            break;
        }
    }
}

static void notice(KoreanNotice reason,const char *line1,const char *line2,unsigned question)
{
    screen(line1,line2);
    dashboard_notice(reason,question);
    display_dashboard();
}
/* All three channels must be at the sensor ceiling to count as clipped. */
static unsigned clipped_percent(const uint16_t *frame, OmrBox box)
{
    unsigned clipped=0, count=0;
    for (int y=box.top; y<box.bottom; y+=2)
        for (int x=box.left; x<box.right; x+=2) {
            clipped+=frame[y*OMR_WIDTH+x]==0xffff;
            ++count;
        }
    return count ? (100*clipped)/count : 0;
}
static u32 video_status(void)
{
    return Xil_In32(VIDEO + 8U);
}

static int wait_video(u32 mask, u32 want, unsigned timeout_ms)
{
    const XTime deadline = after_ms(timeout_ms);
    do {
        if ((video_status() & mask) == want)
            return 1;
    } while (!passed(deadline));
    return 0;
}

static int capture_aligned(uint16_t *destination)
{
    if ((video_status() & (STAT_CAMERA | STAT_ALIGNED)) !=
        (STAT_CAMERA | STAT_ALIGNED))
        return 0;

    /* The camera domain checks alignment again on the frame it freezes. */
    video_write((video_command & CMD_READ) | CMD_REQUIRE_ALIGNED);
    video_write(video_command | CMD_HOLD);
    int ok = wait_video(STAT_HELD, STAT_HELD, 450);
    /* The mounted TFT presents the sensor frame rotated relative to PS memory. */
    const u32 pixels = OMR_WIDTH * OMR_HEIGHT;
    memset(destination, 0, pixels * sizeof *destination);
    for (u32 y = 32; ok && y < 240; ++y) {
        for (u32 x = 24; ok && x < 456; ++x) {
            const u32 address = y * OMR_WIDTH + x;
            const u32 request = CMD_HOLD | CMD_REQUIRE_ALIGNED | address;
            /* Set the address before requesting the synchronous RAM result. */
            video_write(request | (video_command & CMD_READ));
            const u32 toggle = (video_command ^ CMD_READ) & CMD_READ;
            video_write(request | toggle);
            ok = wait_video(STAT_READ, toggle ? STAT_READ : 0U, 5);
            if (ok)
                destination[pixels - 1U - address] = (uint16_t)video_status();
        }
    }
    if (ok)
        Xil_DCacheFlushRange((INTPTR)destination, pixels * sizeof *destination);
    if (!ok) {
        video_write(video_command & CMD_READ);
        (void)wait_video(STAT_HELD, 0, 450);
    }
    return ok;
}

static void gpio_interrupt(void *unused)
{
    (void)unused;
    const u32 asserted = Xil_In32(BUTTONS + XGPIO_ISR_OFFSET) & BUTTON_IRQ;
    if (asserted) {
        Xil_Out32(BUTTONS + XGPIO_ISR_OFFSET, asserted);
        const u32 now = Xil_In32(BUTTONS) & 15U;
        pending_buttons |= previous_buttons & ~now;
        previous_buttons = now;
    }
}

static int init_interrupt(void)
{
    XScuGic_Config *config = XScuGic_LookupConfig(XPAR_SCUGIC_SINGLE_DEVICE_ID);
    if (!config || XScuGic_CfgInitialize(&gic, config, config->CpuBaseAddress) != XST_SUCCESS)
        return 0;
    const u32 irq = XPAR_FABRIC_AXI_GPIO_0_IP2INTC_IRPT_INTR;
    if (XScuGic_Connect(&gic, irq, gpio_interrupt, NULL) != XST_SUCCESS)
        return 0;
    previous_buttons = Xil_In32(BUTTONS) & 15U;
    gpio_interrupt(NULL);
    pending_buttons = 0;
    XScuGic_SetPriorityTriggerType(&gic, irq, 0xa0, 1);
    XScuGic_Enable(&gic, irq);
    Xil_Out32(BUTTONS + XGPIO_IER_OFFSET, BUTTON_IRQ);
    Xil_Out32(BUTTONS + XGPIO_GIE_OFFSET, XGPIO_GIE_GINTR_ENABLE_MASK);
    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                                 (Xil_ExceptionHandler)XScuGic_InterruptHandler, &gic);
    Xil_ExceptionEnable();
    return 1;
}

static u32 take_buttons(void)
{
    Xil_ExceptionDisable();
    const u32 events = pending_buttons;
    pending_buttons = 0;
    Xil_ExceptionEnable();
    return events;
}

static void rtc_timestamp(char timestamp[32])
{
    u8 address = 2, data[7];
    strcpy(timestamp, "UNAVAILABLE");
    if (!rtc_ready ||
        XIicPs_MasterSendPolled(&rtc, &address, 1, 0x51) != XST_SUCCESS ||
        XIicPs_MasterRecvPolled(&rtc, data, 7, 0x51) != XST_SUCCESS ||
        (data[0] & 0x80))
        return;

    /* RTC-8564JE registers use packed BCD. */
    snprintf(timestamp, 32, "%s%02X-%02X-%02X %02X:%02X:%02X",
             data[5] & 0x80 ? "19" : "20", data[6], data[5] & 0x1f, data[3] & 0x3f,
             data[2] & 0x3f, data[1] & 0x7f, data[0] & 0x7f);
}

static void uart_input(int allow_student_change)
{
    static char line[64];
    static unsigned length;
    static int overflow;
    const u32 base = uart.Config.BaseAddress;

    while (XUartPs_IsReceiveData(base)) {
        const unsigned char c = (unsigned char)XUartPs_RecvByte(base);
        if (c == '\r' || c == '\n') {
            if (!length && !overflow)
                continue;
            line[length] = 0;
            char *end;
            if (!overflow && strncmp(line, "TOTAL ", 6) == 0) {
                const unsigned long value = strtoul(line + 6, &end, 10);
                if (!*end && value > 0 && value <= 9999) {
                    expected_count = (unsigned)value;
                    serial("Total saved.\r\n");
                } else
                    serial("Use TOTAL 1..9999.\r\n");
            } else if (!overflow && allow_student_change && strncmp(line, "ID ", 3) == 0) {
                const char *digits = line + 3;
                const char *name = digits;
                while (isdigit((unsigned char)*name))
                    ++name;
                const size_t id_length = (size_t)(name - digits);
                if (id_length == 5 && *name == ' ' &&
                    name[1] && strlen(name + 1) < sizeof student_name) {
                    memcpy(named_student, digits, id_length);
                    named_student[id_length] = '\0';
                    strcpy(student_name, name + 1);
                    serial("Name recorded for that card ID.\r\n");
                } else
                    serial("Use ID <grade,class,number as 5 digits> <name>.\r\n");
            } else
                serial("Use TOTAL <count> or ID <digits> <name> while idle.\r\n");
            length = 0;
            overflow = 0;
        } else if (c == 8 || c == 127) {
            if (length && !overflow)
                --length;
        } else if (c >= 32 && c <= 126) {
            if (length + 1 < sizeof line)
                line[length++] = (char)c;
            else
                overflow = 1;
        }
    }
}

static void card_student_id(const OmrIdentity *identity, char id[9])
{
    id[0] = 'G';
    id[1] = (char)('0' + identity->grade);
    id[2] = 'C';
    id[3] = (char)('0' + identity->class_number / 10);
    id[4] = (char)('0' + identity->class_number % 10);
    id[5] = 'N';
    id[6] = (char)('0' + identity->student_number / 10);
    id[7] = (char)('0' + identity->student_number % 10);
    id[8] = '\0';
}
static const char *id_error_hint(const OmrIdDiag *diag)
{
    static char hint[17];
    static const char *const fields[] = {"", "", "GRADE", "CLASS", "NUMBER"};
    if (diag->error == OMR_ID_NO_TIMING)
        return "REALIGN / LIGHT";
    const int first = diag->error == OMR_ID_GRADE ? 0 : diag->error == OMR_ID_CLASS ? 1 : 3;
    const int last = diag->error == OMR_ID_GRADE ? 0 : first + 1;
    const char *problem = "ZERO";
    for (int column = first; column <= last; ++column) {
        if (diag->value[column] == OMR_REVIEW) {
            problem = "UNCLEAR";
            break;
        }
        if (diag->value[column] == OMR_BLANK)
            problem = "BLANK";
    }
    snprintf(hint, sizeof hint, "%s %s", fields[diag->error], problem);
    return hint;
}

/* Ink counts per identity cell, for tuning thresholds from the serial log. */
static void report_identity(const OmrIdDiag *diag)
{
    static const char *const names[5] = {"GRADE ", "CLS10 ", "CLS1  ", "NUM10 ", "NUM1  "};
    char text[16];
    if (diag->error == OMR_ID_NO_TIMING) {
        serial("ID: timing bars not found\r\n");
        return;
    }
    serial("ID ink, rows 0-9 (-1 = not read):\r\n");
    for (int column = 0; column < 5; ++column) {
        serial(names[column]);
        for (int row = 0; row < 10; ++row) {
            snprintf(text, sizeof text, "%3d ", diag->ink[column][row]);
            serial(text);
        }
        snprintf(text, sizeof text, "-> %d\r\n", diag->value[column]);
        serial(text);
    }
}

static void log_questions(const char *label,uint32_t mask)
{
    serial(label);
    if (!mask) serial(" NONE");
    for (unsigned i=0;i<OMR_MAX_ANSWERS;++i) {
        if (mask & (1U<<i)) {
            char number[8];
            snprintf(number,sizeof number," %u",i+1);
            serial(number);
        }
    }
    serial("\r\n");
}

static void show_score(const OmrScore *score,int final)
{
    char line[64];
    const int pending=exam.back_count && !final;
    snprintf(line,sizeof line,"%s %u",final ? "TOTAL" : "FRONT",score->front+score->back);
    if (score->review) screen("REVIEW ANSWERS","CHECK MARKS");
    else screen(student_id,line);
    serial(line);
    serial("\r\n");
    Xil_Out32(FND,omr_score_digits(score,pending));
    snprintf(line,sizeof line,"SCORE OBJECTIVE %u WRITTEN %u%s\r\n",
             score->front,score->back,pending ? " (pending)" : "");
    serial(line);
    log_questions("WRONG QUESTIONS",score->wrong);
    if (score->review) log_questions("REVIEW QUESTIONS",score->review);
    dashboard_score(active_subject,score,final,exam.back_count!=0);
    display_dashboard();
}

static unsigned decode_back_frame(int model, const OmrBox *boxes, int *result)
{
    unsigned glare=0;
    if (model==1) omr_back(back,boxes,exam.back_count,result);
    for (unsigned i=0;i<exam.back_count;++i) {
        if (model==0) {
            char text[4];
            result[i]=omr_fpga_read_answer(back,&boxes[i],text);
        }
        if (result[i]==OMR_BLANK && clipped_percent(back,boxes[i])>=98) {
            glare |= 1U<<i;
            result[i]=OMR_REVIEW;
        }
    }
    return glare;
}

/* For a weak single mark, try two fresh photos before showing a review.
 * Both must match the student, subject, and every already-read response.
 * Visible double marks, or inconsistent photos, keep the original record. */
static int read_front_answers(const OmrIdentity *id,unsigned subject)
{
    unsigned multiple=0, reviews=0;
    if (!omr_front_marks(front,&exam.layout,exam.front_count,answers,&multiple)) return 0;
    for (unsigned q=0;q<exam.front_count;++q) reviews+=answers[q]==OMR_REVIEW;
    if (!reviews || multiple) return 1;
    int confirmed[OMR_MAX_ANSWERS];
    for (int attempt=0;attempt<2;++attempt) {
        if (!wait_video(STAT_HELD,0,450) || !capture_aligned(back)) return 1;
        video_write(video_command & CMD_READ);
        OmrIdentity check;
        if (!omr_identity(back,&subject_layout,&check,NULL) ||
            check.grade!=id->grade || check.class_number!=id->class_number ||
            check.student_number!=id->student_number ||
            omr_subject(back,&subject_layout)!=(int)subject) return 1;
        int reread[OMR_MAX_ANSWERS];
        if (!omr_front_marks(back,&exam.layout,exam.front_count,reread,&multiple) || multiple)
            return 1;
        for (unsigned q=0;q<exam.front_count;++q) {
            if ((answers[q]==OMR_REVIEW && reread[q]<1) ||
                (answers[q]!=OMR_REVIEW && reread[q]!=answers[q]) ||
                (attempt && reread[q]!=confirmed[q])) return 1;
        }
        memcpy(confirmed,reread,exam.front_count*sizeof *reread);
    }
    memcpy(answers,confirmed,exam.front_count*sizeof *answers);
    memcpy(front,back,sizeof front);
    Xil_DCacheFlushRange((INTPTR)front,sizeof front);
    serial("FRONT CONFIRMED: TWO ADDITIONAL FRAMES\r\n");
    return 1;
}

static void log_back_answers(void)
{
    unsigned subtotal=0,maximum=0;
    for (unsigned i=0;i<exam.back_count;++i) {
        unsigned index=exam.front_count+i;
        int value=answers[index];
        unsigned points=value==exam.key[index]?exam.points[index]:0;
        char line[96],text[16];
        if (value==OMR_REVIEW) strcpy(text,"REVIEW");
        else if (value==OMR_BLANK) strcpy(text,"BLANK");
        else snprintf(text,sizeof text,"%d",value);
        snprintf(line,sizeof line,"BACK Q%u READ=%s KEY=%d POINTS=%u/%u\r\n",
                 i+1,text,exam.key[index],points,exam.points[index]);
        serial(line);
        subtotal+=points;
        maximum+=exam.points[index];
    }
    char line[64];
    snprintf(line,sizeof line,"BACK SUBTOTAL %u/%u\r\n",subtotal,maximum);
    serial(line);
}

/* A published math form must identify itself on the back. Explicit SD
 * coordinates and the older test subject retain their configured boxes. */
static int scan_back(int model)
{
    static const OmrBox demo[5]={{62,87,211,110},{62,122,211,145},{62,157,211,180},
                                {264,87,413,110},{264,122,413,145}};
    const int standard=active_subject==2 && exam.back_count==5 &&
                       memcmp(exam.back_boxes,demo,sizeof demo)==0;
    BackReading readings[3];
    unsigned glare[3]={0};
    if (model<0) {
        notice(NOTICE_MODEL,"BACK MODEL ERROR","CHECK OMRCNN.BIN",0);
        return 0;
    }
    for (int i=0;i<3;++i) {
        if (i) {
            /* Wait for release of the previous frozen camera frame before
             * asking the camera to freeze the next completed frame. */
            if (!wait_video(STAT_HELD,0,450) || !capture_aligned(back)) {
                notice(NOTICE_CAP_BACK,"BACK RETAKE","ALIGN / PRESS 2",0);
                return 0;
            }
            video_write(video_command & CMD_READ);
        }
        OmrIdentity id;
        if (omr_subject(back,&subject_layout)==(int)active_subject ||
            omr_identity(back,&subject_layout,&id,NULL)) {
            notice(NOTICE_WRONG_SIDE,"FRONT IS VISIBLE","CHECK SERVO",0);
            serial("BACK RETAKE: FRONT SIDE VISIBLE\r\n");
            return 0;
        }
        if (!standard) {
            (void)decode_back_frame(model,exam.back_boxes,answers+exam.front_count);
            log_back_answers();
            return 1;
        }
        BackReading *r=&readings[i];
        r->layout=omr_locate_math_back(back,r->boxes);
        if (r->layout==BACK_UNKNOWN) {
            notice(NOTICE_BACK_LAYOUT,"BACK TABLE ERROR","REALIGN / BTN 2",0);
            serial("BACK RETAKE: UNRECOGNIZED LAYOUT\r\n");
            return 0;
        }
        glare[i]=decode_back_frame(model,r->boxes,r->answers);
        if (!i) continue;
        int issue=omr_back_consensus(readings,i+1,answers+exam.front_count);
        if (!issue) {
            serial(r->layout==BACK_STOCK ? "BACK LAYOUT: STOCK 4+1\r\n" : "BACK LAYOUT: PDF 3+2\r\n");
            serial(i==1 ? "BACK CONFIRMED: 2 FRAMES\r\n" : "BACK CONFIRMED: 3 FRAMES\r\n");
            log_back_answers();
            return 1;
        }
        if (i==2) {
            if (issue<0) notice(NOTICE_MOTION,"CARD MOVING","RETRY BUTTON 2",0);
            else {
                unsigned bit=1U<<(issue-1);
                unsigned bright=((glare[0]&glare[1])|(glare[0]&glare[2])|(glare[1]&glare[2]))&bit;
                char line[80];
                snprintf(line,sizeof line,"BACK RETAKE Q%u FRAMES %d %d %d\r\n",
                         exam.front_count+(unsigned)issue,readings[0].answers[issue-1],
                         readings[1].answers[issue-1],readings[2].answers[issue-1]);
                serial(line);
                notice(bright?NOTICE_BACK_LIGHT:NOTICE_BACK_OCR,"BACK UNCLEAR","RETRY BUTTON 2",exam.front_count+issue);
            }
            serial(issue<0 ? "BACK RETAKE: UNSTABLE TABLE\r\n" : "BACK RETAKE: DIGIT DISAGREEMENT\r\n");
        }
    }
    return 0;
}

static int save_score(const OmrScore *score)
{
    char stamp[32];
    rtc_timestamp(stamp);
    const char printed_id[6] = {student_id[1], student_id[3], student_id[4],
                                student_id[6], student_id[7], '\0'};
    const char *name = strcmp(printed_id, named_student) == 0 ? student_name : "";
    if (!omr_storage_save(student_id, name, stamp, &active_identity,
                          active_subject, score->front+score->back, score->review!=0, &exam, answers, front, exam.back_count ? back : NULL))
        return 0;
    (void)omr_storage_summary(&totals);
    return 1;
}

static void finish_exam(void)
{
    const OmrScore score=omr_score_exam(&exam,answers,1);
    if (save_score(&score)) show_score(&score,1);
    else {
        notice(NOTICE_SAVE,"SAVE FAILED","CHECK SD CARD",0);
        serial("SAVE FAILED\r\n");
    }
}

int main(void)
{
    XUartPs_Config *uart_config = XUartPs_LookupConfig(XPAR_PS7_UART_1_DEVICE_ID);
    XIicPs_Config *rtc_config = XIicPs_LookupConfig(XPAR_PS7_I2C_0_DEVICE_ID);
    if (!uart_config || XUartPs_CfgInitialize(&uart, uart_config, uart_config->BaseAddress) != XST_SUCCESS ||
        XUartPs_SetBaudRate(&uart, 115200) != XST_SUCCESS)
        return 1;
    if (rtc_config && XIicPs_CfgInitialize(&rtc, rtc_config, rtc_config->BaseAddress) == XST_SUCCESS)
        rtc_ready = XIicPs_SetSClk(&rtc, 100000) == XST_SUCCESS;

    screen("OMR STARTUP", "INIT SD/CAMERA");
    sd_ready = omr_storage_open(&subject_layout, &totals);
    const int model_status = sd_ready ? omr_fpga_model_load_sd() : -1;
    Xil_Out32(SERVO, FRONT_PULSE_US);
    video_write(0);
    Xil_Out32(FND,0xffffffffU);
    if (!init_interrupt()) {
        notice(NOTICE_IRQ,"IRQ INIT ERROR","CHECK HARDWARE",0);
        return 1;
    }
    serial("OMR six-subject v3.4.4 / TRACKED OBJECTIVE ROW SPACING\r\n");
    if (sd_ready) {
        for (unsigned subject=1; subject<=6; ++subject) {
            OmrExam check;
            char line[64];
            if (omr_storage_load_subject(subject,&check))
                snprintf(line,sizeof line,"KEY S%02u FRONT=%u BACK=%u\r\n",
                         subject,check.front_count,check.back_count);
            else snprintf(line,sizeof line,"KEY ERROR S%02u\r\n",subject);
            serial(line);
        }
    } else serial("SD / KEY ERROR\r\n");
    serial("OMR: TOTAL <count>, ID <grade,class,number as 5 digits> <name>\r\n");
    if (model_status == 0)
        serial("BACK OCR FPGA: OMRCNN.BIN loaded\r\n");
    else if (model_status == 1)
        serial("BACK OCR ARM: OMRCNN.BIN absent\r\n");
    else if (sd_ready)
        serial("BACK OCR ERROR: check OMRCNN.BIN\r\n");

    State state = FRONT_IDLE;
    XTime until = after_ms(SETTLE_MS);
    int old_ready = -1;
    int old_camera_failed = -1;
    int camera_reported=0;
    unsigned last_pwm_us=~0U;
    for (;;) {
        update_countdown(state,until);
        uart_input(state == FRONT_IDLE);
        const u32 events = take_buttons();
        const u32 status = video_status();
        const unsigned pwm_us=(status >> 21)*2U;
        if (pwm_us != last_pwm_us) {
            char pulse[48];
            snprintf(pulse,sizeof pulse,"SERVO PWM OUTPUT %u us\r\n",pwm_us);
            serial(pulse);
            last_pwm_us=pwm_us;
        }
        if (!camera_reported && (status & STAT_CAMERA)) {
            serial("CAMERA FRAME OK\r\n");
            camera_reported=1;
        }
        const int camera_failed = (status & (STAT_CAMERA_NACK | STAT_CAMERA)) == STAT_CAMERA_NACK;
        const int aligned = (status & (STAT_CAMERA | STAT_ALIGNED)) ==
                             (STAT_CAMERA | STAT_ALIGNED);

        if (state==FRONT_RETRY || state==BACK_RETRY) {
            int rear=state==BACK_RETRY;
            u32 retry=rear ? BUTTON_BACK|BUTTON_CLEAR_CANCEL : BUTTON_FRONT;
            if (!passed(until) && !(events & retry)) continue;
            tft_view(0);
            state=rear ? BACK_ALIGN : FRONT_IDLE;
            old_ready=-1;
            until=after_ms(0);
        }
        if (state == FRONT_IDLE || state == BACK_ALIGN) {
            const int ready = aligned && passed(until);
            const u32 capture_button = state == FRONT_IDLE ? BUTTON_FRONT : BUTTON_BACK;
            if (ready != old_ready || camera_failed != old_camera_failed) {
                if (camera_failed)
                    notice(NOTICE_CAMERA,"CAMERA NO FRAME","CHECK CAMERA1",0);
                else if (state == BACK_ALIGN)
                    screen("BACK SIDE", ready ? "READY - PRESS 2" : "ALIGN IN BOX");
                else if (!sd_ready)
                    notice(NOTICE_SD,"SD / KEY ERROR","CHECK KEY.TXT",0);
                else
                    screen("FRONT SIDE", ready ? "READY - PRESS 1" : "ALIGN IN BOX");
                if (!camera_failed && sd_ready && ((video_command >> VIDEO_VIEW_SHIFT)&7U)==6)
                    tft_view(0);
                old_ready = ready;
                old_camera_failed = camera_failed;
            }

            if (state == FRONT_IDLE && (events & BUTTON_SUMMARY)) {
                if (sd_ready && omr_storage_summary(&totals)) {
                    char count[24];
                    if (expected_count) snprintf(count,sizeof count,"COUNT %u/%u",totals.graded,expected_count);
                    else snprintf(count,sizeof count,"COUNT %u",totals.graded);
                    screen("DATA SUMMARY", count);
                    dashboard_summary(&totals);
                    display_dashboard();
                    for (unsigned i=0;i<6;++i) {
                        char line[72];
                        snprintf(line,sizeof line,"SUMMARY S%02u N=%u SUM=%u\r\n",i+1,
                                 totals.count[i],totals.sum[i]);
                        serial(line);
                    }
                    snprintf(count, sizeof count, "POINTS %u", totals.total_points);
                    serial(count);
                    serial("\r\n");
                    state = SUMMARY;
                } else {
                    notice(NOTICE_SUMMARY,"SUMMARY FAILED","CHECK SD DATA",0);
                    state = ERROR;
                }
                until = after_ms(state == ERROR ? RESULT_DISPLAY_MS : SUMMARY_DISPLAY_MS);
            } else if (state == FRONT_IDLE && (events & BUTTON_CLEAR_CANCEL)) {
                if (sd_ready && omr_storage_clear()) {
                    totals = (OmrSummary){0};
                    screen("DATA RESET", "RECORDS CLEARED");
                    Xil_Out32(FND,0xffffffffU);
                    dashboard_cleared();
                    display_dashboard();
                    state = CLEARED;
                } else {
                    notice(NOTICE_CLEAR,"CLEAR FAILED","CHECK SD CARD",0);
                    state = ERROR;
                }
                until = after_ms(state == ERROR ? RESULT_DISPLAY_MS : 2200U);
            } else if (state == BACK_ALIGN && (events & BUTTON_CLEAR_CANCEL)) {
                Xil_Out32(FND,0xffffffffU);
                notice(NOTICE_CANCEL,"CANCELLED","RETURNING FRONT",0);
                state = ERROR;
                until = after_ms(1500);
            } else if ((events & capture_button) && ready && sd_ready) {
                const int front_side = state == FRONT_IDLE;
                if (capture_aligned(front_side ? front : back)) {
                    if (front_side) Xil_Out32(FND,0xffffffffU);
                    screen(front_side ? "FRONT CAPTURED" : "BACK CAPTURED", "PHOTO PREVIEW");
                    state = front_side ? FRONT_CAPTURED : BACK_CAPTURED;
                    until = after_ms(CAPTURE_DISPLAY_MS);
                } else {
                    notice(front_side?NOTICE_CAP_FRONT:NOTICE_CAP_BACK,"CAPTURE FAILED","REALIGN AND TRY",0);
                    state=front_side?FRONT_RETRY:BACK_RETRY;
                    until=after_ms(RESULT_DISPLAY_MS);
                }
                (void)take_buttons();
            }
        } else if (state == FRONT_CAPTURED || state == BACK_CAPTURED) {
            if (!passed(until))
                continue;

            video_write(video_command & CMD_READ);
            if (state == FRONT_CAPTURED) {
                const int subject = omr_subject(front, &subject_layout);
                char key_name[17], candidate_id[9] = "";
                OmrIdentity identity;
                OmrIdDiag id_diag;
                if (omr_identity(front, &subject_layout, &identity, &id_diag))
                    card_student_id(&identity, candidate_id);
                unsigned clipped=clipped_percent(front,(OmrBox){60,62,415,213});
                char light_line[48];
                snprintf(light_line,sizeof light_line,"FRONT CLIPPED %u%%\r\n",clipped);
                serial(light_line);
                if ((!candidate_id[0] || !omr_subject_supported(subject)) && clipped>=85) {
                    notice(NOTICE_BRIGHT,"CARD TOO BRIGHT","REDUCE GLARE",0);
                    serial("RETAKE: CARD TOO BRIGHT\r\n");
                } else if (!candidate_id[0]) {
                    report_identity(&id_diag);
                    KoreanNotice field = id_diag.error==OMR_ID_NO_TIMING ? NOTICE_TIMING :
                                        id_diag.error==OMR_ID_GRADE ? NOTICE_GRADE :
                                        id_diag.error==OMR_ID_CLASS ? NOTICE_CLASS : NOTICE_NUMBER;
                    notice(field,id_diag.error==OMR_ID_NO_TIMING ? "TIMING BAR ERROR" : "STUDENT ID ERROR",
                           id_error_hint(&id_diag),0);
                    serial("RETAKE: STUDENT ID / CHECK FILLED BUBBLES\r\n");
    
                } else if (!omr_subject_supported(subject)) {
                    notice(NOTICE_SUBJECT,"SUBJECT CODE ERR","USE 01-06 OR 10",0);
                    serial("RETAKE: SUBJECT CODE / CHECK BOTH DIGITS\r\n");
                } else if (!omr_storage_load_subject((unsigned)subject, &exam)) {
                    serial("RETAKE: SUBJECT KEY FILE ERROR\r\n");
                    snprintf(key_name, sizeof key_name, "KEY%02u.TXT", (unsigned)subject);
                    notice(NOTICE_KEY,"CHECK ANSWER KEY",key_name,0);
                } else if (!read_front_answers(&identity,(unsigned)subject)) {
                    serial("RETAKE: FRONT MARK LAYOUT\r\n");
                    notice(NOTICE_FRONT_MARK,"FRONT MARK ERROR","REALIGN AND TRY",0);
                } else {
                    active_identity = identity;
                    strcpy(student_id, candidate_id);
                    active_subject = (unsigned)subject;
                    snprintf(key_name,sizeof key_name,"GRADE %u",identity.grade);
                    serial(key_name);
                    serial("\r\n");
                    snprintf(key_name, sizeof key_name, "SUBJECT %02u", active_subject);
                    serial(key_name);
                    serial(" ");
                    serial(active_subject == OMR_TEST_SUBJECT ? "TEST" :
                           subject_names[active_subject - OMR_FIRST_SUBJECT]);
                    serial("\r\n");
                    if (exam.back_count) {
                        const OmrScore score=omr_score_exam(&exam,answers,0);
                        show_score(&score,0);
                        state=FRONT_RESULT;
                    } else {
                        finish_exam();
                        state=RESULT;
                    }
                    until = after_ms(RESULT_DISPLAY_MS);
                }
                if (state == FRONT_CAPTURED) {
                    state = FRONT_RETRY;
                    until = after_ms(RESULT_DISPLAY_MS);
                }
            } else {
                if (!scan_back(model_status)) {
                    state=BACK_RETRY;
                    until=after_ms(RESULT_DISPLAY_MS);
                    continue;
                }
                finish_exam();
                Xil_Out32(SERVO, FRONT_PULSE_US);
                state = RESULT;
                until = after_ms(RESULT_DISPLAY_MS);
            }
        } else if (state == FRONT_RESULT) {
            if (events & BUTTON_CLEAR_CANCEL) {
                Xil_Out32(FND,0xffffffffU);
                notice(NOTICE_CANCEL,"CANCELLED","RETURNING FRONT",0);
                state = ERROR;
                until = after_ms(1500);
            } else if (passed(until)) {
                tft_view(0);
                serial("SERVO REQUEST BACK 2400 us\r\n");
                Xil_Out32(SERVO, BACK_PULSE_US);
                until = after_ms(SETTLE_MS);
                state = BACK_ALIGN;
                old_ready = -1;
            }
        } else if (state == RESULT) {
            if (passed(until)) {
                student_id[0] = 0;
                tft_view(0);
                state = FRONT_IDLE;
                old_ready = -1;
            }
        } else if (passed(until)) {
            tft_view(0);
            Xil_Out32(SERVO, FRONT_PULSE_US);
            until = after_ms(SETTLE_MS);
            state = FRONT_IDLE;
            old_ready = -1;
        }

    }
}


