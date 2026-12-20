import sys,re
path=sys.argv[1]; patch=open(sys.argv[2]).read()
lines=open(path).read().split('\n')
blocks=[]
for m in re.finditer(r'^@@@ (\d+) (\d+)\n(.*?)(?=^@@@ |\Z)',patch,re.S|re.M):
    a,b,t=int(m.group(1)),int(m.group(2)),m.group(3)
    if t.endswith('\n'): t=t[:-1]
    blocks.append((a,b,t.split('\n')))
blocks.sort(key=lambda x:-x[0])
prev=None
for a,b,t in blocks:
    assert a<=b and (prev is None or b<prev),(a,b)
    prev=a
    old=lines[a-1:b]
    if len(old)!=len(t): print(f"note {a}-{b}: {len(old)} -> {len(t)} lines")
    lines[a-1:b]=t
open(path,'w').write('\n'.join(lines))
print('applied',len(blocks))
