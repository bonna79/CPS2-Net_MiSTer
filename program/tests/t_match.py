"""Behaviour of the match program, mock back end, two processes. Usage: t_match.py [filter]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import *
from concurrent.futures import ThreadPoolExecutor
NET = dict(delay=45, jitter=15, loss=3, dupl=2, reorder=2)
def kill_at(which, sec, sig):
    def f(ps, px): time.sleep(sec); ps[which].send_signal(sig)
    return f
T = []
def t(name, cond, **k): T.append((name, cond, k))
same = lambda r: r['code'] == [0, 0] and r['identical'] and all(x['reason'] == 'finished' and x['frames'] == r['p'][0]['frames'] and not x['desync'] for x in r['result'])
desync = lambda r: r['code'] == [3, 3] and all(x['desync'] and x['reason'] == 'desync' for x in r['result'])
rb = lambda r: sum(p['rollbacks'] for p in r['p'])
t('reference: identical to offline, with rollbacks', lambda r: same(r) and rb(r) > 20, net=NET)
t('different delays (1 and 4)', lambda r: r['code'] == [0, 0] and r['identical'], net=NET, delay=1, delay2=4)
t('no network impairment', same)
# negative controls: each breaks one thing on purpose
t('NEGATIVE one bit of state flipped at frame 300', desync, net=NET, env1=dict(CPSNET_FAULT='flip:300'))
t('NEGATIVE the 10th rollback of player 2 not executed', desync, net=NET, env2=dict(CPSNET_FAULT='skiprb:9'))
t('NEGATIVE one input altered locally at frame 300', desync, net=NET, env1=dict(CPSNET_FAULT='altinput:300'))
t('NEGATIVE same alteration, periodic exchange off: the comparison with the offline run sees it at 301, the farewell at 600', lambda r: r['code'] == [3, 3] and r['p'][0]['desync_frame'] == 600 and not r['identical'] and r['check']['first_diff_12'] == 301 and r['check']['first_diff_2off'] is None, net=NET, env=dict(CPSNET_HASH_EVERY=60000), env1=dict(CPSNET_FAULT='altinput:300'))
t('NEGATIVE bit flipped 5 frames before the end, no regular hash after it: seen in the farewell', lambda r: r['code'] == [3, 3] and r['p'][0]['desync_frame'] == 610, net=NET, frames=610, hash_all=0, env=dict(CPSNET_SAVE='every'), env1=dict(CPSNET_FAULT='flip:605'), offline=None)
# hostile or damaged network
t('5% packets with one flipped bit, 5% old packets sent again', lambda r: same(r) and min(p['bad_tag'] + p['bad_hdr'] for p in r['p']) > 5 and min(p['replay'] for p in r['p']) > 5, net={**NET, 'corrupt': 5, 'replay': 5})
def auto(*want): return lambda r: same(r) and r['p'][0]['delay'] == r['p'][1]['delay'] and r['p'][0]['delay'] in want
for ow, ji, want in ((1, 0, (1,)), (20, 0, (2,)), (40, 0, (3,)), (55, 0, (4,)), (90, 0, (4,)), (25, 10, (2, 3)), (50, 10, (4,))):
    t(f'automatic delay, one way {ow} ms, jitter {ji}: {want}', auto(*want), net=dict(delay=ow, jitter=ji, loss=1), delay=0)
t('automatic delay on player 2 only: takes the one of player 1', auto(3), net=dict(delay=20), delay=3, delay2=0)
t('bursts of 100 ms', same, net=dict(delay=30, jitter=5, burst=0.5, burst_ms=100))
t('30% loss', same, net=dict(delay=30, jitter=5, loss=30))
t('one way 200 ms: beyond delay + prediction, must stall and stay exact', lambda r: same(r) and r['p'][0]['stalls'] > 50, net=dict(delay=200, jitter=5, loss=1), wall=120)
t('asymmetric path (10 ms / 60 ms)', same, net=dict(delay=10, dba=50, jitter=5))
t('clocks 1 hour apart, +200 and -200 ppm, cores +50 and -50 ppm', same, frames=3000, net=NET, env1=dict(CPSNET_CLOCK_OFF=3600000000, CPSNET_CLOCK_PPM=200, CPSNET_CORE_PPM=50), env2=dict(CPSNET_CLOCK_PPM=-200, CPSNET_CORE_PPM=-50))
t('save 1.5 ms, load 1.5 ms', same, net=NET, env=dict(CPSNET_SAVE_US=1500, CPSNET_LOAD_US=1500))
t('states saved only for predicted frames', lambda r: same(r) and r['p'][0]['saves'] < r['p'][0]['steps'], net=NET, hash_all=0, env=dict(CPSNET_SAVE='predicted'))
# paths
t('relay only', lambda r: same(r) and r['proxy']['relayed'] > 500 and r['p'][0]['tx_direct'] == 0, net=NET, relay=True, direct=False)
t('direct and relay, direct works: direct is used', lambda r: same(r) and r['p'][0]['tx_direct'] > 5 * r['p'][0]['tx_relay'] - 500 and r['p'][0]['path_switches'] == 1, net=NET, relay=True)
t('direct path never works: relay', lambda r: same(r) and r['p'][0]['rx_direct'] == 0, net={**NET, 'cut': '0:0'}, relay=True)
t('direct path dies after 5 s: relay takes over', lambda r: same(r) and r['p'][0]['path_switches'] == 2, net={**NET, 'cut': '5:0'}, relay=True)
t('path dead for 2 s, no relay: the match stops and resumes', lambda r: same(r) and r['p'][0]['interval_ms']['max'] > 1500, net={**NET, 'cut': '5:7'})
t('player 1 has a wrong port for player 2 (NAT): learnt from authenticated packets', lambda r: same(r) and r['p'][0]['roams'] == 1, net=NET, js1=dict(peer=dict(ip='127.0.0.1', port=9)))
# ends
t('peer killed: exit 2', lambda r: r['code'][0] == 2 and r['result'][0]['reason'] == 'peer_lost' and 0 < r['result'][0]['frames'] < 600, net=NET, after=kill_at(1, 5, signal.SIGKILL), offline=None)
t('SIGTERM to player 1: both exit 0', lambda r: r['code'] == [0, 0] and [x['reason'] for x in r['result']] == ['quit', 'peer_quit'], net=NET, after=kill_at(0, 5, signal.SIGTERM), offline=None)
t('player 2 starts 4 s later', same, net=NET, start_gap=4)
# bad set-ups
t('different ROM: exit 4', lambda r: r['code'] == [4, 4] and r['result'][0]['reason'] == 'rom_mismatch', js2=dict(rom_sha256='11' * 32), offline=None)
t('different game: exit 4', lambda r: r['code'] == [4, 4] and r['result'][0]['reason'] == 'game_mismatch', js2=dict(game='sfa3'), offline=None)
t('different keys: nobody connects, exit 2', lambda r: r['code'] == [2, 2] and r['result'][0]['reason'] == 'no_connection', js2=dict(key='22' * 32), env=dict(CPSNET_SETUP_MS=3000), offline=None)
t('delay 5 in the file: exit 4', lambda r: r['code'][0] == 4 and r['result'][0]['reason'] == 'bad_setup', js1=dict(delay=5), env=dict(CPSNET_SETUP_MS=2000), offline=None)
# sanitizers
t('ASan + UBSan build', lambda r: same(r) and 'Sanitizer' not in ''.join(r['err']) and 'runtime error' not in ''.join(r['err']), net={**NET, 'corrupt': 5, 'replay': 5}, exe='san', relay=True)
t('ThreadSanitizer build', lambda r: same(r) and 'Sanitizer' not in ''.join(r['err']), net=NET, exe='tsan')
def job(x):
    name, cond, k = x; k = dict(k); fr = k.pop('frames', 600); dl = k.pop('delay', 2)
    try: r = run(name, fr, dl, keep=False, **k)
    except Exception as e: return name, False, dict(error=repr(e))
    try: good = bool(cond(r))
    except Exception as e: good = False; r['cond'] = repr(e)
    return name, good, r
flt = sys.argv[1] if len(sys.argv) > 1 else ''; T = [x for x in T if flt in x[0]]; part, parts = map(int, os.environ.get('PART', '0/1').split('/')); T = T[part::parts]; bad = 0; print('load average', os.getloadavg())
with ThreadPoolExecutor(5) as ex:
    for name, good, r in ex.map(job, T):
        bad += not good; p = r.get('p', [{}, {}]); g = lambda k: [x.get(k) for x in p]
        print(f"{'ok    ' if good else 'FAILED'} {name}\n         exit {r.get('code')} frames {g('frames')} rollbacks {g('rollbacks')} stalls {g('stalls')} seconds {g('seconds')} reason {g('reason')} desync frame {g('desync_frame')}", flush=True)
        if not good: print('        ', json.dumps(r))
print('load average', os.getloadavg()); print(f'{len(T)} tests, {bad} failed'); sys.exit(bad != 0)
