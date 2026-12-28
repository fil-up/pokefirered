"""Game-level helpers on top of emu.Emu: state, walking, talking, script injection, quiz battles."""
import struct, subprocess, hashlib, os, collections
from emu import *
SCR_ADDR=0x0203FE80
DIRS={'UP':(0,-1),'DOWN':(0,1),'LEFT':(-1,0),'RIGHT':(1,0)}
FACE={1:'DOWN',2:'UP',3:'LEFT',4:'RIGHT'}
HDR='\n'.join('#include "constants/%s.h"'%h for h in "global flags event_objects event_object_movement items layouts maps metatile_labels pokemon moves songs sound species vars battle heal_locations field_effects trainers fame_checker game_stat coins menu battle_setup map_scripts field_weather weather lessons".split())

class Game:
    def __init__(self,e=None,log=None):
        self.e=e or Emu(); self.logf=log; self.lines=[]; self.lasttext=''
        s=self.e.s
        self.CB_OW=s('CB2_Overworld')|1; self.CB_BATTLE=s('BattleMainCB2')|1
    def log(self,*a):
        m=' '.join(str(x) for x in a); self.lines.append(m); print(m,flush=True)
    # ---- state
    def sb1(self): return self.e.r32(self.e.s('gSaveBlock1Ptr'))
    def sb2(self): return self.e.r32(self.e.s('gSaveBlock2Ptr'))
    def loc(self):
        b=self.e.rd(self.sb1(),6); x,y=struct.unpack('<hh',b[:4]); return (b[4],b[5],x,y)
    def cb2(self): return self.e.r32(self.e.s('gMain')+4)
    def in_ow(self): return self.cb2()==self.CB_OW
    def in_battle(self): return self.cb2()==self.CB_BATTLE
    def script_on(self): return self.e.r8(self.e.s('sGlobalScriptContextStatus'))!=2
    def locked(self): return self.e.r8(self.e.s('sLockFieldControls'))!=0
    def fading(self): return (self.e.r8(self.e.s('gPaletteFade')+7)&0x80)!=0
    def player_obj(self):
        i=self.e.r8(self.e.s('gPlayerAvatar')+5); return self.e.s('gObjectEvents')+0x24*i
    def facing(self): return FACE.get(self.e.r8(self.player_obj()+0x18)&15)
    def objs(self):
        out=[]; base=self.e.s('gObjectEvents'); pl=self.player_obj()
        for i in range(16):
            a=base+0x24*i; b=self.e.rd(a,0x24)
            if b[0]&1 and a!=pl:
                x,y=struct.unpack_from('<hh',b,0x10); out.append(dict(id=b[8],gfx=b[5],x=x-7,y=y-7,invis=bool(b[1]&0x20),ttype=b[7]))
        return out
    def flag(self,f): return (self.e.r8(self.sb1()+0xEE0+(f>>3))>>(f&7))&1
    def setflag(self,f,v=1):
        a=self.sb1()+0xEE0+(f>>3); b=self.e.r8(a); self.e.w8(a,(b|(1<<(f&7))) if v else (b&~(1<<(f&7))))
    def var(self,v): return self.e.r16(self.sb1()+0x1000+2*(v-0x4000))
    def setvar(self,v,x): self.e.w16(self.sb1()+0x1000+2*(v-0x4000),x)
    def msg(self): return self.e.text(self.e.s('gStringVar4'),600)
    def party(self):
        n=self.e.r8(self.e.s('gPlayerPartyCount')); out=[]
        for i in range(min(n,6)):
            a=self.e.s('gPlayerParty')+100*i; lvl=self.e.r8(a+84); hp,mx=struct.unpack('<HH',self.e.rd(a+86,4)); out.append((self.e.text(a+8,10),lvl,hp,mx))
        return out
    # ---- map grid
    def grid(self):
        w,h,p=struct.unpack('<iiI',self.e.rd(self.e.s('VMap'),12)); return w,h,p
    def tile(self,x,y):
        w,h,p=self.grid(); X=x+7;Y=y+7
        if not(0<=X<w and 0<=Y<h): return 0x3FF|0xC00
        return self.e.r16(p+2*(X+w*Y))
    def behavior(self,x,y):
        t=self.tile(x,y)&0x3FF
        lay=self.e.r32(self.e.s('gMapHeader')); pri,sec=struct.unpack('<II',self.e.rd(lay+0x10,8))
        if t<640: attr=self.e.r32(pri+0x14); idx=t
        else: attr=self.e.r32(sec+0x14); idx=t-640
        return self.e.r32(attr+4*idx)&0x1FF
    def snapshot_grid(self):
        w,h,p=self.grid(); raw=self.e.rd(p,2*w*h); return w,h,struct.unpack('<%dH'%(w*h),raw)
    def path(self,tx,ty,adjacent=False,avoid=(),bad=()):
        w,h,t=self.snapshot_grid(); _,_,sx,sy=self.loc()
        blocked={(o['x'],o['y']) for o in self.objs() if not o['invis']}|set(avoid)
        def ok(x,y):
            X=x+7;Y=y+7
            if not(0<=X<w and 0<=Y<h): return False
            v=t[X+w*Y]
            return (v&0xC00)==0 and (v&0x3FF)!=0x3FF and (x,y) not in blocked
        goal=lambda x,y: (abs(x-tx)+abs(y-ty)==1) if adjacent else (x,y)==(tx,ty)
        q=collections.deque([(sx,sy)]); prev={(sx,sy):None}
        while q:
            c=q.popleft()
            if goal(*c):
                out=[]
                while prev[c]: c,d=prev[c]; out.append(d)
                return out[::-1]
            for d,(dx,dy) in DIRS.items():
                n=(c[0]+dx,c[1]+dy)
                if (c,d) in bad: continue
                if n not in prev and (ok(*n) or ((not adjacent) and n==(tx,ty))):
                    prev[n]=(c,d); q.append(n)
        return None
    def idle(self): return self.in_ow() and not self.script_on() and not self.locked()
    def step(self,d,maxf=60):
        """Hold a direction until the tile changes, or something interrupts. Returns 'moved','blocked','event'."""
        g0=self.loc(); self.e.keys={d}
        for f in range(maxf):
            self.e.run(1)
            if not self.idle(): self.e.keys=set(); return 'event'
            if self.loc()!=g0:
                self.e.keys=set(); self.e.run(1)
                # finish the step animation
                for _ in range(20):
                    if not self.idle(): return 'event'
                    self.e.run(1)
                    if self.e.r8(self.player_obj()+0)&0x80 or True: break
                return 'moved'
        self.e.keys=set(); return 'blocked'
    def settle(self,n=16):
        self.e.keys=set(); self.e.run(n)
    def walk_to(self,tx,ty,adjacent=False,maxsteps=400):
        bad=set()
        for _ in range(maxsteps):
            g=self.loc()
            if (not adjacent and (g[2],g[3])==(tx,ty)) or (adjacent and abs(g[2]-tx)+abs(g[3]-ty)==1): self.settle(); return 'ok'
            p=self.path(tx,ty,adjacent,bad=bad)
            if not p: return 'nopath'
            m0=g[:2]
            r=self.step(p[0])
            if r=='event': return 'event'
            if self.loc()[:2]!=m0: return 'mapchange'
            if r=='blocked':
                self.settle(20)
                if not self.idle(): return 'event'
                if self.loc()==g:
                    r=self.step(p[0],40)
                    if r=='event': return 'event'
                    if r=='blocked': bad.add(((g[2],g[3]),p[0]))
        return 'toolong'
    def face(self,d):
        if self.facing()!=d:
            self.e.keys={d}; self.e.run(3); self.e.keys=set(); self.e.run(12)
    def face_to(self,tx,ty):
        _,_,x,y=self.loc()
        d='UP' if ty<y else 'DOWN' if ty>y else 'LEFT' if tx<x else 'RIGHT'
        self.face(d)
    # ---- text pumping
    def pump(self,maxf=3000,key='A',stop=None,quiet=False):
        """Press key until the overworld is idle again (or battle starts / stop() true). Logs each new message."""
        f=0; texts=[]
        while f<maxf:
            if self.in_battle(): return 'battle',texts
            if self.idle() and f>20: return 'idle',texts
            if stop and stop(): return 'stop',texts
            m=self.msg()
            if m and m!=self.lasttext and self.script_on():
                self.lasttext=m; texts.append(m)
                if not quiet: self.log('   | '+m.replace('\\n',' / ').replace('\\p',' // ').replace('\\l',' / '))
            self.e.press(key,4,8); f+=12
        return 'timeout',texts
    # ---- script injection
    def asm(self,src):
        h=hashlib.md5(src.encode()).hexdigest()[:12]; d='/tmp/scr'; os.makedirs(d,exist_ok=True); bn=f'{d}/{h}.bin'
        if not os.path.exists(bn):
            open(f'{d}/{h}.s','w').write(HDR+'\n\t.include "asm/macros.inc"\n\t.include "asm/macros/event.inc"\n\t.section .text\n\t.global _scr\n_scr:\n'+src+'\n')
            cmd=f"cd {GAME} && tools/preproc/preproc {d}/{h}.s charmap.txt | cpp -I include - | tools/preproc/preproc -ie {d}/{h}.s charmap.txt | arm-none-eabi-as -mcpu=arm7tdmi --defsym FIRERED=1 --defsym REVISION=0 --defsym ENGLISH=1 --defsym MODERN=0 -o {d}/{h}.o && arm-none-eabi-ld -Ttext={SCR_ADDR:#x} --just-symbols=pokefirered.elf -o {d}/{h}.elf {d}/{h}.o && arm-none-eabi-objcopy -O binary {d}/{h}.elf {bn}"
            r=subprocess.run(cmd,shell=True,capture_output=True,text=True)
            if r.returncode: raise Exception(r.stderr[-1500:])
        b=open(bn,'rb').read(); assert len(b)<=0x180,len(b); return b
    def script(self,src,wait=True,maxf=1200):
        b=self.asm(src); e=self.e
        assert self.idle(), 'not idle'
        e.wr(SCR_ADDR,b); ctx=e.s('sGlobalScriptContext')
        e.w8(ctx,0); e.w8(ctx+1,1); e.w32(ctx+8,SCR_ADDR)
        e.w32(ctx+92,e.s('gScriptCmdTable')); e.w32(ctx+96,e.s('gScriptCmdTableEnd'))
        e.w8(e.s('sLockFieldControls'),1); e.w8(e.s('sGlobalScriptContextStatus'),0)
        if wait:
            for _ in range(maxf):
                e.run(1)
                if self.idle(): e.run(20); 
                if self.idle(): return True
            return False
    def warp(self,m,x,y):
        ok=self.script(f"\twarp {m}, {x}, {y}\n\twaitstate\n\treleaseall\n\tend"); self.e.run(40); return ok
    # ---- quiz battle
    QS=property(lambda self:self.e.s('sQuizState'))
    def q_armed(self): return self.e.r8(self.e.s('sTimer')+8)==1
    def q_info(self):
        e=self.e; qs=self.QS; q=e.r32(qs+20)
        if not q: return None
        prompt,c0,c1,c2,c3=struct.unpack('<5I',e.rd(q,20)); ci,diff,topic=e.rd(q+20,3); ex=e.r32(q+24)
        return dict(ptr=q,prompt=e.text(prompt,900),choices=[e.text(c,300) for c in (c0,c1,c2,c3)],correct=ci,topic=topic,expl=e.text(ex,900) if ex else '',
                    shuffle=list(e.rd(qs+442,4)),required=e.r8(qs+9),answered=e.r8(qs+10),capture=e.r8(qs+1),gym=e.r8(qs+3),trainer=e.r8(qs+4),
                    pool=e.r8(qs+450),part=e.r8(qs+451),foe=e.r8(qs+12),species=e.r16(qs+428),mode=e.r8(qs+441))
    def foe(self):
        a=self.e.s('gBattleMons')+0x58; sp=self.e.r16(a); hp,_,mx=struct.unpack('<HHH',self.e.rd(a+0x28,6)); return sp,hp,self.e.r16(a+0x2C)
    def me(self):
        a=self.e.s('gBattleMons'); return self.e.r16(a),self.e.r16(a+0x28),self.e.r16(a+0x2C)
    def answer(self,right=True):
        """Question is on screen (timer armed). Open the answer menu and pick a right/wrong answer."""
        e=self.e; qi=self.q_info(); sh=qi['shuffle']
        want=[p for p in range(4) if (sh[p]==qi['correct'])==right][0]
        for _ in range(40):  # FIGHT: the menu takes a moment to accept input
            if e.r8(self.QS+441)==1: break
            if e.r8(e.s('gActionSelectionCursor'))!=0: e.press('B',4,10); e.press('UP',4,8); e.press('LEFT',4,8)
            e.press('A',4,16)
        if e.r8(self.QS+441)!=1: return False,qi
        cur=e.r8(e.s('gMoveSelectionCursor'))
        for _ in range(6):
            cur=e.r8(e.s('gMoveSelectionCursor'))
            if cur==want: break
            if (cur&1)!=(want&1): e.press('RIGHT' if want&1 else 'LEFT',4,12)
            elif (cur>>1)!=(want>>1): e.press('DOWN' if want>>1 else 'UP',4,12)
        ok=(e.r8(e.s('gMoveSelectionCursor'))==want)
        e.press('A',4,20)
        return ok,qi
    def battle(self,policy=lambda n,qi:True,maxf=60000,verbose=True,on_q=None):
        """Play a quiz battle to the end. policy(n, qi) -> True right / False wrong / 'timeout' to let the clock run."""
        e=self.e; n=0; f=0; lastq=None; stuck=0; out=0; res=dict(questions=[],garbage=[],end=None)
        while f<maxf:
            if not self.in_battle():
                out+=1
                if out>40: res['end']='left-battle'; break
                e.run(4); f+=4; continue
            out=0
            if self.q_armed():
                qi=self.q_info(); stuck=0
                if on_q: on_q(qi)
                for k in ('prompt','expl'):
                    if '~' in qi[k]: res['garbage'].append((qi['ptr'],k))
                act=policy(n,qi); res['questions'].append((qi['ptr'],act,qi['pool'],qi['part'],qi['foe'],qi['species'],qi['topic'],self.foe()[1:],self.me()[1:]))
                if verbose: self.log(f"   Q{n} pool={qi['pool']} part={qi['part']} foe#{qi['foe']} sp={qi['species']} req={qi['required']} ans={qi['answered']} gym={qi['gym']} cap={qi['capture']} foeHP={self.foe()[1:]} myHP={self.me()[1:]} -> {act} :: {qi['prompt'][:70]!r}")
                n+=1
                if act=='timeout':
                    # fast: drop my HP to 1 and let the clock finish
                    for _ in range(40000):
                        e.run(30); f+=30
                        if not self.q_armed(): break
                else:
                    ok,_=self.answer(bool(act))
                    if not ok: res.setdefault('cursorfail',[]).append(qi['ptr'])
                    f+=100
                continue
            if e.r8(self.QS+434): e.press('A',4,10); f+=14; continue
            e.press('B',4,10); f+=14; stuck+=1
            if stuck>1500: res['end']='stuck'; break
        else: res['end']='timeout'
        return res

