#include "release331/source/app/OMR_state_change/OMR_state_change.sdk/OMR_state_change_app/src/omr_grading.c"
int cells(const uint16_t *frame,const OmrLayout *layout,int *out){
    Point bars[27];int pitch;
    if (!timing_row(frame,bars,&pitch))return 0;
    Point dir=row_direction(bars);OmrLayout m=measured_layout(frame,bars,dir,*layout,pitch);
    int rx=(pitch-1)/2000,ry=(pitch*m.row_step_pitch-1)/2000000;
    if(rx>4)rx=4;
    if(ry>6)ry=6;
    for(int r=0;r<20;r++)for(int c=0;c<5;c++){
        Point bar=bars[7+5*(r/10)+c];
        Point loc=cell_center(bar,dir,&m,pitch,r%10);
        MarkPatch patch=mark_patch(frame,loc,rx,ry);
        int *v=out+6*(r*5+c);
        v[0]=loc.x;v[1]=loc.y;v[2]=cell_ink(frame,bar,dir,&m,pitch,r%10);
        v[3]=patch.pixels;v[4]=patch.dx;v[5]=patch.dy;
    }
    return pitch;
}
