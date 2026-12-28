# Gym leaders ask every scenario part: answer everything right and fast
# (double damage) and list the parts asked per Pokemon.
from g import *
import collections
g=Game(); e=g.e; e.run(5); base=open('/tmp/base6.st','rb').read()
L=[('MAP_PEWTER_CITY_GYM',6,12,'TRAINER_LEADER_BROCK','PewterCity_Gym_Text_BrockDefeat'),
('MAP_CERULEAN_CITY_GYM',5,12,'TRAINER_LEADER_MISTY','CeruleanCity_Gym_Text_MistyDefeat'),
('MAP_VIRIDIAN_CITY_GYM',17,21,'TRAINER_LEADER_GIOVANNI','ViridianCity_Gym_Text_GiovanniDefeat')]
for wrong in (False,True):
  for m,x,y,tr,txt in L:
    e.load(base); e.run(2)
    g.warp(m,x,y)
    if not g.idle(): g.pump(4000,quiet=True)
    g.script(f"\ttrainerbattle_no_intro {tr}, {txt}\n\tend",wait=False)
    k,_=g.pump(2500,quiet=True)
    if k!='battle': print(tr,'NO BATTLE',k); continue
    qs=[]
    res=g.battle2((lambda n,qi: n!=1) if wrong else (lambda n,qi: True),verbose=False,on_q=lambda qi: qs.append((qi['foe'],qi['required'],qi['part'])),maxf=120000)
    g.pump(4000,quiet=True)
    foes=collections.OrderedDict()
    for q in qs: foes.setdefault(q[0],[]).append(q[2])
    print(tr[8:],'one miss' if wrong else 'all right','end',res['end'],'outcome',e.r8(e.s('gBattleOutcome')),'req',sorted({q[1] for q in qs}),'parts/foe',dict(foes))