def _wait_idle(self,maxf=600):
    for i in range(maxf):
        self.e.run(1)
        if self.idle() and not self.fading():
            self.e.run(8)
            if self.idle(): return True
    return False
Game.wait_idle=_wait_idle
def _go(self,x,y,push=None,adjacent=False):
    """Walk to a tile; if push is set, keep holding that direction there (door mats) until the map changes."""
    m=self.loc()[:2]; r=self.walk_to(x,y,adjacent)
    self.wait_idle(400)
    if push and self.loc()[:2]==m and self.idle():
        self.e.keys={push}
        for _ in range(120):
            self.e.run(1)
            if not self.idle() or self.loc()[:2]!=m: break
        self.e.keys=set(); self.wait_idle(400)
    self.log(f'  go({x},{y}) -> {r}; now {self.loc()} idle={self.idle()} battle={self.in_battle()}')
    return r
Game.go=_go
def _talk(self,x,y,maxf=6000,key='A'):
    r=self.walk_to(x,y,adjacent=True); self.wait_idle(200)
    if r!='ok': self.log(f'  talk({x},{y}) walk -> {r}'); return r,[]
    self.face_to(x,y); self.e.press('A',4,10)
    return self.pump(maxf,key)
Game.talk=_talk

def _leave_screen(self,maxf=1500):
    """Out of a non-overworld, non-battle screen (naming screen etc.): START then A, then B."""
    f=0
    while f<maxf and not self.in_ow() and not self.in_battle():
        self.e.press('START',4,20); self.e.press('A',4,40); f+=68
    return self.in_ow()
