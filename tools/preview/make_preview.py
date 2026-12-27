"""Builds preview pages of the tree with example data and screenshots them with headless Edge (no game needed).

    python -I tools/preview/make_preview.py      -> tools/preview/Baum-Vorschau.{html,png}, Baum-Uebersicht.{html,png}"""
import json, subprocess, sys, os
from collections import deque
from pathlib import Path

P = Path(__file__).resolve().parent.parent.parent
OUT = P / 'tools' / 'preview'
EDGE = r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'
PROFILE = Path(os.environ.get('TEMP', '.')) / 'pfade-edge-preview'
d = json.loads((P / 'data' / 'tree.json').read_text(encoding='utf-8'))
N = {n['id']: n for n in d['nodes']}
TN = {t['id']: t for t in d['trainers']}


def path(a, b):
    prev, q = {a: None}, deque([a])
    while q:
        c = q.popleft()
        if c == b: break
        for l in N[c]['links']:
            if l not in prev: prev[l] = c; q.append(l)
    out, c = [], b
    while c: out.append(c); c = prev[c]
    return out


def state(mode, learned, trainer, cls='ranger', points=5, earned=14):
    nodes = []
    for n in d['nodes']:
        t = TN.get(n['trainer'], {})
        can = mode == 'trainer' and n['id'] not in learned and n['trainer'] == trainer and n['type'] != 'start' and any(l in learned for l in n['links'])
        why = '' if can else (f"{{0}} ({{1}}) teaches this.\x1f{t.get('name', '')}\x1f{t.get('place', '')}" if n['trainer'] != trainer else 'Not connected to your tree.')
        nodes.append(dict(id=n['id'], name=n['name'], type=n['type'], x=n['x'], y=n['y'], links=n['links'], desc=n['desc'], trainer=n['trainer'],
                          trainerName=t.get('name', ''), place=t.get('place', ''), learned=n['id'] in learned,
                          cost=100 if n['type'] == 'notable' else 2000 if n['type'] == 'keystone' else 50, minLevel=n.get('minLevel', 0),
                          requires=n.get('requires', ''), icon=n.get('icon', ''), elem=n.get('elem', ''), canLearn=can, canUnlearn=False, why=why))
    tr = TN[trainer]
    return dict(mode=mode, trainer=dict(id=trainer, name=tr['name'], place=tr['place'], classes=tr['classes']), cls=cls, points=points, earned=earned,
                gold=1234, level=earned + 1, soulcore=False, message='', classes=[dict(id=c['id'], name=c['name'], start=c['start'], desc=c['desc']) for c in d['classes']], nodes=nodes)


def page(name, st, extra=''):
    h = (P / 'view' / 'Pfade' / 'index.html').read_text(encoding='utf-8')
    f = OUT / f'{name}.html'
    f.write_text(h.replace('</body>', '<script>render(' + json.dumps(st, ensure_ascii=False) + ');' + extra + '</script></body>'), encoding='utf-8')
    subprocess.run([EDGE, '--headless=new', '--disable-gpu', f'--user-data-dir={PROFILE}', '--window-size=1600,900', '--virtual-time-budget=3000',
                    f'--screenshot={OUT / (name + ".png")}', f.as_uri()], capture_output=True, timeout=60)
    print(OUT / (name + '.png'))


# 1) at Faendal: a fresh ranger
page('Baum-Vorschau', state('trainer', {'start_ranger'}, 'faendal', points=6, earned=6))
# 2) overview: a frost archer at level 30 (bow ring -> Frostspitzen, over the core to Eiskalte Hand)
L = set()
for a, b in [('start_ranger', 'bow_conv_frost'), ('start_ranger', 'bow_eagle'), ('start_ranger', 'frost_hand'), ('frost_hand', 'frost_heart')]:
    L |= set(path(a, b))
page('Baum-Uebersicht', state('view', L, 'faendal', points=29 - len(L) + 1, earned=29),
     'V.z=0.235;SEL="frost_hand";draw();side();var t=$("tree");V.x=t.clientWidth/2-1800*V.z;V.y=t.clientHeight/2-1800*V.z+10;applyView(false);')
print('learned in overview:', len(L))
# 3) the same as 1) in German (Polyglot table data/Polyglot/GERMAN.json)
de = (P / 'data' / 'Polyglot' / 'GERMAN.json').read_text(encoding='utf-8')
page('Baum-Vorschau-DE', state('trainer', {'start_ranger'}, 'faendal', points=6, earned=6), 'setLang(' + de + ');SEL="p001";draw();side();')
