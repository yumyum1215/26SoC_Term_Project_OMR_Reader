#include "omr_grading.h"
#include "omr_digit_model.h"
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>

typedef struct { int x, y; } Point;

static int dark(const uint16_t *frame, int x, int y)
{
    const unsigned pixel = frame[y * OMR_WIDTH + x];
    const unsigned red = (pixel >> 11) & 31U;
    const unsigned green = (pixel >> 5) & 63U;
    const unsigned blue = pixel & 31U;
    return red * 2U + green + blue * 2U < 100U;
}

static int paper(const uint16_t *frame, int x, int y)
{
    const unsigned pixel = frame[y * OMR_WIDTH + x];
    return ((pixel >> 11) & 31U) >= 22U &&
           ((pixel >> 5) & 63U) >= 44U && (pixel & 31U) >= 22U;
}

static unsigned brightness(uint16_t pixel)
{
    return ((pixel >> 11) & 31U) * 2U + ((pixel >> 5) & 63U) + (pixel & 31U) * 2U;
}

static int ink_strength(const uint16_t *frame, int x, int y)
{
    const uint16_t *center = &frame[y * OMR_WIDTH + x];
    const unsigned value = brightness(center[0]);
    const unsigned left = brightness(center[-4]), right = brightness(center[4]);
    const unsigned surround = left < right ? left : right;
    const unsigned contrast = surround >= 145 ? 19 : (surround + 3) / 8;
    if (surround < 85 || value + contrast > surround)
        return 0;
    unsigned dense_contrast = surround > 130 ? surround / 5 : 26;
    return value + dense_contrast <= surround ? 2 : 1;
}

static int bar_ink(const uint16_t *frame, int x, int y)
{
    return ink_strength(frame,x,y) != 0;
}

/* Estimate the height of the densely printed timing strip in two windows.
 * Headings below the bars sometimes enter the wide search band on real cards. */
static int strip_height(const uint16_t *frame, int x0, int y0, int y1)
{
    int previous = 0, current = 0, best = 0, center = y0;
    for (int y = y0; y < y1; ++y) {
        int next = 0;
        for (int x = x0; x < x0 + 120; ++x)
            next += bar_ink(frame, x, y);
        int strength = previous + 2 * current + next;
        if (y >= y0 + 2 && strength > best) {
            center = y - 1;
            best = strength;
        }
        previous = current;
        current = next;
    }
    return center;
}

static int scan_timing_row(const uint16_t *frame, Point bars[27], int *pitch1000,
                           int band_start, int band_end, int refine)
{
    int count = 0, weight = 0, sum_x = 0, sum_y = 0, columns = 0;
    int left = 0, right = 0;
    if (refine) {
        left = strip_height(frame, 100, band_start, band_end);
        right = strip_height(frame, 292, band_start, band_end);
    }
    for (int x = 65; x <= 455; ++x) {
        int length = 0, best = 0, center = 0;
        if (x < 455) {
            int first = band_start, end = band_end;
            if (refine) {
                int y_line = left + (right - left) * (x - 160) / 192;
                if (y_line - 5 > first) first = y_line - 5;
                if (y_line + 6 < end) end = y_line + 6;
            }
            for (int y = first; y < end; ++y) {
                if (bar_ink(frame, x, y)) {
                    ++length;
                    if (length > best) {
                        best = length;
                        center = y - (length - 1) / 2;
                    }
                } else
                    length = 0;
            }
        }
        if (best >= 3 && best <= 13) {
            weight += best;
            sum_x += x * best;
            sum_y += center * best;
            ++columns;
        } else if (columns) {
            if (columns > 5 || count == 27)
                return 0;
            bars[count++] = (Point){(sum_x + weight / 2) / weight,
                                    (sum_y + weight / 2) / weight};
            weight = sum_x = sum_y = columns = 0;
        }
    }
    if (count != 27)
        return 0;

    /* Seven identification columns, then four groups of five answer columns. */
    const int pitch = (bars[26].x - bars[0].x) * 1000 / 30;
    if (pitch < 7000 || pitch > 14000)
        return 0;
    for (int i = 1; i < 27; ++i) {
        const int spacing = (bars[i].x - bars[i - 1].x) * 1000;
        const int group_start = i == 7 || i == 12 || i == 17 || i == 22;
        const int expected = group_start ? pitch * 2 : pitch;
        if (spacing < expected * 69 / 100 || spacing > expected * 133 / 100)
            return 0;
    }
    /* Fit the timing row using its median height to resist a noisy bar center. */
    int offsets[27];
    const int x_span = bars[26].x - bars[0].x;
    const int y_span = ((bars[24].y + bars[25].y + bars[26].y) -
                        (bars[1].y + bars[2].y + bars[3].y)) / 3;
    for (int i = 0; i < 27; ++i) {
        int value = bars[i].y - (bars[i].x - bars[0].x) * y_span / x_span;
        int j = i;
        while (j > 0 && offsets[j - 1] > value) {
            offsets[j] = offsets[j - 1];
            --j;
        }
        offsets[j] = value;
    }
    for (int i = 0; i < 27; ++i)
        bars[i].y = offsets[13] + (bars[i].x - bars[0].x) * y_span / x_span;
    *pitch1000 = pitch;
    return 1;
}

