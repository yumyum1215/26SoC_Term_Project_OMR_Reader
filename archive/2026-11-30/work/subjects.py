from pathlib import Path
import json
src=next(Path('work/v3/source/app').rglob('omr_storage.c')).parent
keys=['31425 25134 42513 13254','25143 42315 13524','52314 14523 35241 41352','14253 53142 21435 35421','43521 21435 54312 12543','24135 35241 41523 53412']
names=['국어','수학','영어','한국사','통합사회','통합과학']
written=[17,101,707,42,8]
boxes=[(62,87,211,110),(62,122,211,145),(62,157,211,180),(264,87,413,110),(264,122,413,145)]
def key_text(i):
    ans=list(map(int,keys[i].replace(' ','')))
    math=i==1
    pts=[4 if math else 5]*len(ans)
    lines=['OMR3 %d %d'%(len(ans),5 if math else 0),'4200 1220']
    if math:
        lines+=[' '.join(map(str,b)) for b in boxes]
        ans+=written
        pts+=[8]*5
    lines+=[' '.join(map(str,ans)),' '.join(map(str,pts))]
    return '\n'.join(lines)+'\n'
if __name__=='__main__':
    folder=Path('outputs/OMR-six/sd/EXAMS')
    folder.mkdir(parents=True,exist_ok=True)
    texts=[key_text(i) for i in range(6)]
    for i,t in enumerate(texts,1): (folder/f'KEY{i:02}.TXT').write_bytes(t.encode('ascii'))
    (src/'omr_demo_keys.h').write_text('/* Built-in copies of sd/EXAMS for first use. */\nstatic const char *const demo_keys[6] = {\n'+',\n'.join('    '+json.dumps(t) for t in texts)+'\n};\n')
