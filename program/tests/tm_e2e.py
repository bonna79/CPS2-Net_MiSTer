import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__))); from tmenu import *; import json
sh=lambda c: subprocess.run(c,shell=True,stderr=subprocess.DEVNULL)
sh('ip netns del m1; ip netns del m2; ip netns add m1; ip netns add m2; ip -n m1 link add eth0 type veth peer name eth0 netns m2; for i in 1 2; do ip -n m$i link set lo up; ip -n m$i link set eth0 address 02:03:04:05:06:07; ip -n m$i link set eth0 up; done')
B=__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../build/'; T='/tmp/cps2opennet-tests/e2e'; shutil.rmtree(T,ignore_errors=True); os.makedirs(T); f=[]; ss=[]
for i in (1,2):
    r=f'{T}/r{i}'; shutil.copytree(__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../../sd-card',r); shutil.copy(B+'cps2opennet',r+'/cps2opennet/cps2opennet'); shutil.copy('/bin/true',r+'/cps2opennet/cps2test')
    open(r+'/cps2opennet/cps2menu','w').write(f'#!/bin/bash\nexec qemu-arm-static {B}arm/cps2menu "$@"\n'); os.chmod(r+'/cps2opennet/cps2menu',0o755)
    sh(f"sed -i 's#/tmp/cps2net_match.json#{T}/m{i}.json#; s#^for p in $(pidof.*#:#' {r}/cps2opennet/partita.sh; sed -i 's#/tmp/cps2net_lan.ini#{T}/lan{i}.ini#' {r}/Scripts/cps2opennet.sh")
    f.append(subprocess.Popen([B+'fakefpga',f'{T}/ddr{i}',str(i),'1127','1119','200',str(i)],stderr=subprocess.DEVNULL))
time.sleep(.5)
for i in (1,2):
    r=f'{T}/r{i}'; env=f'CPS2NET_ROOT={r} CPS2NET_CMD={T}/cmd{i} CPS2NET_WAIT={i} CPSNET_DDR_DEV={T}/ddr{i} CPSNET_DDR_BASE=0 CPSNET_LIMIT=600'
    S.__init__.__defaults__; s=S.__new__(S); m,sl=pty.openpty(); fcntl.ioctl(sl,termios.TIOCSWINSZ,struct.pack('HHHH',30,80,0,0)); s.p=subprocess.Popen(f'ip netns exec m{i} env {env} bash {r}/Scripts/cps2opennet.sh',shell=True,stdin=sl,stdout=sl,stderr=sl,preexec_fn=os.setsid); os.close(sl); s.m=m; s.s=pyte.Screen(80,30); s.st=pyte.ByteStream(s.s); s.pump(.5); s.k('\r'); ss.append(s)
e=time.time()+16
while time.time()<e: [s.pump(.05) for s in ss if s.p.poll() is None]; 
print(ss[0].text(),[s.p.poll() for s in ss]); time.sleep(8)
for i in (1,2):
    t=open(f'{T}/r{i}/cps2opennet/risultato_online.txt').read(); print('\n'.join(l[:230] for l in t.split('\n') if not l.startswith('irq')))
for p in f: p.kill()
print(os.listdir(T),repr(open(__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../../sd-card/cps2opennet/online.ini',newline='').read()==open(f'{T}/r1/cps2opennet/online.ini',newline='').read()))
sh('ip netns del m1; ip netns del m2')
