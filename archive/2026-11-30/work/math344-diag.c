#include "release344/source/app/OMR_state_change/OMR_state_change.sdk/OMR_state_change_app/src/omr_grading.c"
int newgrid(const uint16_t *frame, int n, int *out){
    Point bars[27];int pitch;
    if (!timing_row(frame,bars,&pitch))return 0;
    OmrLayout layout={4200,1220};Point dir=row_direction(bars);
    OmrLayout m=measured_layout(frame,bars,dir,layout,pitch);
    int rx=(pitch-1)/2000,ry=(pitch*m.row_step_pitch-1)/2000000;
    if(rx>4)rx=4;
    if(ry>6)ry=6;
    Point seed=answer_origin(frame,bars,dir,&m,pitch,rx,ry);
    AnswerGrid grid={seed,seed};
    for(int r=0;r<n;r++){
        Point *group=bars+7+5*(r/10);
        if (!(r%10))grid=register_answers(frame,group,dir,&m,pitch,n-r<10?n-r:10,rx,ry,seed);
        Point shift=grid_shift(grid,r%10);
        for(int j=0;j<5;j++){
            Point bar={group[j].x+shift.x,group[j].y+shift.y};
            Point loc=cell_center(bar,dir,&m,pitch,r%10);
            MarkPatch p=mark_patch(frame,loc,rx,ry);
            int *v=out+6*(r*5+j);
            v[0]=loc.x;v[1]=loc.y;v[2]=cell_ink(frame,bar,dir,&m,pitch,r%10);
            v[3]=p.pixels;v[4]=shift.x;v[5]=shift.y;
        }
    }
    return 1;
}
