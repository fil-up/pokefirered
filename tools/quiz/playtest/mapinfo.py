import json,sys,glob,os
import os
G=os.environ.get('QUIZ_GAME_DIR') or os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..','..'))
def info(m,objs=True):
    d=json.load(open(f'{G}/data/maps/{m}/map.json'))
    lay=[l for l in json.load(open(f'{G}/data/layouts/layouts.json'))['layouts'] if l.get('id')==d['layout']][0]
    print(f"== {m} {d['id']} {lay['width']}x{lay['height']} conn={[(c['direction'],c['map'],c['offset']) for c in (d.get('connections') or [])]}")
    print('  warps',[(i,w['x'],w['y'],w['dest_map'].replace('MAP_','')) for i,w in enumerate(d['warp_events'])])
    if d.get('coord_events'): print('  coord',[(c['x'],c['y'],c.get('script','')[-40:]) for c in d['coord_events']])
    if objs:
        print('  obj',[(i+1,o['x'],o['y'],o.get('script','').split('EventScript_')[-1],o.get('trainer_type','')[13:],o.get('flag','')[5:]) for i,o in enumerate(d['object_events'])])
        print('  bg',[(b['x'],b['y'],b.get('script','').split('EventScript_')[-1]) for b in d.get('bg_events',[])])
if __name__=='__main__':
    for m in sys.argv[1:]: info(m)
