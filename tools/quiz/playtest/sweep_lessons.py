import sys,json,traceback
from g import *
from spots import spots
S=spots()
lo,hi=int(sys.argv[1]),int(sys.argv[2])
g=Game(); e=g.e; e.run(5); base=open('/tmp/route1.st','rb').read()
out=open(f'/tmp/lessons_{lo}_{hi}.jsonl','w')
def flat(t): return t.replace('\\n',' ').replace('\\p',' ').replace('\\l',' ')
def try_spot(sp,cand):
    e.load(base); e.run(2)
    cx,cy,d=cand
    if not g.warp(sp['id'],cx,cy): return dict(status='warp-failed')
    g.wait_idle(300)
    if not g.idle():
        k,t=g.pump(4000,quiet=True)
        if not g.idle(): return dict(status='not-idle-after-warp',texts=[flat(x)[:80] for x in t])
    loc=g.loc()
    if (loc[2],loc[3])!=(cx,cy): return dict(status='moved-after-warp',loc=loc)
    if g.tile(cx,cy)&0xC00: return dict(status='bad-tile')
    r=dict(status='ok',cand=cand)
    g.face(d); e.run(4); e.press('A',4,30)
    if not g.script_on(): return dict(status='no-script')
    # LESSON
    e.press('A',4,10); g.lasttext=''
    k,t=g.pump(1500,stop=g.in_lesson,quiet=True); r['intro']=[flat(x) for x in t]
    if k!='stop': r['status']='no-viewer:'+k; return r
    les=g.do_lesson(f"/tmp/les_shots/{sp['map']}_{sp['x']}_{sp['y']}.png"); r['lesson']=les
    k,t=g.pump(4000,quiet=True); r['prize']=[flat(x) for x in t]; r['after_lesson']=k
    if k!='idle': r['status']='stuck-after-lesson:'+k; return r
    if not g.in_ow(): r['status']='not-overworld-after-lesson'; return r
    # LESSON again (prize must not repeat)
    g.face(d); e.run(4); e.press('A',4,30)
    if g.script_on():
        e.press('A',4,10); g.lasttext=''
        k,t=g.pump(1500,stop=g.in_lesson,quiet=True)
        if k=='stop':
            les2=g.do_lesson(None,wrong_first=False); k,t=g.pump(4000,quiet=True); r['prize2']=[flat(x) for x in t]; r['after_lesson2']=k
        else: r['second']='no-viewer:'+k
    else: r['second']='no-script'
    # TALK / READ
    g.wait_idle(200); g.face(d); e.run(4); e.press('A',4,30)
    if g.script_on():
        e.press('DOWN',4,12); e.press('A',4,10); g.lasttext=''
        k,t=g.pump(5000,quiet=True); r['talk']=[flat(x) for x in t]; r['after_talk']=k
        if not g.in_ow(): g.leave_screen(); g.pump(1000,quiet=True)
    else: r['talk_status']='no-script'
    # B closes
    g.wait_idle(200)
    if g.idle():
        g.face(d); e.run(4); e.press('A',4,30)
        if g.script_on():
            e.press('B',4,40); r['b_closes']=g.idle()
    return r
import os; os.makedirs('/tmp/les_shots',exist_ok=True)
for i,sp in enumerate(S[lo:hi]):
    x,y=sp['x'],sp['y']
    cands=[(x,y+1,'UP'),(x-1,y,'RIGHT'),(x+1,y,'LEFT'),(x,y-1,'DOWN')]
    best=None
    for c in cands:
        try: r=try_spot(sp,c)
        except Exception as ex: r=dict(status='exception:'+repr(ex)[:200]+traceback.format_exc()[-300:])
        if best is None or r['status']=='ok': best=r
        if r['status']=='ok': break
        best.setdefault('tried',[]).append((c,r['status']))
    best.update(map=sp['map'],x=x,y=y,script=sp['script'].split('EventScript_')[-1],kind=sp['kind'])
    out.write(json.dumps(best)+'\n'); out.flush()
    print(lo+i,sp['map'],sp['script'].split('EventScript_')[-1],best['status'],(best.get('lesson') or {}).get('id'),(best.get('lesson') or {}).get('problems'),flush=True)
