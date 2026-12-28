import json,glob,re,os
import os
G=os.environ.get('QUIZ_GAME_DIR') or os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..','..'))
def spots():
    out=[]
    for sp in sorted(glob.glob(f'{G}/data/maps/*/scripts.inc')):
        m=os.path.basename(os.path.dirname(sp)); txt=open(sp).read()
        # script label -> has lessonmenu
        labels={}
        cur=None
        for line in txt.splitlines():
            mm=re.match(r'^(\w+)::',line)
            if mm: cur=mm.group(1); labels[cur]=[]
            elif cur: labels[cur].append(line.strip())
        les={l for l,b in labels.items() if any(x.startswith('lessonmenu') for x in b[:6])}
        if not les: continue
        d=json.load(open(f'{G}/data/maps/{m}/map.json'))
        for i,o in enumerate(d['object_events']):
            if o.get('script') in les: out.append(dict(map=m,id=d['id'],kind='obj',n=i+1,x=o['x'],y=o['y'],script=o['script'],flag=o.get('flag','0'),body=labels[o['script']],move=o.get('movement_type','')))
        for b in d.get('bg_events',[]):
            if b.get('script') in les: out.append(dict(map=m,id=d['id'],kind='bg',n=0,x=b['x'],y=b['y'],script=b['script'],flag='0',body=labels[b['script']],facing=b.get('player_facing_dir','')))
        found={o['script'] for o in out if o['map']==m}
        for l in les-found: out.append(dict(map=m,id=d['id'],kind='?',n=0,x=-1,y=-1,script=l,flag='0',body=labels[l]))
    return out
if __name__=='__main__':
    s=spots(); print(len(s))
    import collections
    print(collections.Counter(o['kind'] for o in s))
    for o in s: print(o['map'],o['kind'],o['n'],o['x'],o['y'],o['script'].split('EventScript_')[-1],o['flag'],'|',' ; '.join(o['body'][:5])[:110])
