"""Rooms: two homes whose routers change the ports, none open; a server; the real scripts and menu; the FPGA is a model. Needs root.
   usage: rooms.py [loss %] [one way ms]"""
import sys,os; H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H); from tmenu import *; import json,re
loss,ow=(sys.argv[1:]+['0','15'][len(sys.argv)-1:])[:2]; sh=lambda c: subprocess.run(c,shell=True,stderr=subprocess.DEVNULL,stdout=subprocess.PIPE,text=True).stdout
B=H+'/../build/'; T='/tmp/cps2opennet-tests/rooms'; shutil.rmtree(T,ignore_errors=True); os.makedirs(T); NS=['na','ra','rb','nb','inet','srv']; bad=0
def ck(n,c,x=''):
    global bad; bad+=not c; print('ok    ' if c else 'FAILED',n,x if not c else '')
for n in NS: sh('ip netns del '+n); sh('ip netns add '+n)
sh('ip -n inet link add br0 type bridge; ip -n inet link set br0 up; ip -n srv link add wan type veth peer name ws netns inet; ip -n inet link set ws master br0 up; ip -n srv link set wan up; ip -n srv addr add 203.0.113.9/24 dev wan')
for h,r,l,pub in (('na','ra','192.168.1','203.0.113.1'),('nb','rb','192.168.0','203.0.113.2')):
    sh(f'ip -n {h} link add eth0 type veth peer name lan netns {r}; ip -n {r} link add wan type veth peer name w{r} netns inet; ip -n inet link set w{r} master br0 up; ip -n {h} link set lo up; ip -n {h} link set eth0 up; ip -n {r} link set lan up; ip -n {r} link set wan up; ip -n {h} addr add {l}.20/24 dev eth0; ip -n {r} addr add {l}.1/24 dev lan; ip -n {r} addr add {pub}/24 dev wan; ip -n {h} route add default via {l}.1; ip netns exec {r} sysctl -qw net.ipv4.ip_forward=1')
    sh(f'ip netns exec {r} iptables -t nat -A POSTROUTING -o wan -p udp -j MASQUERADE --to-ports 40000-50000 --random; ip netns exec {r} iptables -A FORWARD -i wan -m conntrack --ctstate ESTABLISHED,RELATED -j ACCEPT; ip netns exec {r} iptables -A FORWARD -i lan -j ACCEPT; ip netns exec {r} iptables -P FORWARD DROP')
# delay and loss: a small program between server and players, because this kernel may have no netem
px=subprocess.Popen(['ip','netns','exec','srv',sys.executable,H+'/wan.py','203.0.113.9:7100','127.0.0.1:7101',loss,ow]); sh('ip -n srv link set lo up')
srv=subprocess.Popen(['ip','netns','exec','srv',B+'cps2opennet-server','-listen','0.0.0.0:7101'],stderr=open(T+'/srv.log','w')); time.sleep(.5)
cap=[subprocess.Popen(['ip','netns','exec',n,sys.executable,H+'/sniff.py',f'{T}/cap{i}']) for i,n in ((1,'na'),(2,'nb'))]
f=[]; ss=[]
for i in (1,2):
    r=f'{T}/r{i}'; shutil.copytree(H+'/../../sd-card',r)
    for q in ('cps2opennet','cps2menu'): shutil.copy(B+q,r+'/cps2opennet/'+q)
    if os.environ.get('ARM'): open(r+'/cps2opennet/cps2menu','w').write(f'#!/bin/bash\nexec qemu-arm-static {B}arm/cps2menu "$@"\n')
    shutil.copy('/bin/true',r+'/cps2opennet/cps2test'); open(r+'/cps2opennet/server.ini','w').write('SERVER=203.0.113.9\r\n')
    sh(f"sed -i 's#/tmp/cps2net_match.json#{T}/m{i}.json#; s#^for p in $(pidof.*#:#' {r}/cps2opennet/partita.sh; sed -i 's#/tmp/cps2net_lan.ini#{T}/lan{i}.ini#' {r}/Scripts/cps2opennet.sh")
    f.append(subprocess.Popen([B+'fakefpga',f'{T}/ddr{i}',str(i),'1127','1119','200',str(i)],stderr=subprocess.DEVNULL))
