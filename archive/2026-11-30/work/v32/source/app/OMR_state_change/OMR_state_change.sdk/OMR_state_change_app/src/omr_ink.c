#include "omr_ink.h"
#include <string.h>

enum { WIDTH = 128, HEIGHT = 32, DIGIT_HEIGHT = 22, GAP = 6, MAX_GROUPS = 3 };
typedef struct {
    int left, right, top, bottom, width;
    unsigned label, contrast;
} Glyph;

/* Scratch space in DDR. Capture and recognition run synchronously. */
static uint8_t ink[OMR_WIDTH * OMR_HEIGHT], tags[OMR_WIDTH * OMR_HEIGHT];
static unsigned queue[OMR_WIDTH * OMR_HEIGHT];

static unsigned percentile(const unsigned bins[64], unsigned target)
{
    unsigned count=0;
    for (unsigned i=0; i<64; ++i) {
        count += bins[i];
        if (count >= target) return i;
    }
    return 63;
}

static unsigned component(int start, int w, int h, Glyph *g)
{
    unsigned histogram[64] = {0}, count = 1;
    queue[0] = (unsigned)start;
    tags[start] = g->label;
    g->left = g->right = start % w;
    g->top = g->bottom = start / w;
    for (unsigned head=0; head<count; ++head) {
        int pos=(int)queue[head], y=pos/w, x=pos%w;
        if (x < g->left) g->left=x;
        if (x > g->right) g->right=x;
        if (y < g->top) g->top=y;
        if (y > g->bottom) g->bottom=y;
        ++histogram[ink[pos]];
        for (int dy=-1; dy<=1; ++dy) {
            if (y+dy<0 || y+dy>=h) continue;
            for (int dx=-1; dx<=1; ++dx) {
                if (x+dx<0 || x+dx>=w) continue;
                int next=pos+dy*w+dx;
                if (ink[next] && !tags[next]) {
                    tags[next]=g->label;
                    queue[count++]=(unsigned)next;
                }
            }
        }
    }
    g->contrast=percentile(histogram,(count*3+3)/4);
    return count;
}

static unsigned sample(const Glyph *g, int pos)
{
    if (tags[pos] != g->label) return 0;
    unsigned value=255U*ink[pos]/g->contrast;
    return value>255 ? 255 : value;
}

/* Map output pixel centers to source pixel centers in Q8 fixed point. */
static int coordinate(int out, int from, int to)
{
    int q=(2*out+1)*from*128/to-128;
    if (q<0) return 0;
    return q>(from-1)*256 ? (from-1)*256 : q;
}

static void draw(const Glyph *g, int stride, int left, uint8_t *image)
{
    int w=g->right-g->left+1, h=g->bottom-g->top+1;
    for (int y=0; y<DIGIT_HEIGHT; ++y) {
        int sy=coordinate(y,h,DIGIT_HEIGHT), iy=sy/256, fy=sy%256;
        int row=(g->top+iy)*stride+g->left;
        int next=iy+1<h ? row+stride : row;
        for (int x=0; x<g->width; ++x) {
            int sx=coordinate(x,w,g->width), ix=sx/256, fx=sx%256;
            int j=ix+1<w ? ix+1 : ix;
            unsigned a=(256-fx)*sample(g,row+ix)+fx*sample(g,row+j);
            unsigned b=(256-fx)*sample(g,next+ix)+fx*sample(g,next+j);
            image[(y+(HEIGHT-DIGIT_HEIGHT)/2)*WIDTH+left+x]=(a*(256-fy)+b*fy+32768)/65536;
        }
    }
}

int omr_prepare_digits(const uint16_t *frame, const OmrBox *box, uint8_t image[OMR_ACCEL_PIXELS])
{
    return omr_prepare_digits_at_contrast(frame,box,9,image);
}

int omr_prepare_digits_at_contrast(const uint16_t *frame, const OmrBox *box,
                                   unsigned contrast, uint8_t image[OMR_ACCEL_PIXELS])
{
    if (!frame || !box || !image || box->left<0 || box->right>OMR_WIDTH ||
        box->top<0 || box->bottom>OMR_HEIGHT || box->left>=box->right || box->top>=box->bottom)
        return -1;
    int margin=(box->bottom-box->top)/2;
    if (margin>10) margin=10;
    int top=box->top>margin ? box->top-margin : 0;
    int bottom=box->bottom+margin<OMR_HEIGHT ? box->bottom+margin : OMR_HEIGHT;
    int w=box->right-box->left, h=bottom-top;
    unsigned bins[64]={0};
    for (int y=0; y<h; ++y)
        for (int x=0; x<w; ++x) {
            unsigned green=(frame[(top+y)*OMR_WIDTH+box->left+x]>>5)&63;
            ink[y*w+x]=(uint8_t)green;
            ++bins[green];
        }
    unsigned paper=percentile(bins,(9*w*h+9)/10);
    for (int i=0; i<w*h; ++i)
        ink[i]=paper>=ink[i]+contrast ? (uint8_t)(paper-ink[i]) : 0;
    memset(tags,0,(size_t)(w*h));
    memset(image,0,OMR_ACCEL_PIXELS);
    Glyph glyphs[MAX_GROUPS];
    int n=0, span=0;
    for (int i=0; i<w*h; ++i) {
        if (!ink[i] || tags[i]) continue;
        Glyph g={0};
        g.label=(unsigned)n+1;
        unsigned count=component(i,w,h,&g);
        int height=g.bottom-g.top+1;
        if (count<6 || height<5 || top+g.bottom<box->top || top+g.top>=box->bottom) {
            for (unsigned j=0; j<count; ++j) tags[queue[j]]=255;
            continue;
        }
        if (n==MAX_GROUPS || !g.top || g.bottom==h-1 || !g.left || g.right==w-1) return -1;
        g.width=((g.right-g.left+1)*DIGIT_HEIGHT+height/2)/height;
        if (g.width<2) g.width=2;
        span+=g.width+(n ? GAP : 0);
        if (span>WIDTH-8) return -1;
        int index=n++;
        while (index>0 && glyphs[index-1].left>g.left) {
            glyphs[index]=glyphs[index-1];
            --index;
        }
        glyphs[index]=g;
    }
    int x=(WIDTH-span)/2;
    for (int i=0; i<n; ++i) {
        draw(&glyphs[i],w,x,image);
        x+=glyphs[i].width+GAP;
    }
    return n;
}
