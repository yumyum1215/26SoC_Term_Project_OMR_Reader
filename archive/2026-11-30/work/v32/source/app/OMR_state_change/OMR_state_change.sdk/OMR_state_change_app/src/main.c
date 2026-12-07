#include "omr_grading.h"
#include "omr_fpga_back.h"
#include "omr_storage.h"
#include "omr_display.h"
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
#define VIDEO_GRAPH_VIEW 5U
#define GRAPH_DISPLAY_MS 14000U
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

typedef enum { FRONT_IDLE, FRONT_CAPTURED, FRONT_RESULT, BACK_ALIGN, BACK_CAPTURED, RESULT, SUMMARY, CLEARED, ERROR } State;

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

static u32 bcd4(unsigned value)
{
    u32 bcd = 0;
    for (unsigned i = 0; i < 4; ++i) {
        bcd |= (u32)(value % 10U) << (i * 4U);
        value /= 10U;
    }
    return bcd;
}

static void summary_digits(void)
{
    Xil_Out32(FND, (bcd4(expected_count) << 16) | bcd4(totals.graded));
}

static void video_write(u32 command)
{
    video_command = command;
    Xil_Out32(VIDEO, command);
}

static void tft_view(unsigned view)
{
    video_write((video_command & CMD_READ) | ((u32)view << VIDEO_VIEW_SHIFT));
}