Game.leave_screen=_leave_screen
def montage(paths,out,cols=4):
    import zlib,struct
    def rd(p):
        d=open(p,'rb').read(); i=8; idat=b''
        while i<len(d):
            n,t=struct.unpack('>I4s',d[i:i+8]); c=d[i+8:i+8+n]; i+=12+n
            if t==b'IHDR': W,H=struct.unpack('>II',c[:8])
            if t==b'IDAT': idat+=c
        raw=zlib.decompress(idat); return W,H,[raw[y*(W*3+1)+1:(y+1)*(W*3+1)] for y in range(H)]
    ims=[rd(p) for p in paths]; W,H=ims[0][0],ims[0][1]; rows=[]; nr=(len(ims)+cols-1)//cols
    blank=bytes(W*3)
    for r in range(nr):
        for y in range(H): rows.append(b'\0'+b''.join(ims[r*cols+c][2][y] if r*cols+c<len(ims) else blank for c in range(cols)))
    raw=b''.join(rows)
    def ch(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(out,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W*cols,H*nr,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,1))+ch(b'IEND',b''))

def _travel(self,x,y,push=None,adjacent=False,policy=None,tries=40):
    """Walk to a tile through whatever happens on the way: wild battles, trainers, scripts."""
    m=self.loc()[:2]; n=0
    for t in range(tries):
        r=self.walk_to(x,y,adjacent)
        if r=='event':
            k,_=self.pump(3000)
            if k=='battle':
                n+=1; res=self.battle(policy or (lambda i,qi:True),verbose=True)
                self.log('   battle end:',res['end'],'questions',len(res['questions']),'garbage',res['garbage'],'party',self.party())
                self.pump(3000)
            self.wait_idle(300)
            if not self.in_ow(): self.leave_screen(); self.pump(2000)
            if self.loc()[:2]!=m: break
            continue
        break
    self.wait_idle(300)
    if push and self.loc()[:2]==m and self.idle():
        self.e.keys={push}
        for _ in range(120):
            self.e.run(1)
            if not self.idle() or self.loc()[:2]!=m: break
        self.e.keys=set(); self.wait_idle(400)
    self.log(f'  travel({x},{y}) -> {r}; now {self.loc()} idle={self.idle()} battles={n}')
    return r
