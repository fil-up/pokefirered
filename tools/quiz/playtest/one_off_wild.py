from g import *
import sys
g=Game(); e=g.e; e.run(5); base=open('/tmp/base6.st','rb').read()
def run(name,scr,policy,mapwarp=None,maxf=40000):
    e.load(base); e.run(2)
    if mapwarp: g.warp(*mapwarp)
    n0=len(g.party())
    g.script(scr,wait=False)
    k,_=g.pump(2500,quiet=True)
    if k!='battle': print(name,'NO BATTLE',k); return
    qs=[]
    res=g.battle2(policy,verbose=False,on_q=lambda qi: qs.append((qi['required'],qi['answered'],qi['capture'],qi['topic'],qi['prompt'][:30])),maxf=maxf)
    k,t=g.pump(4000,quiet=True)
    if not g.in_ow(): g.leave_screen(); k,t2=g.pump(3000,quiet=True); t+=t2
    print(name,'end',res['end'],'after',k,'nq',len(qs),'req',sorted({q[0] for q in qs}),'outcome',e.r8(e.s('gBattleOutcome')),'party',len(g.party()),'box?', [x.replace('\\n',' ')[:50] for x in t][:3], 'topics',sorted({q[3] for q in qs}), 'distinctQ',len({q[4] for q in qs}))
wild=lambda sp,lv: f"\tsetwildbattle {sp}, {lv}\n\tdowildbattle\n\tend"
leg=lambda sp,lv: f"\tsetwildbattle {sp}, {lv}\n\tspecial StartLegendaryBattle\n\twaitstate\n\tend"
right=lambda n,qi: True
mix=lambda n,qi: n not in (1,4)
run('snorlax-right',wild('SPECIES_SNORLAX',30),right,('MAP_ROUTE12',14,71))
run('snorlax-mix',wild('SPECIES_SNORLAX',30),mix,('MAP_ROUTE12',14,71))
run('electrode',wild('SPECIES_ELECTRODE',34),right,('MAP_POWER_PLANT',10,10))
run('hypno',wild('SPECIES_HYPNO',30),right,('MAP_THREE_ISLAND_BERRY_FOREST',10,10))
run('zapdos',leg('SPECIES_ZAPDOS',50),right,('MAP_POWER_PLANT',10,10))
run('mewtwo',leg('SPECIES_MEWTWO',70),right,('MAP_CERULEAN_CAVE_B1F',10,10))
run('articuno',leg('SPECIES_ARTICUNO',50),right,('MAP_SEAFOAM_ISLANDS_B4F',10,10))
run('snorlax-timeout',wild('SPECIES_SNORLAX',30),lambda n,qi:'timeout',('MAP_ROUTE12',14,71),maxf=400000)