static int timing_row(const uint16_t *frame, Point bars[27], int *pitch1000)
{
    for (int top = 16; top < 92; ++top) {
        int white = 0;
        for (int x = 48; x < 320; x += 4)
            white += paper(frame, x, top);
        if (white >= 42) {
            int first = top > 23 ? top - 7 : 16;
            if (scan_timing_row(frame, bars, pitch1000, first, top + 22, 0) ||
                scan_timing_row(frame, bars, pitch1000, first, top + 22, 1))
                return 1;
            break;
        }
    }
    /* Use relative paper brightness when exposure or the black guide edge
     * obscures the top margin. Still require all 27 bars and their spacings. */
    unsigned histogram[188] = {0};
    for (int y = 96; y <= 144; y += 16)
        for (int x = 100; x <= 400; x += 4)
            ++histogram[brightness(frame[y * OMR_WIDTH + x])];
    unsigned count = 0, median = 0;
    while (median < 187 && (count += histogram[median]) < 152)
        ++median;
    if (median < 75)
        return 0;
    for (int top = 32; top < 92; ++top) {
        int paper_samples = 0;
        for (int x = 68; x < 340; x += 4)
            paper_samples += brightness(frame[top * OMR_WIDTH + x]) >= median * 85 / 100;
        if (paper_samples >= 48) {
            int first = top > 36 ? top - 4 : 32;
            for (int y = first; y <= top + 14; y += 4)
                if (scan_timing_row(frame, bars, pitch1000, y, y + 15, 1))
                    return 1;
            break;
        }
    }
    return 0;
}

static Point row_direction(const Point bars[27])
{
    Point direction = {0, 0};
    for (int col = 0; col < 5; ++col) {
        direction.x += bars[22 + col].x - bars[col].x;
        direction.y += bars[22 + col].y - bars[col].y;
    }
    return direction;
}

static int cell_ink(const uint16_t *frame, Point mark, Point direction,
                    const OmrLayout *layout, int pitch, int row)
{
    const int distance = (pitch * (layout->first_row_pitch +
                                     row * layout->row_step_pitch) + 500000) / 1000000;
    const int tilt = direction.y * distance;
    const int x = mark.x - (tilt + (tilt < 0 ? -direction.x : direction.x) / 2) / direction.x;
    const int y = mark.y + distance;
    if (x < 28 || x >= 452 || y < 20 || y >= 251)
        return -1;

    int ink = 0, dark_pixels = 0, solid_rows = 0;
    unsigned previous = 0;
    for (int dy = -4; dy <= 4; ++dy) {
        unsigned row_bits = 0;
        for (int dx = -2; dx <= 2; ++dx) {
            int strength = ink_strength(frame, x + dx, y + dy);
            ink += strength > 0;
            dark_pixels += strength == 2;
            if (strength) row_bits |= 1U << (dx+2);
        }
        unsigned common = previous & row_bits;
        solid_rows += (common & (common >> 1) & (common >> 2)) != 0;
        previous = row_bits;
    }
    /* A light pencil fill can still form a solid patch. The thin, pale
     * printed digits in unused ID bubbles should carry little weight. */
    if (ink >= 12 && solid_rows >= 2)
        return ink;
    return dark_pixels + (ink-dark_pixels)/3;
}

