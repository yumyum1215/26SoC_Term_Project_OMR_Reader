#include "release33/source/app/OMR_state_change/OMR_state_change.sdk/OMR_state_change_app/src/omr_grading.c"
int explain(const uint16_t *frame,const OmrLayout *layout,int *diag){
    Point bars[27]; int pitch;
    if (!timing_row(frame,bars,&pitch)) return 0;
    Point direction=row_direction(bars);
    for(int r=0;r<15;r++)for(int c=0;c<5;c++)
        diag[5*r+c]=cell_ink(frame,bars[7+5*(r/10)+c],direction,layout,pitch,r%10);
    return pitch;
}
int coordinates(const uint16_t *frame,const OmrLayout *layout,int *xs,int *ys){
    Point bars[27];int pitch;
    if(!timing_row(frame,bars,&pitch))return 0;
    Point dir=row_direction(bars);
    OmrLayout m=measured_layout(frame,bars,dir,*layout,pitch);
    for(int c=0;c<27;c++)for(int r=0;r<10;r++){
        int distance=(pitch*(m.first_row_pitch+r*m.row_step_pitch)+500000)/1000000;
        int tilt=dir.y*distance;
        xs[c*10+r]=bars[c].x-(tilt+(tilt<0?-dir.x:dir.x)/2)/dir.x;
        ys[c*10+r]=bars[c].y+distance;
    }
    return pitch;
}
