"""Runs the emulator in a pseudo-terminal, and sends keys to it"""
import pty,os,time,select,termios,re,sys
B=sys.argv[1]
for x in('.flash','.log'):
    if os.path.exists(B+x): os.remove(B+x)
class T:
    def __init__(s):
        s.pid,s.fd=pty.fork()
        if s.pid==0: os.execv(B,[B])
        s.out=b''; s.before=None
    def pump(s,t):
        e=time.time()+t
        while time.time()<e:
            if select.select([s.fd],[],[],0.02)[0]:
                try:d=os.read(s.fd,65536)
                except OSError:return
                if not d:return
                s.out+=d
                for _ in range(d.count(b'\x1b[6n')): os.write(s.fd,b'\x1b[40;100R')
    def key(s,k,t=0.25): os.write(s.fd,k.encode()); s.pump(t)
    def typ(s,k):
        for c in k: s.key(c,0.15)
failed=0
def ck(n,ok):
    global failed
    print('PASS' if ok else 'FAIL',n); failed+=not ok
log=lambda:open(B+'.log').read()
