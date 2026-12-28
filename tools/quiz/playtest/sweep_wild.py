import sys,json,traceback
from g import *
d=json.load(open(GAME+'/src/data/wild_encounters.json'))
first={}
for enc in d['wild_encounter_groups'][0]['encounters']:
    if 'LeafGreen' in enc.get('base_label',''): continue
    for k in ('land_mons','water_mons','rock_smash_mons','fishing_mons'):
        if k in enc:
            for m in enc[k]['mons']:
                first.setdefault(m['species'],(enc['map'],k,m['min_level']))
S=sorted(first.items())
g=Game(); e=g.e; e.run(5); base=open('/tmp/base6.st','rb').read()
out=open('/tmp/wild.jsonl','w')
def flat(t): return t.replace('\\n',' ').replace('\\p',' ').replace('\\l',' ')
for i,(sp,(m,k,lv)) in enumerate(S):
    r=dict(species=sp,map=m,kind=k)
    try:
        e.load(base); e.run(2)
        g.warp(m,1,1); 
        if not g.idle(): g.pump(3000,quiet=True)
        g.script(f"\tsetwildbattle {sp}, {lv}\n\tdowildbattle\n\tend",wait=False)
        k2,_=g.pump(2000,quiet=True)
        if k2!='battle': r['status']='no-battle:'+k2
        else:
            qs=[]
            def onq(qi): qs.append(dict(pool=qi['pool'],topic=qi['topic'],cap=qi['capture'],plen=len(qi['prompt']),bad='~' in (qi['prompt']+qi['expl']+''.join(qi['choices'])),p=qi['prompt'][:40]))
            res=g.battle2(lambda n,qi: True,verbose=False,on_q=onq,maxf=40000)
            r['q']=qs; r['end']=res['end']
            k3,_=g.pump(3000,quiet=True)
            if not g.in_ow(): g.leave_screen(); k3,_=g.pump(3000,quiet=True)
            r['after']=k3
            r['outcome']=e.r8(e.s('gBattleOutcome')); r['status']='ok' if (res['end']=='left-battle' and k3 in ('idle',) and len(qs)>0) else 'problem'
    except Exception as ex: r['status']='exception:'+repr(ex)[:200]
    out.write(json.dumps(r)+'\n'); out.flush()
    print(i,sp,m,r['status'],[(q['pool'],q['topic']) for q in r.get('q',[])],flush=True)
