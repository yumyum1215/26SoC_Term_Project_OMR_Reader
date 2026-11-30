from pathlib import Path
exec(Path('work/review332-check.py').read_text(encoding='utf-8').split('tally=Counter()')[0])
f=raw('review331-front')
diag2=c.CDLL('./work/review332-newdiag.dll')
z=(c.c_int*600)();assert diag2.newgrid(ptr(f),20,z)
grid=np.array(z).reshape(20,5,6)
def bounds(q,j):
    x,y=grid[q,j,:2]
    return (slice(y-6,y+7),slice(x-4,x+5))
totals=Counter()
for q,original in enumerate(known_social):
    j=original-1
    for dest in range(5):
        if dest==j:continue
        for how in ('wrong','blank','double'):
            out=f.copy(); expected=known_social.copy()
            # The underlying printed numeral is the same throughout a column.
            same_group=range(q//10*10,q//10*10+10)
            donor=min((r for r in same_group if known_social[r]!=original),key=lambda r:abs(r-q))
            if how!='double': out[bounds(q,j)]=f[bounds(donor,j)]
            if how!='blank': out[bounds(q,dest)]=f[bounds(q,j)]
            expected[q]={'wrong':dest+1,'blank':-1,'double':-2}[how]
            answers,mask=report(out,20)
            if np.array_equal(answers,expected):totals[how]+=1
            else:print('problem',q+1,how,original,dest+1,answers[q],expected[q])
print('Stock-paper edits',totals)
