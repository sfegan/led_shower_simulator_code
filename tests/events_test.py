"""Test of pulsed events in emulator. Argument is the path to the emulator."""
from terminal import *
import terminal
import statistics as st
def flashes():
    r=[]
    for l in open(B+'.log'):
        m=re.match(r'\s*([\d.]+)  FLASH (\w)(\d+) \(cell (\d+)\) from ([\d.]+) V, delay (-?\d+)',l)
        if m: r.append((float(m[1]),m[2]+m[3],float(m[5]),int(m[6])))
    return r
t=T(); t.pump(.6); t.key('p',.3); t.key('1',.4); t.typ('m100\rf200\r'); n0=len(flashes())
t.key('E',2.5); t.typ('p'); t.key('E',.4); f=flashes()[n0:]
d=[b[0]-a[0] for a,b in zip(f,f[1:])]
ck('periodic 200 Hz: %d flashes, interval %.6f to %.6f s'%(len(f),min(d),max(d)),450<len(f)<600 and min(d)>.004998 and max(d)<.005002)
ck('fixed pixel and intensity',{x[1] for x in f}=={'A1'} and len({x[2] for x in f})==1 and all(x[3]==0 for x in f))
n=len(open(B+'.log').read().split('FLASH'))-1; m=re.findall(rb'Average rate.*?',t.out)
time.sleep(.3); ck('stopped',len(flashes())-n0==len(f))
# prototype board, random everything, Poisson
t.key('q'); t.key('q'); t.key('S',.3); t.key('v'); t.key('q'); t.key('p',.3); t.key('1',.4); t.typ('pida20\rb220\rf100\r'); n0=len(flashes()); t.key('E',12); t.key('E',.4); f=flashes()[n0:]
d=[b[0]-a[0] for a,b in zip(f,f[1:])]; c=st.pstdev(d)/st.mean(d)
ck('Poisson 100 Hz: %d flashes, mean %.5f s, rms/mean %.3f, min %.6f'%(len(f),st.mean(d),c,min(d)),abs(st.mean(d)-.01)<.001 and .9<c<1.1 and min(d)>4e-6)
ok={r+str(c) for r in 'HI' for c in range(1,17)}|{r+str(c) for r in 'ABCDEFGHIJKLMNOP' for c in (8,9)}|{'A1','A16','P1','P16'}
cells={x[1] for x in f}; v=[x[2] for x in f]
ck('random pixels: %d different, all fitted'%len(cells),cells<=ok and len(cells)>=60)
ck('random intensity: %.3f to %.3f V, mean %.2f'%(min(v),max(v),st.mean(v)),min(v)>=.77 and max(v)<=8.57 and abs(st.mean(v)-4.67)<.25)
# high rate, restart several times, reboot while running
t.typ('f999999\r'); t.typ('f200000\r')
for i in range(3): t.key('E',.5); t.key('E',.3)
ck('log limited',os.path.getsize(B+'.log')<8e6); t.key('E',.5); t.out=b''
for i in range(13): t.key('\x02',.06)
t.pump(1); ck('reboot while running',b'Main menu' in t.out)
t.key('p',.3); t.key('1',.4); t.key('E',.6); t.key('q',.4); t.key('q',.3); t.out=b''; t.key('\x17',.5); ck('save after running',b'Settings saved' in t.out); t.pump(2.2); t.key('p',.3); t.key('1',.3); t.key('E',.4); os.write(t.fd,b'\x1d'); time.sleep(.3); p,s=os.waitpid(t.pid,0); ck('quit while running, exit 0',s==0)
sys.exit(1 if terminal.failed else 0)
