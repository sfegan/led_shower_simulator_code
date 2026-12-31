"""Test of burst pulse menu in emulator. Argument is the path to the emulator."""
import re
from terminal import *
import terminal


def flashes():
    result = []
    for line in open(B + '.log'):
        m = re.match(r'\s*([\d.]+)  FLASH (\w+) \(cell \d+\) from ([\d.]+) V', line)
        if m:
            result.append((float(m[1]), m[2], float(m[3])))
    return result


def shown(t, keys, wait=0.25):
    t.out = b''
    for key in keys:
        t.key(key, wait)
    return re.sub(r'\x1b(\[[?\d;]*[A-Za-z]|[78])', ' ', t.out.decode(errors='replace'))


t = T()
t.pump(0.6)
t.key('p', 0.3)
ck('capital letter refused', '\a' in shown(t, 'B'))
text = shown(t, 'b', 0.4)
ck('menu opens, continuous', 'Burst pulse mode' in text and 'continuous' in text and '5.992' in text)
ck('maximum with default trigger', '7.143 MHz' in text and 'rigger (ns)' not in text)
t.key('\x1b[C')
ck('suffix k', '200.000 kHz' in shown(t, 'f200k\r', 0.1))
ck('suffix with decimal point', '2.500 MHz' in shown(t, 'f2.5M\r', 0.1))
text = shown(t, 'f3kkM5\r', 0.1)
ck('nothing after suffix', '\a' in text and '3.000 kHz' in text)
text = shown(t, 'fkmM7\r', 0.1)
ck('suffix needs a number', '\a' in text and '7.0 Hz' in text)
text = shown(t, 'f8M\r', 0.1)
t.pump(0.8)
ck('above maximum refused', '\a' in text and '8.000 MHz' not in text)
text = shown(t, 'f2M\r', 0.1)
ck('period shown, as whole number of clock cycles', '500.0 ns' in text and '2.000 MHz' in text)
text = shown(t, 'p10u\r', 0.1)
ck('period sets frequency', '10.000 us' in text and '100.000 kHz' in text)
ck('ms', '2.000 ms' in shown(t, 'p2m\r', 0.1) and '500.0 Hz' in t.out.decode())
ck('ns, rounded to clock cycles', '1.507 us' in shown(t, 'p1505.0n\r', 0.1) and '664.452 kHz' in t.out.decode())
ck('s', '4.000 s' in shown(t, 'p4\r', 0.1) and '0.2 Hz' in t.out.decode())
text = shown(t, 'p50n\r', 0.1)
t.pump(0.8)
ck('period too short refused', '\a' in text and '4.000 s' in t.out.decode())
text = shown(t, 'p1k2M0m\r', 0.1)
ck('only suffixes for time', '\a' in text and '120.000 ms' in t.out.decode())
ck('shortest period allowed', '140.0 ns' in shown(t, 'p140n\r', 0.1) and '7.143 MHz' in t.out.decode())
ck('frequency sets period', '500.0 ns' in shown(t, 'f2M\r', 0.1))
# The whole of the old value must be hidden while typing
t.out = b''
t.key('n', 0.3)
hidden = t.out.decode()
t.typ('\r')
t.pump(0.8)
ck('old value hidden while typing', ' '*10 in hidden and 'continuous' not in hidden and 'continuous' in t.out.decode())
ck('always periodic', '\a' in shown(t, 'd'))

# Exact number, which stops by itself
for num in (1, 2, 200):
    shown(t, 'n%d\r' % num, 0.1)
    n = len(flashes())
    text = shown(t, 'E', 1)
    f = flashes()[n:]
    gaps = [b[0] - a[0] for a, b in zip(f, f[1:])]
    ck('%d pulses: %d flashes' % (num, len(f)), len(f) == num
       and all(x[1:] == ('A2', 5.992) for x in f) and all(abs(g - 0.5e-6) < 1.1e-6 for g in gaps))
    ck('spacing', num < 200 or abs(sum(gaps) - 199*0.5e-6) < 3e-6)
    ck('stopped at %d' % num, '%d / %d' % (num, num) in text and '\a' not in shown(t, '<'))
    t.key('>')

# Experimental settings
t.key('>')
t.key('<')
ck('capitals needed', all('\a' in shown(t, k) and '>ON<' not in t.out.decode() for k in 'vdcl'))
ck('disconnect during trigger', '>ON<' in shown(t, 'V'))
ck('delay line', '200' in shown(t, 'D200\r', 0.1) and '256' not in shown(t, 'D256\r', 0.1).split('\a')[-1])
t.pump(0.8)
shown(t, 'n5\r', 0.1)
n = len(log().split('\n'))
fl = len(flashes())
t.key('E', 1)
lines = log().split('\n')[n-1:]
ck('delay programmed, and correct number of flashes', any('Delay of A2 (cell 2) = 200' in x for x in lines)
   and len(flashes()) - fl == 5)
ck('no DC light when disconnected', not any('DC on' in x for x in lines))
shown(t, 'V', 0.2)
n = len(log().split('\n'))
t.key('E', 1)
ck('DC light when connected', any('DC on' in x for x in log().split('\n')[n-1:]))

# Continuous
shown(t, 'n0\r', 0.1)
shown(t, 'f100\r', 0.1)
n = len(flashes())
t.key('E', 1.5)
ck('settings locked', '\a' in shown(t, 'm'))
t.key('E', 0.4)
f = flashes()[n:]
gaps = [b[0] - a[0] for a, b in zip(f, f[1:])][:-1]  # The last may be from stopping
ck('continuous: %d flashes' % len(f), len(f) > 140 and all(abs(g - 0.01) < 3e-6 for g in gaps))

# The trigger is set in the settings menu, and limits the frequency. Save this menu first
# but it must be loaded after the settings, or the frequency would be reduced.
shown(t, 'qqSt.05\rqpb', 0.3)
text = shown(t, 'f10M\r', 0.2)
ck('shorter trigger allows higher frequency', '10.71 MHz' in shown(t, '\x0c', 0.4) and '10.000 MHz' in text)
ck('saved', 'saved to flash' in shown(t, '\x17', 0.4))
t.pump(2.2)
shown(t, 'qqS', 0.3)
ck('settings saved', 'saved to flash' in shown(t, '\x17', 0.4))
t.pump(2.2)
ck('restarts', t.reboot())
text = shown(t, 'pb', 0.4)
ck('both are loaded', '10.71 MHz' in text and '10.000 MHz' in text)
t.key('\x1d')
sys.exit(1 if terminal.failed else 0)
