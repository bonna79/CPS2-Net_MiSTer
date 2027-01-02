import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from tmenu import *; import re
B=os.path.dirname(os.path.abspath(__file__))+'/../build/'; bad=0
def ck(n,c,x=''):
    global bad; bad+=not c; print('ok    ' if c else 'FAILED',n,x if not c else '')
srv=lambda: subprocess.Popen([B+'cps2opennet-server','-listen','127.0.0.1:7155'],stderr=subprocess.DEVNULL); p=srv(); time.sleep(.3)
def op(n,server='127.0.0.1:7155',**k):
    r=root(n); server and open(r+'/cps2opennet/server.ini','w').write('SERVER='+server+'\r\n'); s=S(r,**k); s.k(D,'\r'); return s
s=op(1,None); s.k(U,U,'\r'); s.pump(); ck('server missing: explained','Prima scrivi' in s.text(),s.text())
s.k('\r','1.2.3','\r'); ck('bad server: explained','Scrivi per esempio' in s.text(),s.text()); s.k('\r',*['\x7f']*5,'127.0.0.1:7155','\r'); ck('server typed and kept',open('/tmp/cps2opennet-tests/mr1/cps2opennet/server.ini',newline='').read().endswith('SERVER=127.0.0.1:7155\r\n'),s.text())
s.k(U,U,'\r'); s.pump(1); g=re.search(r'(\w{4})-(\w{4})',s.text()); ck('code',g,s.text()); c=g[1]+g[2]; ck('ping to a near server under 5 ms',re.search(r'server: [1-4] ms',s.text()),s.text())
q=op(2,cols=40,rows=15); q.k(D,'\r','ABC','\r'); ck('short code refused','8 caratteri' in q.text(),q.text()); q.k('\r','ABCDEFGH','\r'); q.pump(.8); ck('unknown room: keeps looking','Cerco la stanza' in q.text(),q.text()); q.k('\x1b'); q.pump(.3)
open('/tmp/cps2opennet-tests/mr2/cps2opennet/cps2opennet','w').write('other'); q.k('\r',c,'\r'); q.pump(.8); s.pump(.5); ck('different files: both told','un altro gioco o file' in q.text() and 'file diversi' in s.text(),q.text()+s.text())
s.k('\x1b'); s.pump(.3); s.k('\x1b','\x1b'); s.end(); q.k('\x1b'); q.end()
q=op(2); q.k(D,'\r',*([b'\x1b[A',R]*8)); print(q.text()); q.k('\r'); q.pump(.5); ck('code with the pad only','Cerco la stanza AAAA-AAAA' in q.text(),q.text()); q.k('\x1b'); q.pump(.2)
q.k('\r',c,'\r'); q.pump(.7); ck('closed room is gone','Cerco la stanza' in q.text(),q.text()); p.kill(); p.wait(); q.pump(4); ck('server down: told','Il server non risponde' in q.text(),q.text()); p=srv(); q.pump(1.5); ck('server back: goes on','Cerco la stanza' in q.text(),q.text()); q.k('\x1b'); q.pump(.2); q.k('\x1b','\x1b'); ck('clean exit',q.end()==(0,''))
p.kill(); print('failed',bad)