Game.travel=_travel

def _edge(self,d,policy=None):
    """Walk off the map edge in direction d (map connection)."""
    w,h,t=self.snapshot_grid(); W=w-15; H=h-14; m=self.loc()[:2]
    cands=[(x,0) for x in range(W)] if d=='UP' else [(x,H-1) for x in range(W)] if d=='DOWN' else [(0,y) for y in range(H)] if d=='LEFT' else [(W-1,y) for y in range(H)]
    cands=[c for c in cands if (t[c[0]+7+w*(c[1]+7)]&0xC00)==0]
    _,_,px,py=self.loc(); cands.sort(key=lambda c:abs(c[0]-px)+abs(c[1]-py))
    for c in cands:
        if self.path(*c) is not None:
            r=self.travel(c[0],c[1],push=d,policy=policy)
            if self.loc()[:2]!=m: return 'ok'
    return 'noedge'
Game.edge=_edge

# ---- lessons
def _in_lesson(self): return self.cb2()==(self.e.s('CB2_LessonViewer')|1)
Game.in_lesson=_in_lesson
def _viewer(self):
    e=self.e; v=e.r32(e.s('sViewer'))
    if not v: return None
    les=e.r32(v); lid=e.r16(v+8); card,item,choice,view=e.rd(v+10,4); passed=e.r8(v+15)
    cards=e.r32(les+4); n=e.r8(les+8); c=e.rd(cards+20*card,20)
    return dict(id=lid,card=card,item=item,choice=choice,view=view,passed=passed,n=n,type=c[2],detail=c[3],answer=c[4],nchoices=c[7],nitems=c[12],level=c[1])
