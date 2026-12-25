# Run after editing CityActs.h:  python Tools/check_levels.py
# Checks that every act can be finished without a GBE shot, except at an intended ### seal.
import re,sys
from collections import deque
t=open(sys.argv[1] if len(sys.argv)>1 else __import__('os').path.join(__import__('os').path.dirname(__file__),'..','Source','Blame','CityActs.h'),encoding='utf-8').read()
acts=[re.findall(r'TEXT\("(.*?)"\)',b) for b in re.findall(r'const Map\d\[\] =\s*\{(.*?)\};',t,re.S)]
def bfs(M,s,bad):
    D={s:0};q=deque([s])
    while q:
        r,c=q.popleft()
        for n in((r+1,c),(r-1,c),(r,c+1),(r,c-1)):
            if 0<=n[0]<len(M) and 0<=n[1]<21 and n not in D and M[n[0]][n[1]] not in bad:D[n]=D[(r,c)]+1;q.append(n)
    return D
good=True
for i,M in enumerate(acts,1):
    assert all(len(r)==21 for r in M),f'act {i}: a line is not 21 characters'
    M=[r.replace('@###@','@...@') for r in M]      # intended seals
    F={c:(r,k) for r,row in enumerate(M) for k,c in enumerate(row)}
    for shut in 'ab':
        D=bfs(M,F['S'],'@ c#'+shut)
        at=lambda ch:[(r,k) for r,row in enumerate(M) for k,x in enumerate(row) if x==ch]
        miss=[c for c in 'HE' if any(p not in D for p in at(c))]
        U='@ c#dhHnlC'+shut
        for a,b in('12','34','56','78'):
            assert len(at(a))==len(at(b)),f'act {i}: {a} and {b} do not pair up'
            miss+=[a+'-'+b for p,q in zip(at(a),at(b)) if q not in bfs(M,p,U)]
        if 'X' in F and F['E'] not in bfs(M,F['X'],U): miss.append('hunter cannot reach the end')
        print('act',i,'with',shut,'shut:','OK' if not miss else 'BLOCKED '+str(miss)); good&=not miss
        if 'E' in miss and shut=='a': print('\n'.join(f'{r:2} '+''.join('*' if (r,k) in D else c for k,c in enumerate(l)) for r,l in enumerate(M)))
sys.exit(not good)
