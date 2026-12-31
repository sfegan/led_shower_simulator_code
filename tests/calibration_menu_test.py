"""Test of calibration coefficients in emulator, pasting files. Argument is the path to the emulator."""
from terminal import *
import terminal
def paste(t,s,wait=.5):
    s=s.replace('\n','\r').encode()
    for i in range(0,len(s),200): os.write(t.fd,s[i:i+200]); t.pump(.01)
    t.pump(wait)
lines=['%s%d %.3f'%('ABCDEFGHIJKLMNOP'[i//16],i%16+1,(i-128)*.011) for i in range(256)]
f='$ delay_calib_table\n# test\n'+'\n'.join(lines)+'\nend 256 $\n'
t=T(); t.pump(.5)
t.out=b''; paste(t,f); ck('paste ignored in main menu',b'All input is ignored' in t.out and b'Main menu' in t.out.split(b'All input is ignored')[-1] and b'FLASH' not in log().encode())
t.key('p',.3); t.key('1',.3); t.typ('f123\r'); t.key('E',.6); t.out=b''; t.key('$',1.2); ck('no drawing over the message while running',b'Number of events' not in t.out.split(b'until $')[-1] and len(t.out.split(b'until $')[-1])<200)
n=log().count('FLASH'); t.pump(.5); ck('events continue while ignored',log().count('FLASH')>n+20); t.key('E'); t.key('$',.3); t.out=b''; t.key('\x17',.3); ck('no saving while running',b'saved' not in t.out); t.key('E',.5)
t.out=b''; t.key('\x17',.4); ck('saved from event menu',b'Settings of this menu saved' in t.out); t.pump(2.2); t.key('q'); t.key('q')
t.key('C',.3); t.key('C',.3); t.key('U',.3); t.out=b''; paste(t,f); ck('accepted',b'256 pixels, from -1.408 to 1.397 ns' in t.out); t.key(' ',.3)
t.out=b''; t.key('\x17',.5); ck('saved',b'coefficients saved to flash' in t.out); t.pump(2.2)
t.key('d'); t.typ('9\r'); ck('restarts',t.reboot()); t.key('C',.3); t.key('C',.3); t.out=b''; t.key('X',1); x=t.out.decode(errors='replace').replace('\r','')
got=x[x.index('$ delay'):x.rindex('$')+1]; ck('exported as uploaded',[l.split() for l in got.split('\n')[2:-1]]==[l.split() for l in lines])
t.key(' ',.3); t.key('U',.3); t.out=b''; paste(t,got+'\n'); ck('export can be uploaded',b'256 pixels, from -1.408' in t.out)
t.key(' ',.3); t.key('q'); t.key('q'); t.key('p',.3); t.out=b''; t.key('1',.4); ck('event settings kept',b'123' in t.out)
t.key('\x1d',.3); p,s=os.waitpid(t.pid,0); ck('exit 0',s==0)
sys.exit(1 if terminal.failed else 0)