/* Estimate the vertical scale from the observed centers of filled answer
 * bubbles. The key is never consulted. Keep corrections under half a row
 * over the sampled grid, and keep the configured layout on sparse cards. */
static int grid_strength(const uint16_t *frame, const Point bars[27], Point direction,
                         const OmrLayout *layout, int pitch, int *marked)
{
    int strength = 0;
    *marked = 0;
    for (int i = 0; i < 15; ++i) {
        int best = 0;
        for (int c = 0; c < 5; ++c) {
            int ink = cell_ink(frame,bars[7+5*(i/10)+c],direction,layout,pitch,i%10);
            if (ink > best) best = ink;
        }
        if (best >= 10) {
            strength += best - 9;
            ++*marked;
        }
    }
    return strength;
}

static OmrLayout measured_layout(const uint16_t *frame, const Point bars[27],
                                 Point direction, OmrLayout layout, int pitch)
{
    int marks;
    const int baseline = grid_strength(frame,bars,direction,&layout,pitch,&marks);
    int best = baseline + 11;
    OmrLayout result = layout;
    for (int first = -90; first <= 90; first += 90) {
        for (int step = -60; step <= 60; step += 30) {
            if ((!first && !step) || abs(first + 9*step) > layout.row_step_pitch/2)
                continue;
            OmrLayout trial = {layout.first_row_pitch+first,layout.row_step_pitch+step};
            int score = grid_strength(frame,bars,direction,&trial,pitch,&marks);
            if (marks >= 5 && score > best) {
                best = score;
                result = trial;
            }
        }
    }
    return result;
}

static int choose_mark(int best, int second, int selected)
{
    /* The printed number inside an empty bubble can cover 6-8 pixels.
     * Keep competing fills and weak marks for review. */
    return best < 6 ? OMR_BLANK :
           (best < 9 || second >= 9 || (second >= 6 && second * 2 >= best) ||
            best - second < 5) ? OMR_REVIEW : selected;
}

static int metadata_digit(const uint16_t *frame, Point bar, Point direction,
                          const OmrLayout *layout, int pitch, int first, int last,
                          int ink_out[10])
{
    int best = 0, second = 0, selected = OMR_BLANK, outside = 0;
    for (int digit = first; digit <= last; ++digit) {
        const int ink = cell_ink(frame, bar, direction, layout, pitch, digit);
        if (ink_out)
            ink_out[digit] = ink;
        if (ink < 0) {
            outside = 1;
            continue;
        }
        if (ink > best) {
            second = best;
            best = ink;
            selected = digit;
        } else if (ink > second)
            second = ink;
    }
    return outside ? OMR_REVIEW : choose_mark(best, second, selected);
}

int omr_identity(const uint16_t *frame, const OmrLayout *layout, OmrIdentity *identity,
                 OmrIdDiag *diag)
{
    OmrIdDiag local;
    OmrIdDiag *d = diag ? diag : &local;
    for (int column = 0; column < 5; ++column) {
        d->value[column] = OMR_BLANK;
        for (int row = 0; row < 10; ++row)
            d->ink[column][row] = -1;
    }

    Point bars[27];
    int pitch;
    if (!timing_row(frame, bars, &pitch)) {
        d->error = OMR_ID_NO_TIMING;
        return 0;
    }
    const Point direction = row_direction(bars);
    const OmrLayout calibrated = measured_layout(frame,bars,direction,*layout,pitch);
    /*
     * Read only the printed bubbles. Below class tens 0-2 sits the printed
     * absence box (공결, 병결, ...), whose text was read as extra marks.
     * Grade prints 1-3 and number tens 0-7.
     */
    /* Older 40-question stock has a wide left panel; the six new PDF
     * forms start the timing row about four pitches from the paper edge.
     * Sample six pitches left to distinguish the two printed ID layouts. */
    const int probe_x = bars[0].x - (6*pitch + 500)/1000;
    const int probe_y = bars[0].y + (pitch+500)/1000;
    const unsigned local_paper = brightness(frame[probe_y * OMR_WIDTH + bars[0].x]);
    int paper_votes = 0;
    if (probe_x >= 27 && probe_x <= 452)
        for (int dx=-2; dx<=2; ++dx)
            for (int dy=-2; dy<=2; ++dy)
                paper_votes += brightness(frame[(probe_y+dy)*OMR_WIDTH+probe_x+dx]) >=
                               (local_paper > 100 ? local_paper * 85 / 100 : 85);
    const int wide_left_panel = paper_votes >= 13;
    const int last_row[5] = {3, wide_left_panel ? 2 : 9, 9, wide_left_panel ? 7 : 9, 9};
    for (int column = 0; column < 5; ++column)
        d->value[column] = metadata_digit(frame, bars[column], direction, &calibrated, pitch,
                                          column == 0 ? 1 : 0, last_row[column],
                                          d->ink[column]);

    if (d->value[0] < 1) {
        d->error = OMR_ID_GRADE;
        return 0;
    }
    if (d->value[1] < 0 || d->value[2] < 0 || 10 * d->value[1] + d->value[2] == 0) {
        d->error = OMR_ID_CLASS;
        return 0;
    }
    if (d->value[3] < 0 || d->value[4] < 0 || 10 * d->value[3] + d->value[4] == 0) {
        d->error = OMR_ID_NUMBER;
        return 0;
    }

    d->error = OMR_ID_OK;
    *identity = (OmrIdentity){(unsigned)d->value[0],
                              (unsigned)(10 * d->value[1] + d->value[2]),
                              (unsigned)(10 * d->value[3] + d->value[4])};
    return 1;
}

