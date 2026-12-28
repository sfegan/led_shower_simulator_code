"""Test of charge and hold menu in emulator. Argument is the path to the emulator."""
import re
from terminal import *
import terminal


def log_lines():
    return [(float(m[1]), m[2]) for m in
            (re.match(r'\s*([\d.]+)  (.*)', line) for line in open(B + '.log')) if m]


def shown(t, key, wait=0.25):
    t.out = b''
    t.key(key, wait)
    return re.sub(r'\x1b(\[[?\d;]*[A-Za-z]|[78])', ' ', t.out.decode(errors='replace'))


t = T()
t.pump(0.6)
t.key('C', 0.3)
ck('needs a capital letter', 'hold test' not in shown(t, 'h', 0.3))
ck('menu opens', 'Charge and hold test' in shown(t, 'H', 0.4))
t.key('\x1b[C')
t.typ('m200\rc2.5\rh50\rl100\rx1.5\r')
text = shown(t, 'o')
t.typ('40\r')
ck('time for cycle', '90.004' in t.out.decode(errors='replace'))
ck('too short refused', '\a' in ''.join(shown(t, k, 0.2) for k in 'c0\r'))
t.pump(0.8)

n = len(log_lines())
t.key('E', 1.5)
ck('settings locked', '\a' in shown(t, 'm'))
ck('fixed: no total', ' / ' not in shown(t, 'm').replace('255 / 0', ''))
text = shown(t, 'E', 0.4)
lines = log_lines()[n:]
charged = [x[0] for x in lines if x[1].startswith('A2 (cell 2) charged to 7.782')]
fired = [x[0] for x in lines if x[1].startswith('FLASH A2 (cell 2) from 7.782')]
pulses = [x[0] for x in lines if x[1].startswith('Logger pulse')]
# The last may be from stopping, which discharges the pixel
holds = [b - a for a, b in zip(charged, fired)][:-1]
ck('%d cycles, holds from %.6f to %.6f s' % (len(fired), min(holds), max(holds)),
   len(fired) > 12 and all(abs(h - 0.05) < 2e-6 for h in holds))
ck('five logger pulses in each, from the start', all(
    len(p) == 5 and all(abs(q - c - 0.01*i) < 2e-6 for i, q in enumerate(p))
    for c in charged[:len(holds)] for p in [[q for q in pulses if c - 1e-6 < q < c + 0.05]]))
ck('periods', all(abs(b - a - 0.090004) < 2e-6 for a, b in zip(charged, charged[1:])))
ck('stopped', '>ON<' not in text and 'off' in text)

# Scan, which stops by itself
ck('scan settings refused when fixed', '\a' in shown(t, 'k') and '\a' in shown(t, 'n'))
ck('scan', ' scan ' in shown(t, 'g'))
text = shown(t, 'g')
ck('interleaved', 'interleaved' in text)
t.typ('l0\rh5\rk45\rn3\rr6\r')
t.typ('o10\r')
# 6 x (3 x 5 + 5 + 15 + 45) + 36 x 10ms, and 36 x 4us
ck('time for scan', re.findall(r'[\d.]+ s\b', t.out.decode(errors='replace'))[-1] == '0.8 s')
n = len(log_lines())
text = shown(t, 'E', 2)
ck('cycles out of total', '36 / 36' in text and '0 / 36' in text)
ck('hold time and reference shown together', all('%s / 5.000' % x in text for x in ('5.000', '45.000'))
   and set(re.findall(r'[\d.]+ / 5\.000', text)) <= {x + ' / 5.000' for x in ('5.000', '15.000', '45.000')})
left = [float(x) for x in re.findall(r'([\d.]+) s\b', text)]
ck('time left counts down: ' + str(left), left[0] > 0.7 and min(left) <= 0.5 and left[-1] == 0.8)
lines = log_lines()[n:]
charged = [x[0] for x in lines if x[1].startswith('A2 (cell 2) charged to')]
fired = [x[0] for x in lines if x[1].startswith('FLASH A2')]
holds = [round((b - a)*1000, 2) for a, b in zip(charged, fired)]
ck('hold times: ' + str(holds[:4]) + '...', holds == [5.0, 5.0]*6 + [5.0, 15.0]*6 + [5.0, 45.0]*6)
n = len(log_lines())
text = shown(t, 'E', 2)
ck('same scan again', '0 / 36' in text and '36 / 36' in text
   and sum(x[1].startswith('FLASH A2') for x in log_lines()[n:]) == 36)
text = shown(t, 'n') # Would be refused if still running
ck('stopped at end', '\a' not in text)
t.key('\r')
t.pump(0.8)

# Pulsed events still work afterwards, without logger pulses
t.key('q')
t.key('q')
t.key('p', 0.3)
t.key('1', 0.3)
n = len(log_lines())
t.key('E', 0.6)
t.key('E', 0.3)
lines = [x[1] for x in log_lines()[n:]]
ck('events afterwards', sum(x.startswith('FLASH A2') for x in lines) > 30
   and not any('Logger' in x for x in lines))
t.key('\x1d')
sys.exit(1 if terminal.failed else 0)
