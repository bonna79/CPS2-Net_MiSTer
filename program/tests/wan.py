# wan.py <listen> <server> <loss %> <one way ms>: delay and loss between the players and the server. Each player address gets a loopback address of its own, so that the server still tells them apart
import sys,socket,select,random,heapq,time
h=lambda x:(x.split(':')[0],int(x.split(':')[1])); L,S=h(sys.argv[1]),h(sys.argv[2]); loss=float(sys.argv[3])/100; d=float(sys.argv[4])/1000
m=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); m.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,1<<22); m.bind(L); up={}; back={}; ips={}; q=[]; n=0; random.seed(1)
while True:
    now=time.time(); r=select.select([m,*back],[],[],max(0,q[0][0]-now) if q else 1)[0]
    for s in r:
        for _ in range(64):
            try: b,a=s.recvfrom(2048,socket.MSG_DONTWAIT)
            except OSError: break
            if s is m:
                if a not in up: u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); u.bind((ips.setdefault(a[0],f'127.0.1.{len(ips)+1}'),0)); up[a]=u; back[u]=a
                o=(up[a],S)
            else: o=(m,back[s])
            if random.random()>=loss: n+=1; heapq.heappush(q,(time.time()+d,n,o,b))
    while q and q[0][0]<=time.time():
        _,_,(s,a),b=heapq.heappop(q); s.sendto(b,a)
