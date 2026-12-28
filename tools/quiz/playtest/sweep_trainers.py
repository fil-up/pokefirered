import sys,json,traceback,re
from g import *
from trainers import trainers
T=trainers()
lo,hi=int(sys.argv[1]),int(sys.argv[2])
g=Game(); e=g.e; e.run(5); base=open('/tmp/base6.st','rb').read()
out=open(f'/tmp/trainers_{lo}_{hi}.jsonl','w')
# section map from section_config.c
sec={}; cur=[]
for line in open(GAME+'/src/quiz/section_config.c'):
    m=re.match(r'\s*case (MAP_\w+):',line)
    if m: cur.append(m.group(1))
    m=re.match(r'\s*return QUIZ_SECTION_(\w+);',line)
    if m:
        for c in cur: sec[c]=m.group(1)
        cur=[]
tid={}
for line in open(GAME+'/include/constants/opponents.h'):
    m=re.match(r'#define (TRAINER_\w+)\s+(\d+)',line)
    if m: tid[m.group(1)]=int(m.group(2))
def flat(t): return t.replace('\\n',' ').replace('\\p',' ').replace('\\l',' ')
def try_tr(t,cand):
    e.load(base); e.run(2)
    cx,cy,d=cand
    if not g.warp(t['id'],cx,cy):
        k,tx=g.pump(3000,quiet=True)
        if k=='battle': pass
        elif not g.idle(): return dict(status='warp-failed')
    r=dict(status='ok',cand=cand)
    if not g.in_battle():
        loc=g.loc()
        if g.tile(loc[2],loc[3])&0xC00: return dict(status='bad-tile')
        # wait to be spotted, else talk
        for _ in range(40):
            e.run(2)
            if g.script_on() or g.in_battle(): break
        if not g.script_on() and not g.in_battle():
            g.face(d); e.run(4); e.press('A',4,10)
        if not g.script_on() and not g.in_battle(): return dict(status='no-script')
        g.lasttext=''
        k,tx=g.pump(3000,quiet=True); r['intro']=[flat(x)[:60] for x in tx][:2]
        if k!='battle': r['status']='no-battle:'+k; return r
    qs=[]
    def onq(qi): qs.append(dict(pool=qi['pool'],foe=qi['foe'],req=qi['required'],gym=qi['gym'],part=qi['part'],topic=qi['topic'],sp=qi['species'],plen=len(qi['prompt']),bad='~' in (qi['prompt']+qi['expl']+''.join(qi['choices']))))
    r['btype']=hex(e.r32(e.s('gBattleTypeFlags')))
    res=g.battle(lambda n,qi: n!=1,verbose=False,on_q=onq,maxf=40000)
    r['end']=res['end']; r['q']=qs; r['cursorfail']=len(res.get('cursorfail',[]))
    if res['end']!='left-battle': r['status']='battle-'+str(res['end']); return r
    k,tx=g.pump(4000,quiet=True); r['after']=k; r['post']=[flat(x)[:50] for x in tx][:2]
    if not g.in_ow(): g.leave_screen(); k,tx=g.pump(3000,quiet=True); r['after']=k+'(screen)'
    r['outcome']=e.r8(e.s('gBattleOutcome'))
    f=tid.get(t['trainer']); r['flagset']=g.flag(0x500+f) if f is not None else None
    r['party']=[p[2] for p in g.party()]
    if k!='idle': r['status']='stuck-after:'+k
    return r
for i,t in enumerate(T[lo:hi]):
    x,y=t['x'],t['y']
    cands=[(x,y+1,'UP'),(x-1,y,'RIGHT'),(x+1,y,'LEFT'),(x,y-1,'DOWN')]
    best=None
    for c in cands:
        try: r=try_tr(t,c)
        except Exception as ex: r=dict(status='exception:'+repr(ex)[:200]+traceback.format_exc()[-400:])
        tried=(best or {}).get('tried',[])
        if best is None or r['status']=='ok' or best['status'] in ('bad-tile','no-script','warp-failed'): best=r
        best['tried']=tried+[(c,r['status'])]
        if r['status']=='ok' or r['status'].startswith('battle-') or r['status'].startswith('stuck'): break
    best.update(map=t['map'],mapid=t['id'],x=x,y=y,trainer=t['trainer'],kind=t['kind'],section=sec.get(t['id'],'?'),hideflag=t['flag'])
    out.write(json.dumps(best)+'\n'); out.flush()
    q=best.get('q') or []
    print(lo+i,t['map'],t['trainer'],t['kind'][14:],best['status'],'sec',best['section'],'pools',sorted({a['pool'] for a in q}),'nq',len(q),'foes',len({a['foe'] for a in q}),'req',sorted({a['req'] for a in q}),flush=True)
