import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__))); from tmenu import *
bad=0
def ck(n,c,x=''):
    global bad; bad+=not c; print('ok    ' if c else 'FAILED',n,x if not c else '')
r=root(1); s=S(r,40,15); s.pump(); print(s.text()); s.k(D,D,'\r'); s.pump(); print(s.text())
s.k(D,D,D,D,'\r'); ck('missing address refused','Manca l' in s.text(),s.text())
s.k(U,U,U,'\r','93.45.300.7','\r',D,D,D,'\r'); ck('bad address refused','non e\' valido' in s.text(),s.text())
s.k(U,U,U,'\r',b'\x7f'*5+b'10.7','\r'); ck('keyboard editing','93.45.10.7' in s.text(),s.text())
s.k(D,D,'\r','a'+'b'*70); s.pump(); print(s.text()); s.k('\x1b'); s.pump(.1); ck('Esc cancels','bbb' not in s.text(),s.text())
s.k('\r',*([U,R]*9)); s.k('\r'); print(s.text()); s.k(U,U,U,R,D,D,D,D,'\r'); e=s.end(); t=open(r+'/cps2opennet/online.ini',newline='').read(); ck('pad only word, player 2, start online',e==(11,'') and 'GIOCATORE=2\r\nIP_AMICO=93.45.10.7\r\nPORTA=7000\r\nPAROLA=aaaaaaaaa' in t,(e,t))
s=S(r); s.k(D,D,'\r'); s.pump(); ck('values read back','93.45.10.7' in s.text() and '< 2 >' in s.text(),s.text()); s.k('\x1b'); s.pump(.2); s.k('\x1b'); ck('Esc leaves',s.end()==(0,''))
s=S(r); s.k(D,D,D,'\r'); ck('test alone',s.end()==(12,''))
os.remove(r+'/cps2opennet/cps2opennet'); s=S(r); s.k('\r'); s.pump(.4); ck('files missing','Mancano' in s.text(),s.text()); s.p.kill()
print('failed',bad)