int omr_subject(const uint16_t *frame, const OmrLayout *layout)
{
    Point bars[27];
    int pitch, code = 0;
    if (!timing_row(frame, bars, &pitch))
        return OMR_REVIEW;
    const Point direction = row_direction(bars);

    const OmrLayout calibrated = measured_layout(frame,bars,direction,*layout,pitch);
    for (int column = 5; column <= 6; ++column) {
        const int digit = metadata_digit(frame, bars[column], direction, &calibrated, pitch, 0, 9, NULL);
        if (digit < 0)
            return digit;
        code = code * 10 + digit;
    }
    return code;
}
int omr_front(const uint16_t *frame, const OmrLayout *layout,
              unsigned count, int *answers)
{
    Point bars[27];
    int pitch;
    if (!timing_row(frame, bars, &pitch))
        return 0;
    const Point direction = row_direction(bars);

    if (count == 0 || count > OMR_MAX_ANSWERS) return 0;
    const OmrLayout calibrated = measured_layout(frame,bars,direction,*layout,pitch);
    for (unsigned row = 0; row < count; ++row) {
        int best = 0, second = 0, selected = OMR_BLANK;
        for (int col = 0; col < 5; ++col) {
            const int ink = cell_ink(frame, bars[7 + 5*(row/10) + col], direction, &calibrated, pitch, row%10);
            if (ink < 0)
                return 0;
            if (ink > best) {
                second = best;
                best = ink;
                selected = col + 1;
            } else if (ink > second)
                second = ink;
        }
        answers[row] = choose_mark(best, second, selected);
    }
    return 1;
}
/* Long ink rules enclosing the two tables distinguish the 40-question card
 * from the demo PDF. Scores are local green-channel contrast per sample. */
static int table_rule(const uint16_t *frame, int horizontal, int first, int last,
                      int across_first, int across_last)
{
    int best = 0, coordinate = -1;
    for (int pos = first; pos <= last; ++pos) {
        int score = 0;
        for (int along = across_first; along < across_last; along += 2) {
            int index = horizontal ? pos * OMR_WIDTH + along : along * OMR_WIDTH + pos;
            int delta = horizontal ? 3 * OMR_WIDTH : 3;
            int before = (frame[index-delta] >> 5) & 63;
            int after = (frame[index+delta] >> 5) & 63;
            score += (before < after ? before : after) - ((frame[index] >> 5) & 63);
        }
        if (score > best) {
            best = score;
            coordinate = pos;
        }
    }
    return best >= across_last - across_first ? coordinate : -1;
}

