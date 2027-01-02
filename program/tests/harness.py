"""Two cps2opennet processes over real UDP sockets on localhost, through tools/proxy, compared with an offline run. GPL-3.0-or-later"""
import json, os, subprocess, tempfile, time, threading, itertools, hashlib, signal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); BIN = os.environ.get('CPSNET_BIN', ROOT + '/build')
import socket
_port = itertools.count(20000 + (os.getpid() * 40) % 11000); _pl = threading.Lock()
def free(p):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try: s.bind(('0.0.0.0', p)); return True
    except OSError: return False
    finally: s.close()
def ports(n):           # below the ephemeral range (32768...), which other programs of this machine use, and checked
    with _pl:
        r = []
        while len(r) < n:
            p = next(_port)
            if free(p): r.append(p)
        return r
KEY = hashlib.sha256(b'test key').hexdigest(); ROM = hashlib.sha256(b'test rom').hexdigest(); TOKEN = 'a5' * 16
def lines(p):
    try: return open(p).read().split('\n')[:-1]
    except FileNotFoundError: return []
def run(name, frames=600, delay=2, delay2=None, net={}, seeds=(1, 2), rate=1.0, env={}, env1={}, env2={}, js1={}, js2={}, relay=False, direct=True, hash_all=1, exe='cps2opennet', wrap=(), backend='mock',
        scale=1.0, workdir=None, after=None, wall=None, offline='offline', keep=False, pseed=7, start_gap=0):
    """returns {'p':[stats1,stats2],'code':[..],'result':[..],'proxy':{..},'check':{..}}"""
    d = workdir or tempfile.mkdtemp(prefix='cps2opennet-'); os.makedirs(d, exist_ok=True)
    l1, l2, pa, pb, pr = ports(5); wall = wall or frames * 0.0168 * 6 * scale + 60
    rt = ('chrt', '-f', '5') if os.environ.get('CPSNET_RT') else ()      # real-time priority: the timing then depends little on what else runs on the machine
    px = subprocess.Popen([*rt, BIN + '/proxy', str(1e9), str(scale), str(pseed), str(pa), str(l1), str(pb), str(l2), str(pr if relay else 0)] + [f'{k}={v}' for k, v in net.items()], stdout=subprocess.PIPE, text=True)
    ps = []; t0 = time.time()
    for i, (lp, pp) in enumerate(((l1, pa), (l2, pb))):
        j = dict(version=1, match_id=f'{name}', game='ssf2xj', rom_sha256=ROM, player=i + 1, local_port=lp, peer=dict(ip='127.0.0.1', port=pp) if direct else None, relay=dict(ip='127.0.0.1', port=pr, token=TOKEN) if relay else None, key=KEY, delay=delay if i == 0 or delay2 is None else delay2)
        j.update((js1, js2)[i]); f = f'{d}/m{i+1}.json'; json.dump(j, open(f, 'w'))
        for x in ('.result',): 
            if os.path.exists(f + x): os.remove(f + x)
        e = dict(os.environ, CPSNET_BACKEND=backend, CPSNET_LIMIT=str(frames), CPSNET_INPUT=f'seed:{seeds[i]}', CPSNET_INPUT_RATE=str(rate), CPSNET_LOG=f'{d}/p{i+1}', CPSNET_STATS=f'{d}/s{i+1}.json', CPSNET_HASH_ALL=str(hash_all), CPSNET_SCALE=str(scale))
        e.update({k: str(v) for k, v in {**env, **(env1, env2)[i]}.items()})
        ps.append(subprocess.Popen([*rt, *wrap, BIN + '/' + exe, f], env=e, stderr=open(f'{d}/err{i+1}', 'w')))
        if start_gap and i == 0: time.sleep(start_gap)
    if after: threading.Thread(target=after, args=(ps, px), daemon=True).start()
    code = []
    for p in ps:
        try: code.append(p.wait(max(1, wall - (time.time() - t0))))
        except subprocess.TimeoutExpired: p.kill(); p.wait(); code.append('TIMEOUT')
    px.terminate(); o = px.communicate()[0]; r = dict(name=name, dir=d, code=code, proxy=json.loads(o) if o else {})
    def js(p):
        try: return json.load(open(p))
        except Exception as x: return dict(error=str(x))
    r['p'] = [js(f'{d}/s{i}.json') for i in (1, 2)]; r['result'] = [js(f'{d}/m{i}.json.result') for i in (1, 2)]; r['err'] = [open(f'{d}/err{i}').read() for i in (1, 2)]
    if offline:
        ds = [delay, delay if delay2 is None else delay2]
        ds = [d or r['p'][i].get('delay', 1) for i, d in enumerate(ds)]          # 0 = the program chooses
        if ds[0] == ds[1]:
            subprocess.run([BIN + '/' + offline, backend, str(frames), str(ds[0]), str(seeds[0]), str(seeds[1]), str(rate), d + '/off'], check=True)
            h = [lines(f'{d}/{x}.hash') for x in ('p1', 'p2', 'off')]; q = [lines(f'{d}/{x}.inp') for x in ('p1', 'p2', 'off')]
            if not hash_all: h[2] = [x for x in h[2] if int(x.split()[0]) % int(env.get('CPSNET_HASH_EVERY', 30)) == 0]      # only the exchanged hashes exist
            def first(a, b):
                for k in range(min(len(a), len(b))):
                    if a[k] != b[k]: return k
                return None
            r['check'] = dict(states=[len(x) for x in h], inputs=[len(x) for x in q], first_diff_12=first(h[0], h[1]), first_diff_1off=first(h[0], h[2]), first_diff_2off=first(h[1], h[2]), first_inp_1off=first(q[0], q[2]), first_inp_2off=first(q[1], q[2]))
            r['identical'] = h[0] == h[1] == h[2] and len(h[2]) == (frames + 1 if hash_all else frames // int(env.get('CPSNET_HASH_EVERY', 30)) + 1) and q[0] == q[1] == q[2] and len(q[2]) == frames
        else:
            h = [lines(f'{d}/{x}.hash') for x in ('p1', 'p2')]; r['identical'] = h[0] == h[1] and len(h[0]) == frames + 1
    if not keep and not workdir: subprocess.run(['rm', '-rf', d])
    return r
