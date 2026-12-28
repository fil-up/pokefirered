import sys,json
sys.argv=['x','0','0']
import sweep_trainers as S
from trainers import trainers
g=S.g; e=S.e
R=json.load(open('/tmp/trainers_all.json'))
T=trainers()
todo=[i for i,r in enumerate(R) if r['kind']=='trainerbattle_double' or r['status']!='ok' or not r.get('flagset')]
orig_base=S.base
# use the double-aware driver
g.battle=g.battle2
out=open('/tmp/trainers_pass2.jsonl','w')
for i in todo:
    t=T[i]; assert t['trainer']==R[i]['trainer']
    # beat everyone else on the map first so nobody else steps in
    e.load(orig_base); e.run(2)
    for o in T:
        if o['map']==t['map'] and o['trainer']!=t['trainer'] and o['trainer'] in S.tid: g.setflag(0x500+S.tid[o['trainer']])
    S.base=e.save()
    x,y=t['x'],t['y']; best=None
    for c in [(x,y+1,'UP'),(x-1,y,'RIGHT'),(x+1,y,'LEFT'),(x,y-1,'DOWN'),(x,y+2,'UP'),(x-2,y,'RIGHT'),(x+2,y,'LEFT'),(x,y-2,'DOWN')]:
        try: r=S.try_tr(t,c)
        except Exception as ex: r=dict(status='exception:'+repr(ex)[:150])
        if best is None or r['status']=='ok': best=r
        if r['status']=='ok' and r.get('flagset'): break
    best.update(map=t['map'],mapid=t['id'],trainer=t['trainer'],kind=t['kind'])
    out.write(json.dumps(best)+'\n'); out.flush()
    q=best.get('q') or []
    foes={}
    for a in q: foes.setdefault(a['foe'],[]).append((a['req'],a['part']))
    print(i,t['map'],t['trainer'][8:],t['kind'][14:],best['status'],'flag',best.get('flagset'),'out',best.get('outcome'),'pool',sorted({a['pool'] for a in q}),'nq',len(q),foes if len(q)<14 else '',flush=True)
