from pathlib import Path
src=Path('work/review332-check.py').read_text(encoding='utf-8')
first,rest=src.split('tally=Counter()')
exec(first)
prior=new
new=c.CDLL('./work/math344-front.dll')
rest=rest.replace("('review331-front',known_social)","('math343-last-front',np.array([2,5,1,4,3,4,2,3,1,5,1,4,4,4,4])),('review331-front',known_social)")
rest=rest[:rest.index("            if sub==5 and dx==0")]+rest[rest.index('            tests+=1'):]
exec('tally=Counter()'+rest)
exec(Path('work/review332-stock-test.py').read_text(encoding='utf-8').split("f=raw('review331-front')",1)[1].replace("diag2=c.CDLL('./work/review332-newdiag.dll')","f=raw('review331-front');diag2=new"))
expected=np.array([2,5,1,4,3,4,2,3,1,5,1,4,4,4,4])
f=raw('math343-last-front')
z=(c.c_int*600)();assert new.newgrid(ptr(f),15,z)
grid=np.asarray(z).reshape(20,5,6)
def slot(row,col):
    x,y=grid[row,col,:2]
    return slice(y-5,y+6),slice(x-3,x+4)
nchecks=0
for q in range(15):
    ink=int(expected[q])-1
    # Copy a filled stroke or an empty cell from the same row, preserving pitch.
    filled=f[slot(q,ink)].copy()
    empty=f[slot(q,(ink+1)%5)].copy()
    for dest in range(5):
        if dest==ink:continue
        for mode in ('double','wrong','blank'):
            changed=f.copy(); want=expected.copy()
            if mode!='double':changed[slot(q,ink)]=empty
            if mode!='blank':changed[slot(q,dest)]=filled
            want[q]={'double':-2,'blank':-1,'wrong':dest+1}[mode]
            got,mask=report(changed,15)
            assert np.array_equal(want,got) and mask==((1<<q) if mode=='double' else 0),(q+1,mode,dest,want,got,mask)
            nchecks+=1
            if q==8 and dest==2 and mode=='double':changed.tofile('work/math344-live-double.bin')
            if q==9 and dest==0 and mode=='blank':changed.tofile('work/math344-live-blank.bin')
print('PASS current physical card edits',nchecks)