int omr_stock_back_boxes(const uint16_t *frame, OmrBox boxes[5])
{
    int top[2], bottom[2];
    for (int side = 0; side < 2; ++side) {
        int x = side ? 275 : 80;
        top[side] = table_rule(frame, 1, 54, 96, x, x+96);
        bottom[side] = table_rule(frame, 1, 174, 225, x, x+96);
        if (top[side] < 0 || bottom[side]-top[side] < 105 ||
            bottom[side]-top[side] > 165)
            return 0;
    }
    /* The two samples are 195 pixels apart. Allow camera tilt and modest
     * keystone while requiring both tables to span consistent heights. */
    if (abs(top[0]-top[1]) > 18 || abs(bottom[0]-bottom[1]) > 18 ||
        abs((bottom[0]-top[0])-(bottom[1]-top[1])) > 14)
        return 0;
    int middle = table_rule(frame, 0, 216, 268, top[0]+18, bottom[0]-10);
    int right = table_rule(frame, 0, 396, 447, top[1]+18, bottom[1]-10);
    if (middle < 0 || right < 0 || right-middle < 152 || right-middle > 215)
        return 0;
    int width = right-middle;
    for (int i=0; i<5; ++i) {
        int side = i==4, row = side ? 0 : i;
        int height = bottom[side]-top[side];
        int y = top[side] + ((19+23*row)*height+50)/100;
        int left = side ? middle : middle-width;
        boxes[i] = (OmrBox){left+width/6, y-height/18, left+width*9/10, y+height/18+1};
    }
    return 1;
}

static int classify_digit(const uint8_t input[64])
{
    int32_t scores[10];
    for (int digit = 0; digit < 10; ++digit)
        scores[digit] = dense_bias[digit];

    for (int y = 0; y < 6; ++y) {
        for (int x = 0; x < 6; ++x) {
            for (int filter = 0; filter < 8; ++filter) {
                int32_t value = conv_bias[filter];
                for (int ky = 0; ky < 3; ++ky)
                    for (int kx = 0; kx < 3; ++kx)
                        value += input[(y + ky) * 8 + x + kx] *
                                 conv_weight[(ky * 3 + kx) * 8 + filter];
                if (value <= 0)
                    continue;
                const int feature = (y * 6 + x) * 8 + filter;
                for (int digit = 0; digit < 10; ++digit)
                    scores[digit] += value * dense_weight[feature * 10 + digit];
            }
        }
    }

    int32_t best = INT32_MIN, second = INT32_MIN;
    int result = OMR_REVIEW;
    for (int digit = 0; digit < 10; ++digit) {
        if (scores[digit] > best) {
            second = best;
            best = scores[digit];
            result = digit;
        } else if (scores[digit] > second)
            second = scores[digit];
    }
    /* Logit difference of 1.0 at the model's integer scale. */
    return best - second >= 131072 ? result : OMR_REVIEW;
}

static int match_digit(const uint16_t *frame, int left, int right, int top, int bottom)
{
    uint8_t normalized[64];
    const int w = right - left, h = bottom - top;
    if (w < 2 || h < 8 || w > h * 2)
        return OMR_REVIEW;

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int ink = 0, area = 0;
            for (int y = top + row * h / 8; y < top + ((row + 1) * h + 7) / 8; ++y)
                for (int x = left + col * w / 8; x < left + ((col + 1) * w + 7) / 8; ++x) {
                    ink += dark(frame, x, y);
                    ++area;
                }
            normalized[row * 8 + col] = (uint8_t)((ink * 16 + area / 2) / area);
        }
    }
    return classify_digit(normalized);
}
static int read_number(const uint16_t *frame, OmrBox box)
{
    const int top = box.top, bottom = box.bottom;
    int value = 0, digits = 0, start = -1;
    for (int x = box.left; x <= box.right; ++x) {
        int ink = 0;
        if (x < box.right)
            for (int y = top; y < bottom; ++y)
                ink += dark(frame, x, y);
        if (ink > 1 && start < 0)
            start = x;
        if (ink > 1 || start < 0)
            continue;

        int first = bottom, last = top;
        for (int xx = start; xx < x; ++xx)
            for (int y = top; y < bottom; ++y)
                if (dark(frame, xx, y)) {
                    if (y < first) first = y;
                    if (y + 1 > last) last = y + 1;
                }
        const int digit = match_digit(frame, start, x, first, last);
        if (digit < 0 || ++digits > 3)
            return OMR_REVIEW;
        value = value * 10 + digit;
        start = -1;
    }
    return digits == 0 ? OMR_BLANK : value == 0 ? OMR_REVIEW : value;
}

void omr_back(const uint16_t *frame, const OmrBox *boxes, unsigned count, int *answers)
{
    for (unsigned i=0; i<count; ++i) answers[i] = read_number(frame, boxes[i]);
}



