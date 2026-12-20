#include "omr_back_layout.h"
#include <stdlib.h>

typedef struct { float slope, intercept; } Line;
typedef struct { float x, y; } Vertex;

static int green(const uint16_t *frame, int x, int y)
{
    return (frame[y*OMR_WIDTH+x] >> 5) & 63;
}

/* Follow a printed rule over four spans. Short pen strokes should not win
 * the search merely by having higher contrast in one of the spans. */
static int find_rule(const uint16_t *frame, int horizontal, int along, int end,
                     int low, int high, Line *line)
{
    float best=1.3f;
    int found=0, samples=(end-along+2)/3;
    int middle=along+(samples-1)*3/2;
    for (int slope=-144; slope<=144; slope+=9) {
        int offsets[90];
        for (int i=0; i<samples; ++i) {
            int product=slope*(along+3*i-middle);
            offsets[i]=(product+(product<0 ? -512 : 512))/1024;
        }
        for (int pos=low; pos<=high; ++pos) {
            int sums[4]={0}, sizes[4]={0};
            for (int i=0; i<samples; ++i) {
                int a=along+3*i, v=pos+offsets[i];
                int index=horizontal ? v*OMR_WIDTH+a : a*OMR_WIDTH+v;
                int d=horizontal ? 3*OMR_WIDTH : 3;
                int before=(frame[index-d]>>5)&63, after=(frame[index+d]>>5)&63;
                sums[4*i/samples]+=(before<after ? before : after)-((frame[index]>>5)&63);
                ++sizes[4*i/samples];
            }
            float total=0, min=64, max=-64;
            for (int i=0;i<4;++i) {
                float mean=(float)sums[i]/sizes[i];
                total+=mean;
                if (mean<min) min=mean;
                if (mean>max) max=mean;
            }
            float score=.3f*(total-min-max)+.4f*min;
            if (score>best) {
                best=score;
                line->slope=(float)slope/1024;
                line->intercept=pos-line->slope*middle;
                found=1;
            }
        }
    }
    return found;
}

static Vertex intersect(Line h, Line v)
{
    float x=(v.slope*h.intercept+v.intercept)/(1-v.slope*h.slope);
    return (Vertex){x,h.slope*x+h.intercept};
}

static Vertex interpolate(Vertex a, Vertex b, float t)
{
    return (Vertex){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)};
}

static int enclose(const Vertex v[4], OmrBox *b)
{
    float x0=v[0].x,x1=x0,y0=v[0].y,y1=y0;
    for (int j=1;j<4;++j) {
        if (v[j].x<x0) x0=v[j].x;
        if (v[j].x>x1) x1=v[j].x;
        if (v[j].y<y0) y0=v[j].y;
        if (v[j].y>y1) y1=v[j].y;
    }
    if (x0<24 || x1>456 || y0<32 || y1>240) return 0;
    *b=(OmrBox){(int)x0,(int)y0,(int)x1+(x1>(int)x1),(int)y1+(y1>(int)y1)};
    return 1;
}

static int tilted_stock_boxes(const uint16_t *frame, OmrBox boxes[5])
{
    Line top,bottom,vertical[3];
    if (!find_rule(frame,1,104,358,46,106,&top) ||
        !find_rule(frame,1,104,358,169,226,&bottom) ||
        !find_rule(frame,0,94,182,41,89,&vertical[0]) ||
        !find_rule(frame,0,94,182,207,271,&vertical[1]) ||
        !find_rule(frame,0,94,182,387,448,&vertical[2])) return 0;
    Vertex upper[3],lower[3];
    for (int j=0;j<3;++j) {
        upper[j]=intersect(top,vertical[j]); lower[j]=intersect(bottom,vertical[j]);
        float h=lower[j].y-upper[j].y;
        if (h<103 || h>169) return 0;
        if (j && (upper[j].x-upper[j-1].x<144 || lower[j].x-lower[j-1].x<144 ||
                  upper[j].x-upper[j-1].x>219 || lower[j].x-lower[j-1].x>219)) return 0;
    }
    for (int i=0;i<5;++i) {
        int col=i==4;
        float row=.19f+.23f*(col?0:i);
        Vertex corners[4];
        for (int k=0;k<4;++k) {
            float u=(k&1)?166.f/185:30.f/185;
            float v=row+((k&2)?8.f:-7.f)/132;
            corners[k]=interpolate(interpolate(upper[col],upper[col+1],u),
                                   interpolate(lower[col],lower[col+1],u),v);
        }
        if (!enclose(corners,&boxes[i])) return 0;
    }
    return 1;
}

typedef struct { int x,y,w,h; const signed char *weights; int energy; } Patch;
#include "omr_pdf_anchors.h"

/* Match the existing PDF's printed title and question numbers. A failed
 * stock search alone never identifies the PDF. */
static int locate_patch(const uint16_t *frame, const Patch *p, int cx, int cy,
                        int rx, int ry, Vertex *match)
{
    float best=.31f;
    int found=0,n=p->w*p->h;
    for (int y=cy-ry;y<=cy+ry;++y) for (int x=cx-rx;x<=cx+rx;++x) {
        int x0=x-p->w/2, y0=y-p->h/2;
        if (x0<24 || x0+p->w>456 || y0<32 || y0+p->h>240) continue;
        int sum=0,sq=0,dot=0;
        for (int j=0;j<p->h;++j) for (int k=0;k<p->w;++k) {
            int g=green(frame,x0+k,y0+j);
            sum+=g; sq+=g*g; dot+=g*p->weights[j*p->w+k];
        }
        int energy=n*sq-sum*sum;
        if (dot<=0 || energy<n*n*3) continue;
        float score=(float)dot*dot*n/((float)energy*p->energy);
        if (score>best) {best=score; *match=(Vertex){x,y};found=1;}
    }
    return found;
}

