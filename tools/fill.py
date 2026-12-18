import re,sys
# usage: fill.py src template out
src,tpl,out=sys.argv[1:4]
code=open(src).read()
if src.endswith('.java'):
    secs={m.group(1):re.sub(r'(?m)^    ','',m.group(2)).rstrip()+"\n" for m in re.finditer(r'    // ==== ([\w-]+)\n(.*?)(?=    // ==== )',code,re.S)}
elif src.endswith('.py'):
    secs={m.group(1):m.group(2).rstrip()+"\n" for m in re.finditer(r'# ==== ([\w-]+)\n(.*?)(?=# ==== )',code,re.S)}
else:
    secs={m.group(1):m.group(2).rstrip()+"\n" for m in re.finditer(r'// ==== ([\w-]+)\n(.*?)(?=// ==== )',code,re.S)}
md=open(tpl).read()
ph=set(re.findall(r'\{\{(\w[\w-]*)\}\}',md))
missing=ph-set(secs)
assert not missing,(src,missing,list(secs))
for k in ph: md=md.replace('{{'+k+'}}',secs[k].rstrip('\n'))
open(out,'w').write(md)
print('ok',out,sorted(ph))