static void display_dashboard(void)
{
    const u32 command=(video_command & CMD_READ) | (6U<<VIDEO_VIEW_SHIFT);
    for (unsigned i=0; i<sizeof dashboard_pixels; ++i)
        Xil_Out32(VIDEO,command | (1U<<27) | (i<<8) | dashboard_pixels[i]);
    video_write(command);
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
                    summary_digits();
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

static void show_score(const char *id, const char *stage, unsigned score)
{
    char score_line[17];
    snprintf(score_line, sizeof score_line, "%s %u", stage, score);
    screen(id, score_line);
    serial(score_line);
    serial("\r\n");
    Xil_Out32(FND, bcd4(score));
    dashboard_score(active_subject,&exam,answers,strcmp(stage,"TOTAL")==0,0);
    display_dashboard();
}

static void read_back_answers(int model_status)
{
    char decoded[OMR_MAX_BACK][4] = {{0}};
    unsigned subtotal = 0, maximum = 0;
    OmrBox stock[5];
    const OmrBox *boxes = exam.back_boxes;
    /* Preserve custom ROI settings. Only the standard math key uses the
     * auto-detected legacy alternative to its three-left/two-right layout. */
    static const OmrBox demo[5] = {{62,87,211,110},{62,122,211,145},{62,157,211,180},
                                  {264,87,413,110},{264,122,413,145}};
    if (active_subject==2 && exam.back_count==5 && !memcmp(boxes,demo,sizeof demo) &&
        omr_stock_back_boxes(back,stock)) {
        boxes=stock;
        serial("BACK LAYOUT: STOCK 4 LEFT / 1 RIGHT\r\n");
    }
    if (model_status == 1)
        omr_back(back, boxes, exam.back_count, answers + exam.front_count);

    for (unsigned i = 0; i < exam.back_count; ++i) {
        const unsigned index = exam.front_count + i;
        if (model_status == 0)
            answers[index] = omr_fpga_read_answer(back, &boxes[i], decoded[i]);
        else if (model_status < 0)
            answers[index] = OMR_REVIEW;

        if (answers[index]==OMR_BLANK && clipped_percent(back,boxes[i])>=98) {
            serial("BACK GLARE: check lighting and rescan\r\n");
            answers[index]=OMR_REVIEW;
        }
        const int answer = answers[index];
        char value[16], line[96];
        if (answer == OMR_REVIEW)
            strcpy(value, "REVIEW");
        else if (answer == OMR_BLANK)
            strcpy(value, "BLANK");
        else if (decoded[i][0])
            strcpy(value, decoded[i]);
        else
            snprintf(value, sizeof value, "%d", answer);
        const unsigned points = answer == exam.key[index] ? exam.points[index] : 0;
        subtotal += points;
        maximum += exam.points[index];
        snprintf(line, sizeof line, "BACK Q%u %s READ=%s KEY=%d POINTS=%u/%u\r\n",
                 i + 1, model_status == 0 ? "FPGA" : model_status == 1 ? "ARM" : "MODEL_ERROR",
                 value, exam.key[index], points, exam.points[index]);
        serial(line);
    }
    char line[64];
    snprintf(line, sizeof line, "BACK SUBTOTAL %u/%u\r\n", subtotal, maximum);
    serial(line);
}

static int save_score(unsigned *score)
{
    char stamp[32];
    *score = 0;
    int review = 0;
    for (unsigned i = 0; i < exam.front_count+exam.back_count; ++i) {
        if (answers[i] == OMR_REVIEW)
            review = 1;
        if (answers[i] == exam.key[i])
            *score += exam.points[i];
    }
    rtc_timestamp(stamp);
    const char printed_id[6] = {student_id[1], student_id[3], student_id[4],
                                student_id[6], student_id[7], '\0'};
    const char *name = strcmp(printed_id, named_student) == 0 ? student_name : "";
    if (!omr_storage_save(student_id, name, stamp, &active_identity,
                          active_subject, *score, review, &exam, answers, front, exam.back_count ? back : NULL))
        return 0;
    (void)omr_storage_summary(&totals);
    return review ? -1 : 1;
}

static void finish_exam(void)
{
    unsigned score;
    int saved=save_score(&score);
    if (saved==1) show_score(student_id,"TOTAL",score);
    else if (saved<0) {
        screen("REVIEW ANSWERS","CHECK MARKS");
        dashboard_score(active_subject,&exam,answers,1,1);
        display_dashboard();
        serial("REVIEW ANSWERS\r\n");
    } else {
        screen("SAVE FAILED","CHECK SD CARD"); tft_view(4);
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
    summary_digits();
    if (!init_interrupt()) {
        screen("IRQ INIT ERROR", "CHECK HARDWARE");
        return 1;
    }
    serial("OMR six-subject v3.2.5 / GUIDE MASK / STOCK TABLE\r\n");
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

        if (state == FRONT_IDLE || state == BACK_ALIGN) {
            const int ready = aligned && passed(until);
            const u32 capture_button = state == FRONT_IDLE ? BUTTON_FRONT : BUTTON_BACK;
            if (ready != old_ready || camera_failed != old_camera_failed) {
                if (camera_failed)
                    screen("CAMERA NO FRAME", "CHECK CAMERA1");
                else if (state == BACK_ALIGN)
                    screen("BACK SIDE", ready ? "READY - PRESS 2" : "ALIGN IN BOX");
                else if (!sd_ready)
                    screen("SD / KEY ERROR", "CHECK KEY.TXT");
                else
                    screen("FRONT SIDE", ready ? "READY - PRESS 1" : "ALIGN IN BOX");
                old_ready = ready;
                old_camera_failed = camera_failed;
            }

            if (state == FRONT_IDLE && (events & BUTTON_SUMMARY)) {
                if (sd_ready && omr_storage_summary(&totals)) {
                    char count[24];
                    snprintf(count, sizeof count, "COUNT %u", totals.graded);
                    screen("DATA SUMMARY", count);
                    summary_digits();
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
                    screen("SUMMARY FAILED", "CHECK SD DATA");
                    state = ERROR;
                }
                until = after_ms(state == ERROR ? RESULT_DISPLAY_MS : GRAPH_DISPLAY_MS);
            } else if (state == FRONT_IDLE && (events & BUTTON_CLEAR_CANCEL)) {
                if (sd_ready && omr_storage_clear()) {
                    totals = (OmrSummary){0};
                    screen("DATA RESET", "RECORDS CLEARED");
                    summary_digits();
                    tft_view(3);
                    state = CLEARED;
                } else {
                    screen("CLEAR FAILED", "CHECK SD CARD");
                    state = ERROR;
                }
                until = after_ms(state == ERROR ? RESULT_DISPLAY_MS : 2200U);
            } else if (state == BACK_ALIGN && (events & BUTTON_CLEAR_CANCEL)) {
                screen("CANCELLED", "RETURNING FRONT");
                state = ERROR;
                until = after_ms(1500);
            } else if ((events & capture_button) && ready && sd_ready) {
                const int front_side = state == FRONT_IDLE;
                if (capture_aligned(front_side ? front : back)) {
                    screen(front_side ? "FRONT CAPTURED" : "BACK CAPTURED", "PHOTO PREVIEW");
                    state = front_side ? FRONT_CAPTURED : BACK_CAPTURED;
                    until = after_ms(CAPTURE_DISPLAY_MS);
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
                    screen("CARD TOO BRIGHT","REDUCE GLARE");
                    serial("RETAKE: CARD TOO BRIGHT\r\n");
                } else if (!candidate_id[0]) {
                    report_identity(&id_diag);
                    screen(id_diag.error == OMR_ID_NO_TIMING ? "TIMING BAR ERROR" : "STUDENT ID ERROR",
                           id_error_hint(&id_diag));
                    serial("RETAKE: STUDENT ID / CHECK FILLED BUBBLES\r\n");
    
                } else if (!omr_subject_supported(subject)) {
                    screen("SUBJECT CODE ERR", "USE 01-06 OR 10");
                    serial("RETAKE: SUBJECT CODE / CHECK BOTH DIGITS\r\n");
                } else if (!omr_storage_load_subject((unsigned)subject, &exam)) {
                    serial("RETAKE: SUBJECT KEY FILE ERROR\r\n");
                    snprintf(key_name, sizeof key_name, "KEY%02u.TXT", (unsigned)subject);
                    screen("CHECK ANSWER KEY", key_name);
                } else if (!omr_front(front, &exam.layout, exam.front_count, answers)) {
                    serial("RETAKE: FRONT MARK LAYOUT\r\n");
                    screen("FRONT MARK ERROR", "REALIGN AND TRY");
                } else {
                    active_identity = identity;
                    strcpy(student_id, candidate_id);
                    active_subject = (unsigned)subject;
                    snprintf(key_name, sizeof key_name, "SUBJECT %02u", active_subject);
                    serial(key_name);
                    serial(" ");
                    serial(active_subject == OMR_TEST_SUBJECT ? "TEST" :
                           subject_names[active_subject - OMR_FIRST_SUBJECT]);
                    serial("\r\n");
                    unsigned score = 0;
                    for (unsigned i = 0; i < exam.front_count; ++i) {
                        if (answers[i] == exam.key[i])
                            score += exam.points[i];
                    }
                    if (exam.back_count) {
                        show_score(student_id,"FRONT",score);
                        state=FRONT_RESULT;
                    } else {
                        finish_exam();
                        state=RESULT;
                    }
                    until = after_ms(RESULT_DISPLAY_MS);
                }
                if (state == FRONT_CAPTURED) {
                    state = ERROR;
                    until = after_ms(RESULT_DISPLAY_MS);
                }
            } else {
                OmrIdentity still_front;
                if (omr_subject(back,&subject_layout)==(int)active_subject ||
                    omr_identity(back,&subject_layout,&still_front,NULL)) {
                    serial("BACK RETAKE: FRONT SIDE VISIBLE / CHECK SERVO\r\n");
                    screen("FRONT IS VISIBLE","CHECK SERVO");
                    state=BACK_ALIGN;
                    until=after_ms(1800);
                    old_ready=0;
                    old_camera_failed=camera_failed;
                    continue;
                }
                read_back_answers(model_status);
                finish_exam();
                Xil_Out32(SERVO, FRONT_PULSE_US);
                state = RESULT;
                until = after_ms(RESULT_DISPLAY_MS);
            }
        } else if (state == FRONT_RESULT) {
            if (events & BUTTON_CLEAR_CANCEL) {
                screen("CANCELLED", "RETURNING FRONT");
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
                summary_digits();
            }
        } else if (passed(until)) {
            tft_view(0);
            Xil_Out32(SERVO, FRONT_PULSE_US);
            until = after_ms(SETTLE_MS);
            state = FRONT_IDLE;
            old_ready = -1;
            summary_digits();
        }
        if (state == ERROR && (video_command >> VIDEO_VIEW_SHIFT) != 4U)
            tft_view(4);
    }
}


