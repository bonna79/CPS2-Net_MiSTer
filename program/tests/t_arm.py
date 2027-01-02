"""ARM static binaries under qemu-user: two emulated players, and one emulated against one native x86-64"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness; from harness import *
N = dict(delay=45, jitter=15, loss=3, dupl=2, reorder=2); bad = 0; frames = int(sys.argv[1]) if len(sys.argv) > 1 else 3000; print('load average', os.getloadavg())
q = os.environ.get('QEMU', 'qemu-arm-static'); open(f'{ROOT}/build/mixed.sh', 'w').write(f'#!/bin/sh\ncase "$1" in *m1.json) exec {q} {ROOT}/build/arm/cps2opennet "$1";; *) exec {ROOT}/build/cps2opennet "$1";; esac\n'); os.chmod(f'{ROOT}/build/mixed.sh', 0o755)
for name, k in (('ARM and ARM', dict(exe='arm/cps2opennet', wrap=(q,))), ('ARM and x86-64', dict(exe='mixed.sh'))):
    r = run(name, frames, 2, net=N, **k); ok = r['code'] == [0, 0] and r['identical'] and all(p['rollbacks'] > 50 for p in r['p']); bad += not ok
    print('ok    ' if ok else 'FAILED', name, r['code'], 'identical to each other and to the x86-64 offline run', r.get('identical'), 'rollbacks', [p.get('rollbacks') for p in r['p']], 'seconds', [p.get('seconds') for p in r['p']], 'cpu s', [p.get('cpu_s') for p in r['p']], [p.get('interval_ms') for p in r['p']], r['err'])
print('failed:', bad); sys.exit(bad != 0)
