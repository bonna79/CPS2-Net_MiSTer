# what each of the two screens says, and when; second case: player 1's core goes away in the middle
import subprocess,json,os,time,sys; import numpy as np; from PIL import Image
B=__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../build/'; T='/dev/shm/say/'; os.makedirs(T,exist_ok=True)
src=open(__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../src/font.h').read(); import re
F={}
for i,m in enumerate(re.findall(r'\{([\d,]+)\},',src)): 
    v=[int(x) for x in m.split(',')]; F[tuple(v+[0]*(7-len(v)))]=chr(32+i)
def rd(p,b):
    d=np.fromfile(p,dtype='<u4',offset=0x800000+b*0x80000,count=0x20000).reshape(256,512); out=[]
    for y,s,col in ((88,2,0xF1F000),(118,2,0xFFFFFF),(110,4,0xFFFFFF)):
        r=d[y:y+7*s:s,28:356]==col; cols=np.where(r.any(0))[0]
        if not len(cols): out.append(''); continue
        best='' if s==2 else {tuple(int(''.join('1' if d[y+k*4,192-12+2+i*4]==col else '0' for i in range(5)),2) for k in range(7)):0}
        for x0 in range(28,28+6*s):
            t=''.join(F.get(tuple(int(sum(1<<(4-i) for i in range(5) if d[y+k*s,x+i*s]==col)) for k in range(7)),'?') for x in range(x0,356-6*s,6*s)) if s==2 else ''
            if s==2 and t.count('?')==0 and len(t.strip())>0: best=t.strip(); break
        if s==4: g=next(iter(best)); best=F.get(g,'#')
        out.append(best)
    return out[0],out[2] if len(out[2])==1 else out[1]
def go(kill,delay2):
    f=[subprocess.Popen([B+'fakefpga',f'{T}d{i}',str(i),'1200','1210','200' if i==2 or not kill else '12',str(i)],stderr=subprocess.DEVNULL) for i in (1,2)]; time.sleep(.4); ps=[]; t0=time.time(); last=[None]*2; im=[]
    def look():
        for i in (0,1):
            s=rd(f'{T}d{i+1}',1)
            if s!=last[i]: last[i]=s; print(f'   {time.time()-t0:5.1f} s  screen {i+1}: {s[0]} / {s[1]}',flush=True)
    for i in (1,2):
        json.dump(dict(version=1,match_id='x',game='ssf2xj',rom_sha256='11'*32,player=i,local_port=25000+i,peer=dict(ip='127.0.0.1',port=25003-i),relay=None,key='22'*32,delay=0),open(f'{T}{i}.json','w'))
        ps.append(subprocess.Popen([B+'cps2opennet',f'{T}{i}.json'],env=dict(os.environ,CPSNET_DDR_DEV=f'{T}d{i}',CPSNET_DDR_BASE='0',CPSNET_LIMIT='0' if kill else '120',CPSNET_STATS=f'{T}{i}.st',CPSNET_SETUP_MS='6000' if delay2>6 else '20000'),stderr=subprocess.DEVNULL))
        if i==1:
            e=time.time()+delay2
            while time.time()<e: look(); time.sleep(.1)
    while any(p.poll() is None for p in ps) and time.time()-t0<32: look(); time.sleep(.1)
    look(); print('   ',[json.load(open(f'{T}{i}.st'))['reason'] for i in (1,2)]); [p.kill() for p in f]
print('normal'); go(0,1.5); print('player 1 leaves'); go(1,.5); print('nobody answers for player 1'); go(0,8)
