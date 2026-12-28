import json,glob,re,os
import os
G=os.environ.get('QUIZ_GAME_DIR') or os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..','..'))
def allscripts():
    labels={}
    for sp in glob.glob(f'{G}/data/maps/*/scripts.inc')+glob.glob(f'{G}/data/scripts/*.inc')+[f'{G}/data/event_scripts.s']:
        cur=None
        for line in open(sp):
            mm=re.match(r'^(\w+)::?',line)
            if mm: cur=mm.group(1); labels[cur]=[]
            elif cur: labels[cur].append(line.strip())
    return labels
def trainers():
    L=allscripts(); out=[]
    for mp in sorted(glob.glob(f'{G}/data/maps/*/map.json')):
        d=json.load(open(mp)); m=os.path.basename(os.path.dirname(mp))
        for i,o in enumerate(d.get('object_events',[])):
            body=L.get(o.get('script',''),[])
            tb=[b for b in body[:12] if b.startswith('trainerbattle')]
            if not tb: continue
            mm=re.match(r'(trainerbattle\w*)\s+(TRAINER_\w+)',tb[0])
            out.append(dict(map=m,id=d['id'],n=i+1,x=o['x'],y=o['y'],script=o['script'],kind=mm.group(1) if mm else tb[0],trainer=mm.group(2) if mm else '?',ttype=o.get('trainer_type',''),flag=o.get('flag','0'),move=o.get('movement_type',''),sight=o.get('trainer_sight_or_berry_tree_id','0')))
    return out
if __name__=='__main__':
    T=trainers(); print(len(T))
    import collections
    print(collections.Counter(t['kind'] for t in T)); print(collections.Counter(t['ttype'] for t in T)); print(len({t['map'] for t in T}))
    print(collections.Counter(t['flag']!='0' for t in T))