Game.viewer=_viewer
def _do_lesson(self,shot=None,wrong_first=True,maxf=20000):
    """Inside the lesson viewer: visit every card, open details, miss the check once, then pass it. Returns a summary."""
    e=self.e; f=0; seen=set(); res=dict(cards=0,details=0,passed=False,problems=[])
    for _ in range(200):
        e.run(2)
        v=self.viewer()
        if v and not self.fading(): break
    if shot: e.run(20); e.shot(shot,1)
    v=self.viewer(); res['id']=v['id']; res['n']=v['n']; missed=not wrong_first; guard=0
    while self.in_lesson() and f<maxf:
        v=self.viewer(); guard+=1
        if guard>600: res['problems'].append('viewer loop guard'); break
        if v['view'] in (1,2): e.press('A',4,10); f+=14; continue
        if v['view']==4: e.press('A',4,10); f+=14; continue
        if v['view']==3: res['passed']=True; e.press('A',4,30); f+=34; continue
        key=(v['card'],v['item'])
        if key not in seen:
            seen.add(key)
            if v['type']!=1:
                e.press('A',4,10); f+=14   # detail (or next card when there is none)
                v2=self.viewer()
                if v2['view']==1: res['details']+=1; e.press('A',4,10)
                elif v2['card']!=v['card']: continue
        if v['type']==1:
            if v['nchoices']==0: res['problems'].append('check card with no choices'); break
            want=v['answer'] if missed else (v['answer']+1)%v['nchoices']
            for _ in range(8):
                if self.viewer()['choice']==want: break
                e.press('DOWN',4,10)
            if self.viewer()['choice']!=want: res['problems'].append('cannot highlight choice'); break
            e.press('A',4,14); missed=True; f+=60; continue
        e.press('RIGHT',4,10); f+=14
        v3=self.viewer()
        if v3 and (v3['card'],v3['item'])==key and v3['view']==0:
            e.press('DOWN',4,10)
            v4=self.viewer()
            if v4 and (v4['card'],v4['item'])==key:
                if v['card']==v['n']-1: res['problems'].append('last card is not a check: no way to pass'); e.press('B',4,30); break
                res['problems'].append(f"stuck on card {v['card']}"); e.press('B',4,30); break
    res['cards']=len({c for c,i in seen})
    for _ in range(300):
        e.run(1)
        if self.in_ow(): break
    return res
