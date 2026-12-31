"""Test of menus in emulator. Argument is the path to the emulator."""
from terminal import *
import terminal

t=T(); t.pump(1); ck('main menu drawn',b'LLR flasher : Main menu' in t.out and b'Pulsed mode menu' in t.out)
ck('quit item shown',b'Ctrl-]  : Quit emulator' in t.out); t.key('p',.4); ck('pulsed menu',b'Single LED events' in t.out); t.key('q'); t.out=b''; t.key('b',.4); ck('lower case does nothing',b'SPI test menu' not in t.out); t.key('c',.4); ck('c does nothing',b'SPI test menu' not in t.out); t.key('C',.4); ck('test menu',b'DC star mode calibration' in t.out and b'fixed level' not in t.out); t.out=b''; t.key('e',.3); t.key('s',.3); t.key('d',.3); ck('lower case test keys do nothing',b'Cursors' not in t.out); t.key('D',.4); t.typ('n85\rh.2\ro.1\rl2\rf'); t.key('\x17',.3); t.pump(2.2); t.typ('E'); t.pump(1.6); t.key('q'); t.key('S',.4); t.typ('d99\rPT'); t.key('q')
t.key('E',.4); t.typ('S200\rWWV'); t.out=b''; t.typ('G'); ck('G on',b'>ON<' in t.out and 'Logger pulse' in log().split('\n')[-2]); t.typ('G'); t.typ('VP'); t.key('q'); t.key('q')
t.out=b''; t.key('\x17',.5); ck('no save from main menu',b'saved to flash' not in t.out and b'Ctrl-w' not in t.out); t.key('s',.4); t.key('\x17',.5); ck('save message',b'Settings of this menu saved to flash' in t.out); t.pump(2.3); t.key('q')
print(log()); ck('log names',' A1 (cell 1)' in log() and 'A0' not in log())
t.out=b''
ck('restarts after reboot',t.reboot()); t.out=b''
t.key('C',.4); t.key('D',.4); ck('settings kept',b'1.6602' in t.out and b'10.449' in t.out and b'0.20' in t.out)
t.key('\x1d',.3); p,st=os.waitpid(t.pid,0); ck('Ctrl-] quits, exit 0',st==0); ck('cursor restored',t.out.rstrip().endswith(b'\x1b[999;1H'))
sys.exit(1 if terminal.failed else 0)
