#!/usr/bin/env python3
"""A lab for Skifte's wallpapers. Every command that draws prints the path of a PNG: open it with Read.

lab.py options PATTERN                 its styles, and every setting with the values that random throws give it
lab.py deal PATTERN [--set S] [--n 20] [--from 0] [--where EXPR]     a sheet of random wallpapers as the app picks them
                                       S: a colour set by name, "focus" (default: the four focus sets in turn) or "any"
lab.py sweep SPEC path=v1,v2,...  [path2=...]     the same wallpaper with settings changed, in every combination (at most 20)
lab.py specs SPEC SPEC ...             a sheet of just these
lab.py show SPEC [--shape 1920x1080]   one, large. Other shapes worth a try: 3440x1440, 1440x2560
lab.py json SPEC                       its settings
lab.py rule PATTERN EXPR [--from 0]    how many of 300 random throws EXPR hits, and how many that the user marked bad or good by hand;
                                       draws a sheet of throws it hits and a sheet of those it doesn't
lab.py marks PATTERN                   sheets of what the user marked bad and (some of) what they marked good
lab.py examples PATTERN                the examples on linjal.app, made by hand to show the pattern at its best, and which of them Skifte's rules pass over

SPEC is PATTERN:SET:N, as under each tile (or PATTERN:example:NAME), with changes after it: "Waves:Deep sea:12;height=0.3;variant=lines" (nested: "ridgelines.sky=sun").
EXPR is Python over the settings as `p`: 'p.variant == "bands" and p.height > 0.4', 'p.ridgelines.roomBeside > 0.1', 'light(p.colors[0]) > 0.5'.
A change to a value that doesn't exist gives a tile that says UNREADABLE.
After a change to the engine or its rules, delete the folder "cache" in the folder of the round."""
import argparse, ast, base64, collections, glob, hashlib, itertools, json, os, subprocess, sys, time
from PIL import Image, ImageDraw, ImageFont
R = os.path.dirname(os.path.abspath(__file__)); ENGINE = os.path.join(R, '../../build/review')  # make build/review
H = os.path.expanduser(os.environ.get('REVIEW', '~/scratch/linjal-skifte-review/new'))  # what it draws and keeps: delete it after a round
for d in ('cache', 'out'): os.makedirs(f'{H}/{d}', exist_ok=True)
NAMES = subprocess.run([ENGINE, 'names'], capture_output=True, text=True, check=True).stdout.splitlines()
SETS = ['Dusk','Deep sea','Ember','Forest','Candy','Ice','Neon','Clay','Ink','Orchard','Plum','Paper','Primary','Sunset','Print','Rust Belt','Game Show']
FOCUS = ['Deep sea', 'Sunset', 'Ink', 'Paper']; MARKS = os.path.expanduser('~/data/linjal-skifte/marks/marks.jsonl')
class Obj(dict):
    def __getattr__(s, k):
        if k.startswith('__'): raise AttributeError(k)
        v = s.get(k); return Obj(v) if isinstance(v, dict) else v
def light(h): return sum(int(h[i:i+2], 16) * w for i, w in ((1, .299), (3, .587), (5, .114))) / 255
def kind_of(name):
    m = [i for i, n in enumerate(NAMES) if n.lower() == name.lower()]
    if not m: sys.exit(f'no pattern {name!r}: ' + ', '.join(NAMES))
    return m[0]
def set_of(s):
    if s == 'any': return -1
    m = [i for i, n in enumerate(SETS) if n.lower() == s.lower()]
    if not m: sys.exit(f'no set {s!r}: any, ' + ', '.join(SETS))
    return m[0]
