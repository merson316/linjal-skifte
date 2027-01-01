"""The report, to be answered. Answers go to ~/data/linjal-skifte/marks/answers-DATE.jsonl, by the day report.json was made; the last one for a finding counts."""
import hashlib, json, os, threading, time, urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import lab
H = lab.H; R = json.load(open(H + '/report.json')); A = lab.answers_file(); os.makedirs(H + '/out/web', exist_ok=True)
SPECS, IDS = set(), set()
for p in R:
    IDS.add(p['name'] + '/all')
    for k in ('works', 'fails', 'better', 'questions'):
        for i, f in enumerate(p[k]): IDS.add(f"{p['name']}/{k}/{i}"); SPECS.update(f.get('examples', []) + f.get('hits', []) + [f[x] for x in ('before', 'after') if x in f])
answers, guard, drawing = {}, threading.Lock(), threading.Semaphore(5)
if os.path.exists(A):
    for l in open(A): a = json.loads(l); answers[a['id']] = a
class Page(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, body, kind='application/json', code=200, keep=False):
        if not isinstance(body, bytes): body = json.dumps(body).encode()
        self.send_response(code); self.send_header('Content-Type', kind); self.send_header('Content-Length', str(len(body))); self.send_header('Cache-Control', 'max-age=86400' if keep else 'no-store'); self.end_headers(); self.wfile.write(body)
    def do_GET(self):
        try:
            u = urllib.parse.urlparse(self.path)
            if u.path == '/': return self.send(open(lab.R + '/page.html', 'rb').read(), 'text/html; charset=utf-8')
            if u.path == '/state': return self.send({'patterns': R, 'answers': answers})
            s = urllib.parse.parse_qs(u.query).get('s', [''])[0]
            if u.path == '/pic' and s in SPECS:
                f = f'{H}/out/web/{hashlib.md5(s.encode()).hexdigest()}.webp'
                if not os.path.exists(f):
                    with drawing: im = lab.draw([lab.link_of(s)], 1280, 720)[0]
                    t = f'{f}.{threading.get_ident()}'; im.save(t, 'WEBP', quality=88); os.replace(t, f)
                return self.send(open(f, 'rb').read(), 'image/webp', keep=True)
            self.send({'error': 'not found'}, code=404)
        except BrokenPipeError: pass
        except Exception as e: self.send({'error': str(e)}, code=500)
    def do_POST(self):
        try:
            if self.path != '/answer' or self.headers.get('Content-Type') != 'application/json': return self.send({'error': 'no'}, code=400)
            g = json.loads(self.rfile.read(min(int(self.headers['Content-Length']), 8000)))
            if g['id'] not in IDS or g['says'] not in ('', 'right', 'partly', 'wrong') or not isinstance(g['note'], str): return self.send({'error': 'no'}, code=400)
            n, k, *i = g['id'].split('/'); p = next(p for p in R if p['name'] == n); f = p[k][int(i[0])] if i else {}
            a = {'id': g['id'], 'says': g['says'], 'note': g['note'][:4000], 'title': f.get('title', f.get('question', '')), 'rule': f.get('rule', ''), 'at': int(time.time())}
            with guard:
                with open(A, 'a') as o: o.write(json.dumps(a) + '\n')
                answers[a['id']] = a
            self.send({'ok': True})
        except Exception as e: self.send({'error': str(e)}, code=400)
if __name__ == '__main__': ThreadingHTTPServer(('0.0.0.0', 8462), Page).serve_forever()
