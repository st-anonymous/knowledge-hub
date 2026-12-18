import json,sys
# usage: reg.py regs.json   regs: {"pages":[[group,id,title,file,blurb],...], "weeks":[[n,title,blurb]], "drop_groups":[...]}
import os; P=os.path.join(os.environ.get('HUB_ROOT','.'),'content/manifest.json')
m=json.load(open(P)); r=json.load(open(sys.argv[1]))
groups={}
for a in m['areas']:
    for s in a['sections']:
        for g in s['groups']: groups[g['id']]=(s,g)
for gid,pid,title,f,blurb in r.get('pages',[]):
    s,g=groups[gid]
    if any(p['id']==pid for p in g['pages']): continue
    g['pages'].append({'id':pid,'title':title,'file':f,'blurb':blurb})
for gid in r.get('drop_groups',[]):
    s,g=groups[gid]; s['groups'].remove(g)
wk=m['areas'][0]['sections'][0]['groups']
for n,title,blurb in r.get('weeks',[]):
    if any(g['id']==f'week-{n}' for g in wk): continue
    wk.append({'id':f'week-{n}','title':title,'blurb':blurb,'pages':[{'id':f'week-{n}-plan','title':f'Week {n} checklist','file':f'study-plan/week-{n}.md','blurb':'Reading, practice and self-check for the week.'}]})
json.dump(m,open(P,'w'),indent=1,ensure_ascii=False)
print('registered')