def dec(link): x = link.split('#', 1)[1]; return json.loads(base64.urlsafe_b64decode(x + '=' * (-len(x) % 4)))
def enc(d): return 'https://linjal.app/patterns#' + base64.urlsafe_b64encode(json.dumps(d, separators=(',', ':')).encode()).decode().rstrip('=')
def deals(k, s, a, n):
    """n links from a on, kept in blocks of 20"""
    out = {}
    for b in range(a // 20, (a + n - 1) // 20 + 1):
        f = f'{H}/cache/{k}_{s}_{b}'
        if not os.path.exists(f):
            r = subprocess.run([ENGINE, 'deal', str(k), str(s), str(b * 20), '20'], capture_output=True, text=True, check=True).stdout
            t = f'{f}.{os.getpid()}'; open(t, 'w').write(r); os.replace(t, f)
        for l in open(f):
            i, link = l.rstrip('\n').split(' ', 1)
            if link: out[int(i)] = link
    return [(i, out[i]) for i in range(a, a + n) if i in out]
def value(t):
    try: return json.loads(t)
    except ValueError: return t
def link_of(spec):
    base, *changes = spec.split(';'); name, s, n = base.rsplit(':', 2)
    if s == 'mark': link = next(m['link'] for m in marks(name) if m['n'] == int(n))
    elif s == 'example': link = dict(examples(name))[n]
    else: link = deals(kind_of(name), set_of(s), int(n), 1)[0][1]
    if not changes: return link
    d = dec(link)
    for c in changes:
        path, v = c.strip().split('=', 1); o = d['pattern']; *up, last = path.split('.')
        for u in up: o = o[int(u)] if isinstance(o, list) else o.setdefault(u, {})
        if isinstance(o, list): o[int(last)] = value(v)
        else:
            if last not in o: print(f'note: {path} is not a setting this pattern has; it has {", ".join(o)}')
            o[last] = value(v)
    return enc(d)
def draw(links, w, h, sw=1920, sh=1080):
    out = subprocess.run([ENGINE, 'draw', str(sw), str(sh), str(w), str(h)], input='\n'.join(links).encode() + b'\n', capture_output=True, timeout=300).stdout
    z = w * h * 3 + 1; return [Image.frombytes('RGB', (w, h), out[i*z+1:(i+1)*z]) if out[i*z:i*z+1] == b'\1' else None for i in range(len(links))]
def sheet(items, title):
    """items: (label, link)"""
    f = ImageFont.load_default(13); W, T, L = 384, 216, 18; rows = (len(items) + 3) // 4; o = Image.new('RGB', (4 * W + 12, rows * (T + L + 4) + 20), '#555'); d = ImageDraw.Draw(o); d.text((4, 2), title, fill='white', font=f)
    for i, (im, (label, _)) in enumerate(zip(draw([l for _, l in items], W, T), items)):
        x, y = i % 4 * (W + 4), 20 + i // 4 * (T + L + 4)
        if im: o.paste(im, (x, y))
        else: d.text((x + 120, y + 90), 'UNREADABLE', fill='red', font=f)
        d.text((x + 2, y + T + 1), label[:58], fill='white', font=f)
    return save(o, title + str(items))
def save(o, key): p = f'{H}/out/{hashlib.md5(key.encode()).hexdigest()[:12]}.png'; o.save(p); return p
ANSWERS = os.path.dirname(MARKS)
def answers_file():
    os.makedirs(ANSWERS, exist_ok=True)
    return f'{ANSWERS}/answers-{time.strftime("%Y-%m-%d", time.localtime(os.path.getmtime(H + "/report.json")))}.jsonl'
def marks(name):
    k = kind_of(name); M = {}
    for l in open(MARKS) if os.path.exists(MARKS) else ():
        m = json.loads(l)
        if m['kind'] == k: M[m['n']] = m
    return [m for m in M.values() if m['mark'] != 'none']
def examples(name):
    """(name, link) of each example that Linjal has of a pattern, still, as Skifte draws it"""
    kind = dec(deals(kind_of(name), -1, 0, 20)[0][1])['pattern']['kind']; out = []
    for f in sorted(glob.glob(os.path.join(R, '../../reference/linjal/examples/patterns/*.json'))):
        d = json.load(open(f))
        if d.get('pattern', {}).get('kind') == kind: out.append((os.path.basename(f)[:-5], enc({x: d[x] for x in ('v', 'pattern', 'width', 'height') if x in d})))
    whole = subprocess.run([ENGINE, 'whole'], input=''.join(l + '\n' for _, l in out), capture_output=True, text=True, check=True).stdout.splitlines()
    return [(n, l) for (n, _), l in zip(out, whole) if l]  # without those that Skifte can't draw, such as ones that repeat
EXAMPLES = "Linjal's examples"  # their page in the report
def judged(links):
    """what the rules of the app say of each: (is odd, is scarce)"""
    out = subprocess.run([ENGINE, 'judge'], input='\n'.join(links) + '\n', capture_output=True, text=True, check=True).stdout.splitlines()
    return [tuple(x == '1' for x in l.split()[:2]) for l in out]
HELPERS = {'light': light, 'len': len, 'min': min, 'max': max, 'any': any, 'all': all, 'abs': abs, 'sum': sum, 'int': int}
NODES = (ast.Expression, ast.BoolOp, ast.boolop, ast.UnaryOp, ast.unaryop, ast.Compare, ast.cmpop, ast.BinOp, ast.Add, ast.Sub, ast.Mult, ast.Div, ast.Mod, ast.Pow, ast.Constant,
         ast.Name, ast.expr_context, ast.Attribute, ast.Subscript, ast.Slice, ast.List, ast.Tuple, ast.IfExp, ast.Call, ast.GeneratorExp, ast.ListComp, ast.comprehension)
def setting(of, name):
    if not isinstance(of, dict): raise ValueError(f'no settings to take {name} from')
    return of.get(name)
class Dots(ast.NodeTransformer):
    """A dot only ever looks a setting up, and never something of Python's own."""
    def visit_Attribute(self, n):
        return ast.copy_location(ast.Call(ast.Name('_setting', ast.Load()), [self.visit(n.value), ast.Constant(n.attr)], []), n)
def compiled(expr):
    """A rule comes from a reviewer that is a model, so nothing but sums and comparisons of settings gets through."""
    tree = ast.parse(expr.strip(), mode='eval')
    for n in ast.walk(tree):
        if (not isinstance(n, NODES) or (isinstance(n, ast.Attribute) and (n.attr.startswith('_') or not isinstance(n.ctx, ast.Load))) or (isinstance(n, ast.Name) and (n.id.startswith('_') or (not isinstance(n.ctx, ast.Load) and n.id in (*HELPERS, 'p'))))
                or (isinstance(n, ast.BinOp) and isinstance(n.op, ast.Pow) and not (isinstance(n.right, ast.Constant) and n.right.value in (2, 3)))
                or (isinstance(n, ast.Call) and not (isinstance(n.func, ast.Name) and n.func.id in HELPERS))): raise ValueError(f'not allowed in a rule: {ast.unparse(n)}')
    return compile(ast.fix_missing_locations(Dots().visit(tree)), 'rule', 'eval')
def test(expr, link): return bool(eval(compiled(expr), {'__builtins__': {}, **HELPERS, '_setting': setting, 'p': Obj(dec(link)['pattern'])}))
def walk(o, pre=''):
    for k, v in o.items():
        if isinstance(v, dict): yield from walk(v, pre + k + '.')
        elif isinstance(v, list) and v and isinstance(v[0], (dict, list)): yield pre + k + ' (list, how many)', len(v)
        elif isinstance(v, list): yield pre + k, json.dumps(v)
        else: yield pre + k, v
def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); a.add_argument('do'); a.add_argument('what', nargs='+'); a.add_argument('--set', default='focus'); a.add_argument('--n', type=int, default=20); a.add_argument('--from', type=int, default=0, dest='start'); a.add_argument('--where'); a.add_argument('--shape', default='1920x1080'); a = a.parse_args(); w = a.what
    if a.do == 'options':
        k = kind_of(w[0]); D = deals(k, -1, 0, 300); S = collections.defaultdict(list)
        for _, l in D:
            for key, v in walk(dec(l)['pattern']): S[key].append(v)
        for key, v in S.items():
            if key in ('kind', 'seed', 'colors'): continue
            c = collections.Counter(map(str, v))
            if len(c) == 1: print(f'{key}: always {v[0]}')
            elif len(c) > 14 and all(isinstance(x, (int, float)) for x in v): s = sorted(v); print(f'{key}: {s[0]} to {s[-1]}, usually {s[len(s)//10]} to {s[len(s)*9//10]}, middle {s[len(s)//2]}')
            else: print(f'{key}: ' + ', '.join(f'{x} {n*100//len(v)}%' for x, n in c.most_common(30)))
    elif a.do == 'deal':
        k, items, n = kind_of(w[0]), [], a.start; sets = FOCUS if a.set == 'focus' else [a.set]
        while len(items) < min(a.n, 20) and n < a.start + 600:
            s = sets[n % len(sets)]
            for i, l in deals(k, set_of(s), n, 1):
                if not a.where or test(a.where, l): items.append((f'{NAMES[k]}:{s}:{i}', l))
            n += 1
        print(sheet(items, f'{NAMES[k]} {a.set} {a.where or ""}') if items else 'none found in 600')
    elif a.do in ('sweep', 'specs'):
        if a.do == 'specs': items = [(s, link_of(s)) for s in w[:20]]
        else:
            axes = [(c.split('=', 1)[0], c.split('=', 1)[1].split(',')) for c in w[1:]]; items = []
            for v in list(itertools.product(*[x[1] for x in axes]))[:20]: ch = ';'.join(f'{x[0]}={y}' for x, y in zip(axes, v)); items.append((ch, link_of(w[0] + ';' + ch)))
        print(sheet(items, w[0]))
    elif a.do == 'show':
        sw, sh = map(int, a.shape.split('x')); z = min(1400 / sw, 1000 / sh); im = draw([link_of(w[0])], int(sw * z), int(sh * z), sw, sh)[0]; print(save(im, w[0] + a.shape) if im else 'UNREADABLE')
    elif a.do == 'json': print(json.dumps(dec(link_of(w[0]))['pattern'], indent=1))
    elif a.do == 'rule':
        k = kind_of(w[0]); D = deals(k, -1, a.start, 300); hit = [(f'{NAMES[k]}:any:{i}', l) for i, l in D if test(w[1], l)]; miss = [(f'{NAMES[k]}:any:{i}', l) for i, l in D if not test(w[1], l)]; M = marks(w[0])
        for m in ('bad', 'good'): x = [q for q in M if q['mark'] == m]; print(f'marked {m} by the user: hits {sum(test(w[1], q["link"]) for q in x)} of {len(x)}')
        x = examples(w[0]); print(f"examples of Linjal: hits {sum(test(w[1], l) for _, l in x)} of {len(x)}: {', '.join(n for n, l in x if test(w[1], l))}")
        print(f'random throws: hits {len(hit)} of {len(D)}')
        if hit: print('hit:', sheet(hit[:20], 'HIT ' + w[1]))
        if miss: print('not hit:', sheet(miss[:12], 'NOT HIT ' + w[1]))
    elif a.do == 'marks':
        M = marks(w[0])
        for m in ('bad', 'good'):
            x = [(f'{w[0]}:mark:{q["n"]} {q["why"]}', q['link']) for q in M if q['mark'] == m]; print(m, len(x), sheet(x[:20], f'{w[0]} marked {m}') if x else '')
    elif a.do == 'examples':
        x = examples(w[0]); said = ['PASSED OVER' if j[0] else 'kept now and then' if j[1] else '' for j in judged([l for _, l in x])]
        for i in range(0, len(x), 20): print(sheet([(f'{w[0]}:example:{n} {t}', l) for (n, l), t in list(zip(x, said))[i:i+20]], f'{w[0]} examples {i}'))
    else: sys.exit(__doc__)
if __name__ == "__main__": main()
