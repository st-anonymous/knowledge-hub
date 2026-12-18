import json,re,os
import os; B=os.path.join(os.environ.get('HUB_ROOT','.'),'content/')
m=json.load(open(B+'manifest.json'))
ids=[];files=[]
for a in m['areas']:
    ids.append('area-'+a['id'])
    for s in a['sections']:
        for g in s['groups']:
            for p in g['pages']: ids.append(p['id']); files.append(p['file'])
dup={i for i in ids if ids.count(i)>1}; assert not dup,dup
idset=set(ids); bad=[]
for f in files:
    assert os.path.exists(B+f),f
    t=open(B+f).read()
    t2=re.sub(r'```.*?```','',t,flags=re.S)
    opens=len(re.findall(r'(?m)^:::(q|tip|note|warn)',t2)); closes=len(re.findall(r'(?m)^:::\s*$',t2))
    if opens!=closes: bad.append((f,'blocks',opens,closes))
    if t.count('```')%2: bad.append((f,'fences'))
    for l in re.findall(r'\]\(#([\w-]+)\)',t2):
        if l not in idset and l!='search' and l!='home' and l!='drill': bad.append((f,'link',l))
    if '{{' in t2 and re.search(r'\{\{[\w-]+\}\}',t2): bad.append((f,'placeholder'))
print(len(files),'files'); print('PROBLEMS',bad) if bad else print('all good')
