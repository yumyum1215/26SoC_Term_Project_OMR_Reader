from pathlib import Path
exec(Path('work/validate322.py').read_text(encoding='utf-8').replace('grading322.dll','grading323.dll'))
correct=list(map(int,keys[1].replace(' ','')))
for name in ['v322-repeated-number-front','v321-number-front','v32-error-front','math-front-retest']:
    frame=np.fromfile('work/'+name+'.bin','<u2').reshape(272,480)
    rgb=np.stack(((frame>>11)*255//31,((frame>>5)&63)*255//63,(frame&31)*255//31),axis=2)
    for factor in (.87,.90,.93,1.,1.06,1.12):
        r,g,blue=np.clip(rgb*factor,0,255).astype('u2').transpose(2,0,1)
        out=run(((r>>3)<<11)|((g>>2)<<5)|(blue>>3))
        print(name,factor,'ID',out[3], 'subject',out[1], 'correct',sum(x==y for x,y in zip(out[2],correct)))
        if name=='v322-repeated-number-front':assert out[3]==[0,3,0,1,0,5] and out[1]==2
paper=np.fromfile('work/forms/front2.bin','<u2').reshape(272,480)
paper[93:100,163:166]=0
assert run(paper)[2][0]==-2
paper[146:153,119:122]=0    # Add a second filled student-number units bubble
assert not run(paper)[0]
assert not run(np.full(paper.shape,65535,'u2'))[0]
print('True double marks and blank card rejected')
