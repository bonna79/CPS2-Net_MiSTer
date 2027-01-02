# who stays when the other one leaves: player 2 keeps its pad on its own side, player 1 gets the core back; the result is there at once and nothing stays behind
import subprocess,json,os,time,sys,signal,struct
B=os.path.dirname(os.path.abspath(__file__))+'/../build/'; X=os.environ.get('EXE','cps2opennet'); K=int(sys.argv[1]) if len(sys.argv)>1 else -1; T=f'/dev/shm/alone{K}/'; Q=25000+10*(K+1);   # alone.py [case 0-3]: cases can run side by side
os.makedirs(T,exist_ok=True); bad=0
def w(i,n): 
    with open(f'{T}d{i}','rb') as f: f.seek(4*n); return struct.unpack('<I',f.read(4))[0]
def rd(p):
    try: return open(p,'rb').read()
    except OSError: return b''
def who(i): return [int(p) for p in os.listdir('/proc') if p.isdigit() and f'CPSNET_DDR_DEV={T}d{i}\0'.encode() in rd(f'/proc/{p}/environ') and b'fakefpga' not in rd(f'/proc/{p}/cmdline') and rd(f'/proc/{p}/cmdline')]
def ok(c,t):
    global bad; bad+=not c; print('   ','ok    ' if c else 'FAILED',t,flush=True)
def go(stay,how,end):
    print(f'player {stay} stays, the other: {how}; then {end}'); gone=3-stay
    f={i:subprocess.Popen([B+'fakefpga',f'{T}d{i}',str(i),'1200','1210','100',str(i)],stderr=subprocess.PIPE,text=True) for i in (1,2)}; time.sleep(.4); ps={}
    for i in (1,2):
        json.dump(dict(version=1,match_id='x',game='ssf2xj',rom_sha256='11'*32,player=i,local_port=Q+i,peer=dict(ip='127.0.0.1',port=Q+3-i),relay=None,key='22'*32,delay=0),open(f'{T}{i}.json','w'))
        ps[i]=subprocess.Popen([B+X,f'{T}{i}.json'],env=dict(os.environ,CPSNET_DDR_DEV=f'{T}d{i}',CPSNET_DDR_BASE='0',CPSNET_STATS=f'{T}{i}.st'),stderr=open(f'{T}{i}.err','w'))
    time.sleep(8); ok(w(1,10)>120 and w(2,10)>120,'the match is on')
    if how=='core gone': f[gone].send_signal(signal.SIGKILL)
    elif how=='line lost': ps[gone].send_signal(signal.SIGKILL)
    else: ps[gone].send_signal(signal.SIGTERM)
    t=time.time(); ps[stay].wait(20); r=json.load(open(f'{T}{stay}.st'))['reason']; print(f'      result after {time.time()-t:.1f} s: {r}'); ok(os.path.exists(f'{T}{stay}.json.result'),'result written')
    if stay==2:
        time.sleep(.5); a=w(2,10); t=time.time(); seen=set(); p1=0
        while time.time()-t<4: v=w(2,6); seen.add(v>>16); p1|=v&0xffff; time.sleep(.004)
        n=(w(2,10)-a)/(time.time()-t); ok(abs(n-59.637)<1.5,f'the game goes on, {n:.2f} frames/s'); ok(len(seen)>5 and p1==0,f'pad on side 2 ({len(seen)} different values), nothing on side 1'); ok(len(who(2))==1,'one process')
        if end=='core gone': f[2].send_signal(signal.SIGKILL)
        else: os.kill(who(2)[0],signal.SIGTERM)
        time.sleep(1.2); ok(not who(2),'no process left')
        if end=='stopped': f[2].wait(5); e=f[2].stderr.read(); ok('release 1 bad 0' in e,e.strip())
    else:
        ok(not who(1),'no process left'); f[1].wait(5); e=f[1].stderr.read(); ok('release 1 bad 0' in e,e.strip())
    for p in list(f.values())+list(ps.values()): p.poll() is None and p.kill()
C=((2,'core gone','core gone'),(2,'stopped','stopped'),(2,'line lost','core gone'),(1,'core gone','core given back'))
for c in C if K<0 else C[K:K+1]: go(*c)
print('failed',bad); sys.exit(bad>0)
