from g import *
import collections
g=Game(); e=g.e; e.run(5); base=open('/tmp/base6.st','rb').read()
L=[('MAP_ROUTE22',25,5,'TRAINER_RIVAL_ROUTE22_EARLY_SQUIRTLE','Route22_Text_EarlyRivalDefeat'),
('MAP_CERULEAN_CITY',22,6,'TRAINER_RIVAL_CERULEAN_SQUIRTLE','CeruleanCity_Text_RivalDefeat'),
('MAP_SSANNE_2F_CORRIDOR',30,4,'TRAINER_RIVAL_SS_ANNE_SQUIRTLE','SSAnne_2F_Corridor_Text_RivalDefeat'),
('MAP_POKEMON_TOWER_2F',15,6,'TRAINER_RIVAL_POKEMON_TOWER_SQUIRTLE','PokemonTower_2F_Text_RivalDefeat'),
('MAP_SILPH_CO_7F',3,9,'TRAINER_RIVAL_SILPH_SQUIRTLE','SilphCo_7F_Text_RivalDefeat'),
('MAP_SILPH_CO_11F',6,10,'TRAINER_BOSS_GIOVANNI_2','SilphCo_11F_Text_GiovanniDefeat'),
('MAP_ROUTE22',25,5,'TRAINER_RIVAL_ROUTE22_LATE_SQUIRTLE','Route22_Text_LateRivalDefeat'),
('MAP_POKEMON_LEAGUE_LORELEIS_ROOM',6,7,'TRAINER_ELITE_FOUR_LORELEI','PokemonLeague_LoreleisRoom_Text_Defeat'),
('MAP_POKEMON_LEAGUE_BRUNOS_ROOM',6,7,'TRAINER_ELITE_FOUR_BRUNO','PokemonLeague_BrunosRoom_Text_Defeat'),
('MAP_POKEMON_LEAGUE_AGATHAS_ROOM',6,7,'TRAINER_ELITE_FOUR_AGATHA','PokemonLeague_AgathasRoom_Text_Defeat'),
('MAP_POKEMON_LEAGUE_LANCES_ROOM',6,9,'TRAINER_ELITE_FOUR_LANCE','PokemonLeague_LancesRoom_Text_Defeat'),
('MAP_POKEMON_LEAGUE_CHAMPIONS_ROOM',6,12,'TRAINER_CHAMPION_FIRST_SQUIRTLE','PokemonLeague_ChampionsRoom_Text_Defeat')]
for m,x,y,tr,txt in L:
    e.load(base); e.run(2)
    if 'LEAGUE' in m: g.script("\tsetvar VAR_MAP_SCENE_POKEMON_LEAGUE, 1\n\tend")
    ok=g.warp(m,x,y)
    if not g.idle(): g.pump(4000,quiet=True)
    if not g.idle(): print(tr,'NOT IDLE after warp'); continue
    g.script(f"\ttrainerbattle_no_intro {tr}, {txt}\n\tend",wait=False)
    k,_=g.pump(2500,quiet=True)
    if k!='battle': print(tr,'NO BATTLE',k); continue
    qs=[]
    res=g.battle2(lambda n,qi: n%5!=3,verbose=False,on_q=lambda qi: qs.append((qi['foe'],qi['required'],qi['part'],qi['pool'],qi['topic'],'~' in qi['prompt']+qi['expl'])),maxf=120000)
    k,t=g.pump(4000,quiet=True)
    foes=collections.OrderedDict()
    for q in qs: foes.setdefault(q[0],[]).append(q[2])
    print(tr[8:],'end',res['end'],'after',k,'outcome',e.r8(e.s('gBattleOutcome')),'nq',len(qs),'req',sorted({q[1] for q in qs}),'pool',sorted({q[3] for q in qs}),'garbage',any(q[5] for q in qs),'parts/foe',{k:len(v) for k,v in foes.items()},'party',[p[2] for p in g.party()])
