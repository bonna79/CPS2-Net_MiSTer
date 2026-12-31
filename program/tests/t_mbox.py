"""Mailbox back end: each match process drives its own fake FPGA (another process) through a shared file. No hardware involved."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import *
part, parts = map(int, os.environ.get('PART', '0/1').split('/')); count = 0   # PART=1/3: the second of three independent parts
bad = 0; frames = int(sys.argv[1]) if len(sys.argv) > 1 else 3000
def case(name, cost, cond, env={}, seconds=100000, pad=False, fake={}):
    global bad, count
    count += 1
    if (count - 1) % parts != part: return
    d = tempfile.mkdtemp(prefix='cps2mbox-', dir='/dev/shm'); fp = []
    for i in (1, 2): fp.append(subprocess.Popen([BIN + '/fakefpga', f'{d}/ddr{i}', str(i), str(cost), str(cost), str(seconds if i == 1 else 100000)] + ([str(i)] if pad else []), stderr=subprocess.PIPE, text=True, env=dict(os.environ, **(fake if i == 2 else {}))))
    time.sleep(.2)
    r = run(name, frames, 2, net=dict(delay=45, jitter=15, loss=3, dupl=2, reorder=2), backend='mbox', env=env, env1=dict(CPSNET_DDR_DEV=f'{d}/ddr1', CPSNET_DDR_BASE=0), env2=dict(CPSNET_DDR_DEV=f'{d}/ddr2', CPSNET_DDR_BASE=0), offline=None, workdir=d)
    subprocess.run([BIN + '/offline', 'mock', str(frames), '2', '1', '2', '1.0', d + '/off'], check=True, env=dict(os.environ, OFFLINE_HASH32='1'))
    for p in fp:
        if p.poll() is None and r['code'] != [0, 0]: p.terminate()
    log = [p.communicate(timeout=20)[1].strip() for p in fp]; h = [lines(f'{d}/p{i}.hash') for i in (1, 2)] + [lines(d + '/off.hash')]; q = [lines(f'{d}/p{i}.inp') for i in (1, 2)] + [lines(d + '/off.inp')]
    def st(i):
        with open(f'{d}/ddr{i}', 'rb') as f: b = f.read()
        sz = int.from_bytes(b[8:12], 'little'); s = int.from_bytes(b[12:16], 'little'); k = frames % 8; return hashlib.sha256(b[0x10000 + k * s:0x10000 + k * s + sz]).hexdigest()
    if pad: h[2], q[2] = h[0], q[0]; r['nonzero'] = [sum(int(x.split()[k]  , 16) > 0 for x in q[0]) for k in (1, 2)]      # inputs come from the board: nothing to compute offline
    r['same'] = h[0] == h[1] == h[2] and len(h[0]) == frames + 1 and q[0] == q[1] == q[2]; r['mem'] = st(1) == st(2); r['fpga'] = log
    ok = cond(r); bad += not ok; print('ok    ' if ok else 'FAILED', name, '(two sides compared, no offline run)' if pad else '', 'exit', r['code'], 'reasons', [x.get('reason') for x in r['result']], 'hashes and inputs equal on both sides and offline', r['same'], 'final states in memory equal', r['mem'], 'rollbacks', [p.get('rollbacks') for p in r['p']], 'seconds', [p.get('seconds') for p in r['p']], log, r['err'], flush=True)
    subprocess.run(['rm', '-rf', d])
good = lambda r: r['code'] == [0, 0] and r['same'] and r['mem'] and all(p['rollbacks'] > 50 for p in r['p'])
print('load average', os.getloadavg())
case('mailbox, save/load 0', 0, good); case('mailbox, save/load 1.5 ms', 1500, good)
case('local inputs from mailbox word 16 ', 0, lambda r: good(r) and min(r['nonzero']) > frames / 4, env=dict(CPSNET_INPUT=''), pad=True)
case('fake FPGA of player 1 stops after 5 s: core_error, exit 4 on both', 0, lambda r: r['code'] == [4, 4] and r['result'][0]['reason'] == 'core_error' and r['result'][1]['reason'] == 'peer_core_error', seconds=5)
case('player 2 loaded another ROM file: exit 4', 0, lambda r: r['code'] == [4, 4] and r['result'][0]['reason'] == 'rom_mismatch', fake=dict(FAKE_CRC='7'))
case('player 2 has other DIP switches: exit 4', 0, lambda r: r['code'] == [4, 4] and r['result'][0]['reason'] == 'options_mismatch', fake=dict(FAKE_DIP='1'))
case('player 2 has another build of the core: exit 4', 0, lambda r: r['code'] == [4, 4] and r['result'][0]['reason'] == 'core_mismatch', fake=dict(FAKE_BUILD='1'))
case('player 2: a saved state is damaged in DDR3: exit 4, never a silent desync', 0, lambda r: r['code'] == [4, 4] and r['result'][1]['reason'] == 'core_error', fake=dict(FAKE_DAMAGE='1'))
case('player 2 has a core without word 16: exit 4', 0, lambda r: r['code'][1] == 4, env=dict(CPSNET_SETUP_MS=3000), fake=dict(FAKE_OLD='1'))
print('failed:', bad); sys.exit(bad != 0)