static Vertex pdf_point(Vertex origin, Vertex across, Vertex down, float x, float y)
{
    float u=(x-pdf_patches[1].x)/202, v=(y-pdf_patches[1].y)/70;
    return (Vertex){origin.x+u*(across.x-origin.x)+v*(down.x-origin.x),
                    origin.y+u*(across.y-origin.y)+v*(down.y-origin.y)};
}

static int pdf_boxes(const uint16_t *frame, OmrBox boxes[5])
{
    Vertex title,left,bottom,right;
    if (!locate_patch(frame,&pdf_patches[0],pdf_patches[0].x,pdf_patches[0].y,27,24,&title)) return 0;
    int dx=(int)title.x-pdf_patches[0].x, dy=(int)title.y-pdf_patches[0].y;
    if (!locate_patch(frame,&pdf_patches[1],48+dx,100+dy,9,8,&left) ||
        !locate_patch(frame,&pdf_patches[3],(int)left.x,(int)left.y+70,13,7,&bottom) ||
        !locate_patch(frame,&pdf_patches[4],(int)left.x+202,(int)left.y,19,25,&right)) return 0;
    const int checks[]={0,2,5};
    for (unsigned j=0;j<3;++j) {
        const Patch *p=&pdf_patches[checks[j]];
        Vertex expected=pdf_point(left,right,bottom,p->x,p->y), hit;
        if (!locate_patch(frame,p,(int)(expected.x+.5f),(int)(expected.y+.5f),4,4,&hit)) return 0;
    }
    for (int i=0;i<5;++i) {
        int x=i<3 ? 62 : 264, y=87+35*(i<3?i:i-3);
        Vertex v[4];
        for (int k=0;k<4;++k) v[k]=pdf_point(left,right,bottom,x+((k&1)?149:0),y+((k&2)?23:0));
        if (!enclose(v,&boxes[i])) return 0;
    }
    return 1;
}

/* Use the long left rule of each stock table to locate its number column.
 * Inferring this margin from the opposite edge can clip the leading digit,
 * or include a handwritten question number when the card shifts. */
static void extend_stock_answers(const uint16_t *frame, OmrBox boxes[5])
{
    const int span=boxes[3].bottom-boxes[0].top;
    for (int side=0;side<2;++side) {
        const int first=side ? 4 : 0, end=side ? 5 : 4;
        const OmrBox b=boxes[first];
        const int width=b.right-b.left;
        const int estimate=b.left-(width*5+11)/22;
        const int low=estimate-width/7, high=estimate+width/7;
        Line border;
        const int bottom=b.top+span<239 ? b.top+span : 239;
        if (!find_rule(frame,0,b.top,bottom,low<35 ? 35 : low,high,&border)) continue;
        for (int q=first;q<end;++q) {
            OmrBox *box=&boxes[q];
            const int y=border.slope<0 ? box->top-10 : box->bottom+10;
            /* The number column occupies about 8% of the table width.
             * Leave a further two pixels between its rule and the OCR crop. */
            int start=(int)(border.intercept+border.slope*y+.5f)+(width+4)/9+2;
            const int limit=box->left-width/8;
            if (start<limit) start=limit;
            if (start<box->left) box->left=start;
        }
    }
}

BackLayout omr_locate_math_back(const uint16_t *frame, OmrBox boxes[5])
{
    if (omr_stock_back_boxes(frame,boxes) || tilted_stock_boxes(frame,boxes)) {
        extend_stock_answers(frame,boxes);
        return BACK_STOCK;
    }
    return pdf_boxes(frame,boxes) ? BACK_PDF : BACK_UNKNOWN;
}

static int stable_pair(const BackReading *a,const BackReading *b)
{
    if (!a->layout || a->layout!=b->layout) return 0;
    for (int i=0;i<5;++i) {
        const OmrBox *x=&a->boxes[i], *y=&b->boxes[i];
        if (abs(x->left-y->left)>5 || abs(x->right-y->right)>5 ||
            abs(x->top-y->top)>5 || abs(x->bottom-y->bottom)>5) return 0;
    }
    return 1;
}

int omr_back_consensus(const BackReading readings[],int count,int answers[5])
{
    if (count<2 || count>3) return -1;
    int stable=0, result[5]={OMR_REVIEW,OMR_REVIEW,OMR_REVIEW,OMR_REVIEW,OMR_REVIEW};
    for (int i=0;i<count;++i) for (int j=0;j<i;++j) {
        if (!stable_pair(&readings[i],&readings[j])) continue;
        stable=1;
        for (int q=0;q<5;++q) {
            int a=readings[i].answers[q],b=readings[j].answers[q];
            if (a==b && a!=OMR_REVIEW) result[q]=a;
        }
    }
    if (!stable) return -1;
    for (int q=0;q<5;++q) if (result[q]==OMR_REVIEW) return q+1;
    for (int q=0;q<5;++q) answers[q]=result[q];
    return 0;
}
