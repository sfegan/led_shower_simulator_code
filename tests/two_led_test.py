"""Test of two LED menu in emulator. Argument is the path to the emulator."""
import re
from terminal import *
import terminal


def events():
    """List of events, each a list of (pixel, voltage, delay) that flashed together"""
    result = {}
    for line in open(B + '.log'):
        m = re.match(r'\s*([\d.]+)  FLASH (\w+) \(cell \d+\) from ([\d.]+) V, delay (-?\d+)', line)
        if m:
            result.setdefault(m[1], []).append((m[2], float(m[3]), int(m[4])))
    return list(result.values())


def shown(t, keys, wait=0.25):
    """Send keys and return the text drawn, without control codes"""
    t.out = b''
    for key in keys if isinstance(keys, list) else [keys]:
        t.key(key, wait)
    # Reverse video is removed, so that "A1 / A2" is found whichever LED is inverted
    text = re.sub(r'\x1b\[\d*m', '', t.out.decode(errors='replace'))
    return re.sub(r'\x1b(\[[?\d;]*[A-Za-z]|[78])', ' ', text)


def run(t, time):
    """Run for given time and return the events"""
    n = len(events())
    t.key('E', time)
    t.key('E', 0.4)
    return events()[n:]


UP, DOWN, RIGHT, LEFT = '\x1b[A', '\x1b[B', '\x1b[C', '\x1b[D'

t = T()
t.pump(0.6)
t.key('p', 0.3)
text = shown(t, '2', 0.4)
ck('pixels are different at first', 'A1 / A2' in text and 'LED 1' in text)
ck('fits on screen', 'Stop events and exit menu' in text)
ck('rate for same intensity', '275.7 kHz' in text)

ck('one voltage for same intensity', re.search(r'random \(V\) \.+ *4\.980 +\W', text) and '4.980 / ' not in text)
ck('cursor passes over other pixel', 'A3 / A2' in shown(t, RIGHT))
ck('and back', 'A1 / A2' in shown(t, LEFT))
text = shown(t, ['/', DOWN])
ck('second pixel moves', 'LED 2' in text and 'A1 / B2' in text)
text = shown(t, [LEFT, UP])
ck('cannot move onto other pixel', 'A1 / B1' in text and '\a' in text and 'A1 / A1' not in text)

# Different intensities, fixed delay
t.typ('m200\rl10.1\rf200\r')
text = shown(t, 'i') + shown(t, 'i') + shown(t, 'i')
ck('voltage shown once if common', '4.980 / 0.000-9.922' in text and '4.980 / 7.782' in text
   and '4.980 / 4.980' not in text)
ck('intensity modes of LED 2', '128 / RND' in text and '128 / SAME' in text and '128 / 200' in text)
ev = run(t, 1.5)
ck('fixed: %d events, %s' % (len(ev), ev[0]), len(ev) > 200 and all(
    sorted(e) == [('A1', 4.98, 0), ('B1', 7.782, 40)] for e in ev))

# Same random intensity, random delay
t.typ('ii')
t.key('/')
t.typ('ia50\rb150\ryj5\rk20\r')
ev = run(t, 1.5)
delays = {f[2] for e in ev for f in e if f[0] == 'B1'}
ck('same intensity: %d events, %d voltages' % (len(ev), len({e[0][1] for e in ev})), len(ev) > 200
   and all(len(e) == 2 and e[0][1] == e[1][1] and 1.94 < e[0][1] < 5.84 for e in ev)
   and len({e[0][1] for e in ev}) > 50)
ck('random delays from %d to %d' % (min(delays), max(delays)),
   min(delays) >= 20 and max(delays) <= 80 and len(delays) > 40)

# Random pixel and neighbor on the prototype, whose corners have no neighbors
t.key('q')
t.key('q')
t.key('S', 0.3)
t.key('v')
t.key('q')
t.key('p', 0.3)
text = shown(t, '2', 0.4)
ck('second pixel moved to one that is fitted', 'A1 / A8' in text)
text = shown(t, ['/', 'p', 'p', 'p'])
ck('neighbor mode', 'A1 / NBR' in text)
text = shown(t, 'E', 0.6)
ck('does not start without neighbors', 'no neighbors' in text)
t.key(' ', 0.4)
t.typ('/p')
ev = run(t, 1.5)


def position(name):
    return ord(name[0]) - ord('A'), int(name[1:])


def adjacent(a, b):
    (ra, ca), (rb, cb) = position(a), position(b)
    return a != b and abs(ra - rb) <= 1 and abs(ca - cb) <= 1


ck('neighbors: %d events, %d pairs' % (len(ev), len({frozenset(f[0] for f in e) for e in ev})),
   len(ev) > 200 and all(len(e) == 2 and adjacent(e[0][0], e[1][0]) for e in ev))

# Settings are kept, and times can be changed
ck('saved from this menu', 'saved to flash' in shown(t, '\x17', 0.4))
t.pump(2.2)
t.key('q')
t.key('q')
text = shown(t, 'S', 0.3)
ck('settings menu', '50.000' in text and '10.000' in text)
t.typ('l5\rt.01\r')
t.pump(0.8)  # Refused value is shown as cancelled
ck('SPI clock', '5.000 MHz' in text and '6.818 MHz' in shown(t, 'k7M\r') and '500.0 kHz' in shown(t, 'k500k\r'))
for value, limit in (('50M', '8.824 MHz'), ('20k', '300.0 kHz'), ('999999999M', '8.824 MHz'), ('0', '300.0 kHz')):
    text = shown(t, list('k' + value + '\r'), 0.12)  # As if typed
    ck('SPI clock of %s is limited' % value, limit in text and '\a' not in text)
ck('SPI clock in MHz', '2.000 MHz' in shown(t, 'k2M\r'))
ck('saved from settings menu', 'saved to flash' in shown(t, '\x17', 0.4))
t.pump(2.2)
t.key('q', 0.3)
t.key('p', 0.3)
before = shown(t, '2', 0.4)
ck('reboots', t.reboot())
t.key('p', 0.3)
after = shown(t, '2', 0.4)
# With 5us for the delay lines: 5 + 2 x (8 x 0.5 + 4 x 0.17) + 3.7us and time for the DAC
rate = [re.search(r'these settings \.* *([\d.]+ k?Hz)', x)[1] for x in (before, after)]
ck('time for delay lines used, and saved: ' + str(rate), rate[0] == rate[1] and 52 < float(rate[0].split()[0]) < 57)
ck('modes saved', 'RND / NBR' in after and 'RND / SAME' in after and '50-150 ' in after)
t.key('q')
t.key('q')
text = shown(t, 'S', 0.3)
ck('times saved, short trigger refused', '5.000' in text and '0.100' in text and '0.010' not in text)
ck('SPI clock saved', '2.000 MHz' in text)
text = shown(t, 'f')
ck('defaults restored', '50.000' in text and '5.000 MHz' in text)

t.key('\x1d')
sys.exit(1 if terminal.failed else 0)
