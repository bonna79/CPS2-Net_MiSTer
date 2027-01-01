# every packet seen on eth0, one after the other
import socket,sys
s=socket.socket(socket.AF_PACKET,socket.SOCK_RAW,socket.htons(3)); s.bind(('eth0',0)); f=open(sys.argv[1],'wb',buffering=0)
while True: f.write(b'\xaa\xbbPKT'+s.recv(65536))
