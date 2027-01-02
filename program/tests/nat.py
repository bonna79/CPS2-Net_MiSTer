# the internet case: each player behind a home router. Player A has forwarded UDP 7000; B's router changes B's source port
import subprocess,json,os,time
T='/tmp/cps2opennet-tests/'; sh=lambda c,q=True: subprocess.run(c,shell=True,stderr=subprocess.DEVNULL if q else None).returncode
def go(fwd):
    ns=['na','ra','rb','nb','inet']; [sh('ip netns del '+n) for n in ns]; [sh('ip netns add '+n) for n in ns]
    sh('ip -n inet link add br0 type bridge; ip -n inet link set br0 up')
    for h,r,l,pub in (('na','ra','192.168.1','203.0.113.1'),('nb','rb','192.168.0','203.0.113.2')):
        sh(f'ip -n {h} link add eth0 type veth peer name lan netns {r}; ip -n {r} link add wan type veth peer name w{r} netns inet; ip -n inet link set w{r} master br0 up; ip -n {h} link set lo up; ip -n {h} link set eth0 up; ip -n {r} link set lan up; ip -n {r} link set wan up; ip -n {h} addr add {l}.20/24 dev eth0; ip -n {r} addr add {l}.1/24 dev lan; ip -n {r} addr add {pub}/24 dev wan; ip -n {h} route add default via {l}.1; ip netns exec {r} sysctl -qw net.ipv4.ip_forward=1')
        ck=sh(f'ip netns exec {r} iptables -t nat -A POSTROUTING -o wan -p udp -j MASQUERADE --to-ports 40000-50000 --random',False); sh(f'ip netns exec {r} iptables -A FORWARD -i wan -m conntrack --ctstate ESTABLISHED,RELATED -j ACCEPT; ip netns exec {r} iptables -A FORWARD -i lan -j ACCEPT; ip netns exec {r} iptables -P FORWARD DROP')
        if fwd and r=='ra': sh(f'ip netns exec {r} iptables -t nat -A PREROUTING -i wan -p udp --dport 7000 -j DNAT --to 192.168.1.20:7000; ip netns exec {r} iptables -I FORWARD -i wan -p udp --dport 7000 -j ACCEPT',False)
    time.sleep(1); ps=[]
    for i,h,o in ((1,'na','203.0.113.2'),(2,'nb','203.0.113.1')):
        json.dump(dict(version=1,match_id='x',game='ssf2xj',rom_sha256='11'*32,player=i,local_port=7000,peer=dict(ip=o,port=7000),relay=None,key='22'*32,delay=0),open(f'{T}n{i}.json','w'))
        ps.append(subprocess.Popen(['ip','netns','exec',h,__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../build/cps2opennet',f'{T}n{i}.json'],env=dict(os.environ,CPSNET_BACKEND='mock',CPSNET_INPUT=f'seed:{i}',CPSNET_LIMIT='300',CPSNET_STATS=f'{T}n{i}.st',CPSNET_SETUP_MS='9000'),stderr=subprocess.DEVNULL))
    for p in ps: p.wait(40)
    r=[json.load(open(f'{T}n{i}.st')) for i in (1,2)]; print('port open at one house' if fwd else 'no port open',[(x['reason'],x['frames'],x['hash_ok'],x['hash_bad']) for x in r]); [sh('ip netns del '+n) for n in ns]
go(True); go(False)