time.sleep(.5); code=''
for i,n in ((1,'na'),(2,'nb')):
    r=f'{T}/r{i}'; env=f'CPS2NET_ROOT={r} CPS2NET_CMD={T}/cmd{i} CPS2NET_WAIT={2*i} CPSNET_DDR_DEV={T}/ddr{i} CPSNET_DDR_BASE=0 CPSNET_LIMIT=900'; g=os.environ.get('GAME'); g and open(r+'/cps2opennet/gioco.txt','w').write(g+'\n')
    s=S.__new__(S); m,sl=pty.openpty(); fcntl.ioctl(sl,termios.TIOCSWINSZ,struct.pack('HHHH',30,80,0,0)); s.p=subprocess.Popen(f'ip netns exec {n} env {env} bash {r}/Scripts/cps2opennet.sh',shell=True,stdin=sl,stdout=sl,stderr=sl,preexec_fn=os.setsid); os.close(sl); s.m=m; s.s=pyte.Screen(80,30); s.st=pyte.ByteStream(s.s); s.pump(.5); s.k(D,'\r'); ss.append(s)
    if i==1:
        s.k('\r'); s.pump(2.5); print(s.text()); g=re.search(r'([A-Z0-9]{4})-([A-Z0-9]{4})',s.text()); ck('code on the screen',g); code=(g[1]+g[2]) if g else 'AAAAAAAA'
    else: s.k(D,'\r',code.lower()); s.pump(.2); s.k('\r')
e=time.time()+4; seen=['','']
while time.time()<e:
    for i,s in enumerate(ss):
        if s.p.poll() is None:
            s.pump(.05)
            if 'Collegati!' in s.text(): seen[i]=s.text()
print(seen[1]); ck('both connected, players 1 and 2',['giocatore %d'%(i+1) in x for i,x in enumerate(seen)]==[True,True],seen)
e=time.time()+40
def res(i):
    try: return open(f'{T}/r{i}/cps2opennet/risultato_online.txt').read()
    except OSError: return ''
while time.time()<e and not all('uscita' in res(i) for i in (1,2)): time.sleep(.5)
time.sleep(.5)
for i in (1,2):
    try: j=json.load(open(f'{T}/r{i}/cps2opennet/online_stats.json'))
    except Exception: j={}
    ck(f'player {i}: match finished through the server',j.get('reason')=='finished' and j.get('hash_ok',0)>0 and j.get('hash_bad')==0 and j.get('tx_relay',0)>0 and j.get('tx_direct')==0,res(i)[-700:])
    print('      ',{k:j.get(k) for k in ('frames','seconds','delay','rollbacks','hash_ok','hash_bad','snapshot_ms','sent_chunks','resent_chunks')})
for p in cap+f+[srv,px]: p.terminate()
time.sleep(.5)
for i,o in ((1,2),(2,1)):
    c=open(f'{T}/cap{i}','rb').read(); import socket; ips=[f'203.0.113.{o}',f'192.168.{0 if o==2 else 1}.20']
    hit=[x for x in ips if c.count(socket.inet_aton(x)) or c.count(x.encode())]; n=c.count(b'\xaa\xbbPKT'); ck(f'player {i}: address of the other one in none of {n} packets',n>500 and not hit,hit)
    ck(f'       the capture sees addresses (control)',c.count(socket.inet_aton('203.0.113.9'))>500)
    ck(f'       nor in the files of player {i}',not any(x in res(i)+open(f'{T}/lan{i}.ini').read() for x in ips))
l=open(T+'/srv.log').read(); print(l); ck('no address of a player in the log of the server','203.0.113.1' not in l and '203.0.113.2' not in l); ck('code unknown to the server',code not in l)
for n in NS: sh('ip netns del '+n)
print('failed',bad); sys.exit(bad>0)
