"""Checks the answers to a report against the rules as they are now: what was called good has to be kept, and what was called bad passed over."""
import collections, json, subprocess
import lab
R = json.load(open(lab.H + '/report.json')); L = json.load(open(lab.H + '/links.json')); A = {}
for l in open(lab.answers_file()): a = json.loads(l); A[a['id']] = a['says']
wanted = []
for p in R:
    for part, wish in (('works', 'keep'), ('fails', 'drop'), ('better', 'keep')):
        for i, f in enumerate(p[part]):
            if A.get(f"{p['name']}/{part}/{i}") != 'right': continue
            wanted += [(s, wish, f['title']) for s in ([f['after']] if part == 'better' else f['examples'])]
    for i, f in enumerate(p.get('shown', [])):
        if says := A.get(f"{p['name']}/shown/{i}"): wanted.append((f['title'], 'drop' if says == 'right' else 'keep', 'an example of Linjal'))
out = subprocess.run([lab.ENGINE, 'judge'], input=''.join(L[s] + '\n' for s, _, _ in wanted), capture_output=True, text=True, check=True).stdout
count = collections.Counter()
for (spec, wish, title), l in zip(wanted, out.splitlines()):
    odd, scarce, worth = l.split(); got = 'drop' if odd == '1' or float(worth) < 1 else 'seldom' if scarce == '1' else 'keep'
    count[wish, got] += 1
    if wish != got: print(f'{wish}, but {got} (worth {worth}): {spec} | {title}')
for (wish, got), n in sorted(count.items()): print(f'to {wish}: {n} {got}')