Game.do_lesson=_do_lesson

def _fight(self,x,y,policy=None,label=''):
    """Walk up to a trainer and fight (handles wild battles and being spotted on the way)."""
    self.log(f'-- trainer {label} at ({x},{y})')
    res=None
    for t in range(12):
        r=self.walk_to(x,y,adjacent=True)
        if r=='ok':
            self.wait_idle(100); self.face_to(x,y); self.e.press('A',4,10)
        k,_=self.pump(3000)
        if k=='battle':
            tr=self.e.r8(self.QS+4)
            res=self.battle(policy or (lambda i,qi:True))
            self.log('   battle end:',res['end'],'trainer' if tr else 'wild','questions',len(res['questions']),'garbage',res['garbage'],'party',self.party())
            self.pump(3000); self.wait_idle(300)
            if tr: return res
            continue
        if r=='ok': break
    return res
Game.fight=_fight
def _talk_at(self,px,py,d,maxf=4000):
    r=self.travel(px,py); self.face(d); self.e.run(4); self.e.press('A',4,10); return self.pump(maxf)
Game.talk_at=_talk_at

def _player_handlers(self):
    """Addresses of the player controller's menu handlers (static names repeat in other controllers)."""
    if not hasattr(self,'_ph'):
        mv=self.e.s('HandleInputChooseMove')&~1; best={}
        elf=self.e.rom.replace('.gba','.elf')
        for l in subprocess.run(['arm-none-eabi-nm',elf],capture_output=True,text=True).stdout.splitlines():
            p=l.split()
            if len(p)==3 and p[2] in ('HandleInputChooseAction','HandleInputChooseTarget'):
                a=int(p[0],16)&~1
                if a<mv and a>best.get(p[2],0): best[p[2]]=a
        self._ph={best['HandleInputChooseAction']:'action',mv:'move',best['HandleInputChooseTarget']:'target'}
    return self._ph
