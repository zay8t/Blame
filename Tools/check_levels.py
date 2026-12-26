# Run after changing a map:  python Tools/check_levels.py
# Checks that every act can be finished without a GBE shot, except at an intended ### seal, and that everything in it can be reached.
import os,re,sys
from collections import deque
folder=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','Source','Blame')
t=open(sys.argv[1] if len(sys.argv)>1 else os.path.join(folder,'CityMaps.h'),encoding='utf-8').read()
said=open(os.path.join(folder,'CityActs.h'),encoding='utf-8').read()
W=int(re.search(r'Width = (\d+)',t)[1])
acts=[re.findall(r'TEXT\("(.*?)"\)',b) for b in re.findall(r'const Map\d+\[\] =\s*\{(.*?)\};',t,re.S)]
KNOWN=set(' @#.LcabTdSHhlnNCEP12345678sXRwgivke')
def bfs(M,s,bad):
    D={s:0};q=deque([s])
    while q:
        r,c=q.popleft()
        for n in((r+1,c),(r-1,c),(r,c+1),(r,c-1)):
            if 0<=n[0]<len(M) and 0<=n[1]<W and n not in D and M[n[0]][n[1]] not in bad:D[n]=D[(r,c)]+1;q.append(n)
    return D
good=True
for i,M in enumerate(acts,1):
    assert all(len(r)==W for r in M),f'act {i}: a line is not {W} characters'
    assert not set(''.join(M))-KNOWN,f'act {i}: unknown letters {set("".join(M))-KNOWN}'
    seals=[(r,row.index('@###@')) for r,row in enumerate(M) if '@###@' in row]
    M=[r.replace('@###@','@...@') for r in M]      # intended seals
    at=lambda ch:[(r,k) for r,row in enumerate(M) for k,x in enumerate(row) if x==ch]
    for name,marks in(('People','nN'),('Records','i')):
        body=re.search(name+str(i)+r'\[\] =\s*\{(.*?)\n\t\};',said,re.S)[1]
        have,want=len(re.findall(r'^\t\t\S.*$',body,re.M)),sum(len(at(c)) for c in marks)
        assert have==want,f'act {i}: {name} has {have} lines and the map has {want} places'
    for ch in 'SE': assert len(at(ch))==1,f'act {i}: needs exactly one {ch}'
    S,E=at('S')[0],at('E')[0]
    for shut in 'ab':
        D=bfs(M,S,'@ c#'+shut)
        miss=[c for c in 'HEingNCkv' if any(p not in D for p in at(c))]
        U='@ c#dhHnlC'+shut
        for a,b in('12','34','56','78'):
            assert len(at(a))==len(at(b)),f'act {i}: {a} and {b} do not pair up'
            miss+=[a+'-'+b+' '+str(p) for p,q in zip(at(a),at(b)) if q not in bfs(M,p,U)]
        # A door opens when every switch above it has been thrown, so none of those may stand behind it.
        for row in sorted({r for r,_ in at('d')}) if at('k') else []:
            before=bfs([m.replace('d','@') if r>=row else m for r,m in enumerate(M)],S,'@ c#'+shut)
            miss+=[f'switch {p} is behind door row {row}' for p in at('k') if p[0]<row and p not in before]
        miss+=['listener '+str(p) for p in at('e') if len(bfs(M,p,U))<30]
        if at('k'): U=U.replace('d','')
        if at('X') and E not in bfs(M,at('X')[0],U): miss.append('hunter cannot reach the end')
        print('act',i,'with',shut,'shut:',f'OK, {D.get(E,0)*4} m at the shortest, {len(seals)} seal' if not miss else 'BLOCKED '+str(miss)); good&=not miss
sys.exit(not good)
