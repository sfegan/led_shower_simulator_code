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
ck('needs a capital letter', '\a' in shown(t, 'b'))
text = shown(t, 'B', 0.4)
ck('menu opens, continuous', 'Burst pulse mode' in text and 'continuous' in text and '5.992' in text)
ck('maximum', '5000.0 kHz' in text)
t.key('\x1b[C')
text = shown(t, 'f2000000\r', 0.1)
ck('period shown, as whole number of clock cycles', '0.504' in text and '2000.000 kHz' in text)
ck('always periodic', '\a' in shown(t, 'd'))

# Exact number, which stops by itself
for num in (1, 2, 200):
    shown(t, 'n%d\r' % num, 0.1)
    n = len(flashes())
    text = shown(t, 'E', 1)
    f = flashes()[n:]
    gaps = [b[0] - a[0] for a, b in zip(f, f[1:])]
    ck('%d pulses: %d flashes' % (num, len(f)), len(f) == num
       and all(x[1:] == ('A2', 5.992) for x in f) and all(abs(g - 0.504e-6) < 1.1e-6 for g in gaps))
    ck('spacing', num < 200 or abs(sum(gaps) - 199*0.504e-6) < 3e-6)
    ck('stopped at %d' % num, '%d / %d' % (num, num) in text and '\a' not in shown(t, '<'))
    t.key('>')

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
t.key('\x1d')
sys.exit(1 if terminal.failed else 0)