Game.player_handlers=_player_handlers
def _menu(self):
    e=self.e; tab=self.player_handlers()
    for b in (0,2):
        f=e.r32(e.s('gBattlerControllerFuncs')+4*b)&~1
        if f in tab: return b,tab[f]
    return 0,None
Game.menu=_menu
def _battle2(self,policy=lambda n,qi:True,maxf=60000,verbose=True,on_q=None):
    """State-machine battle driver (works for double battles). policy(n, qi) -> True/False/'timeout'."""
    e=self.e; n=0; f=0; stuck=0; out=0; res=dict(questions=[],garbage=[],end=None); pending=None
    while f<maxf:
        if not self.in_battle():
            out+=1
            if out>40: res['end']='left-battle'; break
            e.run(4); f+=4; continue
        out=0
        b,m=self.menu()
        if e.r8(self.QS+434): e.press('A',4,10); f+=14; continue
        if m=='action':
            if self.q_armed() and policy(n,self.q_info())=='timeout':
                e.run(60); f+=60; continue
            if e.r8(e.s('gActionSelectionCursor')+b)!=0: e.press('UP',4,8); e.press('LEFT',4,8)
            e.press('A',4,14); f+=18; stuck+=1
        elif m=='move':
            qi=self.q_info(); act=policy(n,qi)
            if on_q: on_q(qi)
            sh=qi['shuffle']; want=[p for p in range(4) if (sh[p]==qi['correct'])==bool(act)][0]
            for _ in range(6):
                cur=e.r8(e.s('gMoveSelectionCursor')+b)
                if cur==want: break
                if (cur&1)!=(want&1): e.press('RIGHT' if want&1 else 'LEFT',4,10)
                elif (cur>>1)!=(want>>1): e.press('DOWN' if want>>1 else 'UP',4,10)
            ok=e.r8(e.s('gMoveSelectionCursor')+b)==want
            res['questions'].append((qi['ptr'],act,qi['pool'],qi['part'],qi['foe'],qi['species'],qi['topic'],b,ok))
            if verbose: self.log(f"   Q{n} b{b} pool={qi['pool']} part={qi['part']} foe#{qi['foe']} req={qi['required']} ans={qi['answered']} gym={qi['gym']} cap={qi['capture']} foeHP={self.foe()[1:]} myHP={self.me()[1:]} -> {act}{'' if ok else ' CURSORFAIL'} :: {qi['prompt'][:60]!r}")
            n+=1; stuck=0
            e.press('A',4,16); f+=60
        elif m=='target':
            e.press('A',4,16); f+=20
        else:
            e.press('B',4,10); f+=14; stuck+=1
        if stuck>1500: res['end']='stuck'; break
    else: res['end']='timeout'
    return res
Game.battle2=_battle2
