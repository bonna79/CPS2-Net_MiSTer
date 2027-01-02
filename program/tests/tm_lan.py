import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__))); from tmenu import *
sh=lambda c,q=False: subprocess.run(c,shell=True,check=not q,stderr=subprocess.DEVNULL if q else None)
bad=0
def ck(n,c,x=''):
    global bad; bad+=not c; print('ok    ' if c else 'FAILED',n,x if not c else '',flush=True)
def clean():
    for n in ('m1','m2','m3','sw'): sh('ip netns del '+n,True)
def direct():
    clean(); sh('ip netns add m1; ip netns add m2; ip -n m1 link add eth0 type veth peer name eth0 netns m2')
    for i in '12': sh(f'ip -n m{i} link set lo up; ip -n m{i} link set eth0 up')
def router(n,addr=True):
    clean(); sh('ip netns add sw; ip -n sw link add br0 type bridge; ip -n sw link set br0 up')
    for i in range(1,n+1):
        sh(f'ip netns add m{i}; ip -n m{i} link set lo up; ip -n sw link add p{i} type veth peer name eth0 netns m{i}; ip -n sw link set p{i} master br0 up; ip -n m{i} link set eth0 up')
        if addr: sh(f'ip -n m{i} addr add 192.168.1.{10+i}/24 dev eth0; ip -n m{i} route add default via 192.168.1.1')
def ini(i): return dict(l.strip().split('=',1) for l in open(f'/tmp/cps2opennet-tests/lan{i}.ini') if '=' in l)
def ping(i,ip): return subprocess.run(['ip','netns','exec',f'm{i}','python3','-c',f"import socket;s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);s.connect(('{ip}',7000));print(s.getsockname()[0])"],capture_output=True,text=True).stdout.strip()
def go(name,n=2,delay=0,want=2):
    for i in range(1,4):
        if os.path.exists(f'/tmp/cps2opennet-tests/lan{i}.ini'): os.remove(f'/tmp/cps2opennet-tests/lan{i}.ini')
    t=time.time(); ss=[]
    for i in range(1,n+1):
        ss.append(S(root(i),ns=f'm{i}',lan=f'/tmp/cps2opennet-tests/lan{i}.ini')); ss[-1].k('\r')
        if delay: time.sleep(delay)
    e=time.time()+15
    while time.time()<e and sum(s.p.poll() is None for s in ss)>n-want: [s.pump(.03) for s in ss if s.p.poll() is None]
    done=[i+1 for i,s in enumerate(ss) if s.p.poll()==10]; txt=[s.text() for s in ss]
    if len(done)!=2: ck(name,0,(done,[s.p.poll() for s in ss],txt)); [s.end(.1) for s in ss]; return
    a,b=[ini(i) for i in done]; src=[ping(done[0],a['IP_AMICO']),ping(done[1],b['IP_AMICO'])]
    ck(name,{a['GIOCATORE'],b['GIOCATORE']}=={'1','2'} and a['PAROLA']==b['PAROLA'] and len(a['PAROLA'])==64 and src==[b['IP_AMICO'],a['IP_AMICO']],(a,b,src)); print('        seconds %.1f'%(time.time()-t),a['IP_AMICO'],b['IP_AMICO'])
    for i,s in enumerate(ss):
        if i+1 not in done: print('        the third one:',s.text().split('\n')[4].strip())
        x=s.end(.1); 
        if x[1]: ck('stderr',0,x[1])
direct(); go('one cable, no addresses at all')
direct(); go('one cable, second menu opened 3 s later',delay=3)
direct(); sh('ip -n m1 addr add 192.168.1.11/24 dev eth0; ip -n m2 addr add 169.254.7.7/16 dev eth0'); go('one cable, leftover addresses that do not match')
router(2); go('router')
router(3); go('router, three MiSTers: exactly two pair',n=3)
router(2); r=root(1); s=S(r,ns='m1',lan='/tmp/cps2opennet-tests/lan1.ini'); s.k('\r'); r2=root(2); open(r2+'/_Arcade/cores/jtcps2opennet.rbf','w').write('other'); q=S(r2,ns='m2',lan='/tmp/cps2opennet-tests/lan2.ini'); q.k('\r'); s.pump(1.5); q.pump(.5); ck('different core: explained, not started','file diversi' in s.text() and s.p.poll() is None,s.text()); s.k('\x1b'); s.pump(.2); ck('back to the menu','Stanza online' in s.text()); s.end(.1); q.end(.1)
router(2); r=root(1); s=S(r,ns='m1',lan='/tmp/cps2opennet-tests/lan1.ini'); s.k(U,R,R); ck('game changed on the screen','Super Street Fighter II T' in s.text(),s.text()); ck('game kept',open(r+'/cps2opennet/gioco.txt').read()=='ssf2t\n'); s.k(D,'\r'); q=S(root(2),ns='m2',lan='/tmp/cps2opennet-tests/lan2.ini'); q.k('\r'); s.pump(1.5); q.pump(.5); ck('other game: explained, not started','un altro gioco' in s.text() and 'un altro gioco' in q.text() and s.p.poll() is None,s.text()); s.end(.1); q.end(.1)
direct(); sh('ip -n m2 link set eth0 down'); s=S(root(1),ns='m1',lan='/tmp/cps2opennet-tests/lan1.ini'); s.k('\r'); s.pump(.6); ck('no cable: explained','non e\' collegato' in s.text(),s.text()); s.end(.1)
mac=lambda i: subprocess.run(['ip','netns','exec',f'm{i}','cat','/sys/class/net/eth0/address'],capture_output=True,text=True).stdout.strip()
def same():
    for i in '12': sh(f'ip -n m{i} link set eth0 down; ip -n m{i} link set eth0 address 02:03:04:05:06:07; ip -n m{i} link set eth0 up; ip -n m{i} route add default via 192.168.1.1',True)
router(2); same(); go('router, both with the factory address'); ck('now different, one still the factory one',mac(1)!=mac(2) and '02:03:04:05:06:07' in (mac(1),mac(2)),(mac(1),mac(2)))
a=mac(1),mac(2); go('again without a restart'); ck('nothing changed this time',(mac(1),mac(2))==a,(a,mac(1),mac(2)))
direct(); same(); go('one cable, both with the factory address'); ck('now different',mac(1)!=mac(2))
clean(); print('failed',bad)
