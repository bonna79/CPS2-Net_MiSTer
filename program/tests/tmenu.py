import os,pty,select,time,subprocess,sys,struct,fcntl,termios,shutil,pyte
BIN=__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/../build/menusan'; U,D,L,R=b'\x1b[A',b'\x1b[B',b'\x1b[D',b'\x1b[C'
class S:
    def __init__(s,root,cols=80,rows=30,ns=None,lan='/tmp/cps2opennet-tests/lan.ini',bin=BIN):
        cmd=[bin,root+'/cps2opennet',root+'/_Arcade/cores/jtcps2opennet.rbf',lan]
        if ns: cmd=['ip','netns','exec',ns]+cmd
        m,sl=pty.openpty(); fcntl.ioctl(sl,termios.TIOCSWINSZ,struct.pack('HHHH',rows,cols,0,0)); s.p=subprocess.Popen(cmd,stdin=sl,stdout=sl,stderr=subprocess.PIPE,preexec_fn=os.setsid); os.close(sl); s.m=m; s.s=pyte.Screen(cols,rows); s.st=pyte.ByteStream(s.s)
    def pump(s,t=.25):
        e=time.time()+t
        while time.time()<e:
            if select.select([s.m],[],[],.03)[0]:
                try: s.st.feed(os.read(s.m,65536))
                except OSError: return
    def k(s,*ks):
        for x in ks: os.write(s.m,x if isinstance(x,bytes) else x.encode()); s.pump(.09)
        return s
    def text(s): return '\n'.join(l.rstrip() for l in s.s.display if l.strip())
    def end(s,t=5):
        e=time.time()+t
        while s.p.poll() is None and time.time()<e: s.pump(.1)
        r=s.p.poll()
        if r is None: s.p.kill()
        x=s.p.stderr.read().decode(); os.close(s.m); return r,x[:300]
def root(n):
    d=f'/tmp/cps2opennet-tests/mr{n}'; shutil.rmtree(d,ignore_errors=True); os.makedirs(d+'/cps2opennet'); os.makedirs(d+'/_Arcade/cores'); open(d+'/cps2opennet/cps2opennet','w').write('prog'); shutil.copy(os.path.dirname(os.path.abspath(__file__))+'/../../sd-card/cps2opennet/giochi.txt',d+'/cps2opennet/'); open(d+'/_Arcade/cores/jtcps2opennet.rbf','w').write('core'); return d
