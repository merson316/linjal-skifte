"""report.py RESULT.json: makes report.json out of the swarm's result, with random throws that each rule hits,
and Linjal's examples that the app's rules pass over, for the user to say of each if it should be"""
import sys, glob, json, os, concurrent.futures as cf
import lab
r = json.load(open(sys.argv[1])); r = r.get('result', r); r = json.loads(r) if isinstance(r, str) else r
P, bad = {}, []
for g in r['groups']:
    for p in g['patterns']:
        n = next((x for x in lab.NAMES if x.lower() == p['name'].lower()), None)
        if n: p['name'] = n; p['checked'] = g['checked']; P[n] = p
        else: bad.append(p['name'])
def ok(s):
    try: return not s.startswith('/') and lab.draw([lab.link_of(s)], 96, 54)[0] is not None
    except (Exception, SystemExit): return False
def fill(p):
    out = []
    for kind in ('works', 'fails'):
        for f in p[kind]:
            b = [s for s in f['examples'] if not ok(s)]; out += b; f['examples'] = [s for s in f['examples'] if s not in b][:4]
    for f in p['better']:
        for k in ('before', 'after'):
            if not ok(f[k]): out.append(f[k]); f['broken'] = True
    p['better'] = [f for f in p['better'] if not f.get('broken')]
    for q in p['questions']: q['examples'] = [s for s in q['examples'] if ok(s)][:4]
    for f in p['fails']:
        f['hits'] = []; f['share'] = None
        if not f['rule']: continue
        try:
            D = lab.deals(lab.kind_of(p['name']), -1, 10000, 300); h = [i for i, l in D if lab.test(f['rule'], l)]
            f['hits'] = [f"{p['name']}:any:{i}" for i in h[:8]]; f['share'] = [len(h), len(D)]
            M = lab.marks(p['name']); f['marks'] = {m: [sum(lab.test(f['rule'], q['link']) for q in M if q['mark'] == m), sum(q['mark'] == m for q in M)] for m in ('bad', 'good')}
        except Exception as e: out.append(f"{p['name']}: {f['rule']}: {e}")
    return out
with cf.ThreadPoolExecutor(6) as x:
    for o in x.map(fill, P.values()): bad += o
def passed_over(name):
    x = lab.examples(name); return [f'{name}:example:{n}' for (n, _), j in zip(x, lab.judged([l for _, l in x])) if j[0]]
said = {a['title'] for f in glob.glob(lab.ANSWERS + '/answers-*.jsonl') for a in map(json.loads, open(f)) if a['id'].startswith(lab.EXAMPLES) and a['says']}
with cf.ThreadPoolExecutor(6) as x: odd = [s for l in x.map(passed_over, lab.NAMES) for s in l if s not in said]
if odd: P[lab.EXAMPLES] = {'name': lab.EXAMPLES, 'verdict': "These are on linjal.app, made by hand to show a pattern at its best, but Skifte's rules pass over wallpapers like them.",
    'idea': 'the best of each pattern', 'works': [], 'fails': [], 'better': [], 'questions': [], 'shown': [{'title': s, 'examples': [s]} for s in odd]}
print(len(odd), 'examples of Linjal passed over that nobody has answered for')
# A number stands for another wallpaper once the rules have changed, so answers.py needs the links.
L = {s: lab.link_of(s) for p in P.values() for k in ('works', 'fails', 'better', 'shown') for f in p.get(k, []) for s in f.get('examples', []) + [f[x] for x in ('before', 'after') if x in f]}
json.dump(L, open(lab.H + '/links.json', 'w'))
json.dump([P[n] for n in [*lab.NAMES, lab.EXAMPLES] if n in P], open(lab.H + '/report.json', 'w'))
print(len(P), 'patterns; without:', [n for n in lab.NAMES if n not in P]); print('dropped:', bad)
