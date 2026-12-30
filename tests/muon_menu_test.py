"""Test of cosmic ray and muon menu in emulator. Argument is the path to the emulator."""
import re
from terminal import *
import terminal


def events():
    """List of events, each a dictionary of the voltage for each pixel"""
    result = {}
    for line in open(B + '.log'):
        m = re.match(r'\s*([\d.]+)  FLASH (\w+) \(cell \d+\) from ([\d.]+) V', line)
        if m:
            result.setdefault(m[1], {})[m[2]] = float(m[3])
    return list(result.values())


def shown(t, keys, wait=0.12):
    t.out = b''
    for key in keys:
        t.key(key, wait)
    return re.sub(r'\x1b(\[[?\d;]*[A-Za-z]|[78])', ' ', t.out.decode(errors='replace'))


def run(t, time):
    n = len(events())
    t.key('E', time)
    t.key('E', 0.4)
    return events()[n:]


t = T()
t.key('p', 0.3)
ck('needs a capital letter', '\a' in shown(t, 'm'))
text = shown(t, 'M', 0.4)
ck('menu opens', 'Cosmic rays and muons' in text and 'RND' in text and '100.0 Hz' in text)
ck('no common frequency', '\a' in shown(t, '+') and '\a' in shown(t, 'f') and '\a' in shown(t, 'd'))
ck('diameters', [re.search(r'\W(\d+)\W+\d+ +(?:off|>ON<)', shown(t, 'o'))[1] for i in range(6)]
   == ['9', '11', '13', '3', '5', '7'])

# Neither
text = shown(t, 'c0\ru0\r')
ck('rates can be zero', text.count('off') >= 2)
ck('does not start with both zero', 'both zero' in shown(t, 'E', 0.6))
t.key(' ', 0.4)

# Only muons, with fixed center
text = shown(t, 'pu40\r')
ck('fixed center shown', 'H8' in text and '40.0 Hz' in text)
ck('center can be moved', 'H9' in shown(t, ['\x1b[C']))
ev = run(t, 2)
ck('%d muons, all of 16 pixels with full intensity' % len(ev), 45 < len(ev) < 120
   and all(len(e) == 16 and set(e.values()) == {9.922} for e in ev))
ck('ring around center', all({'E9', 'K9', 'H6', 'H12', 'F7', 'J11'} <= set(e) for e in ev))

# Both, with gradient
text = shown(t, 'pgc200\ru20\r')
ck('gradient shown', '0.000-9.922' in text and '>ON<' in text)
ev = run(t, 3)
muons = [e for e in ev if len(e) > 1]
ck('%d cosmic rays and %d muons' % (len(ev) - len(muons), len(muons)),
   500 < len(ev) - len(muons) < 780 and 30 < len(muons) < 100)
ck('some incomplete, with gradient', min(len(e) for e in muons) < 16 and max(len(e) for e in muons) == 16
   and all(len(set(e.values())) > 2 for e in muons if len(e) > 8))

# Limits
text = shown(t, 'c1M\r')
t.pump(0.8)
ck('rate that is too high refused', '\a' in text)
ck('low rate', '0.1 Hz' in shown(t, 'u0.05\r'))
t.key('\x1d')
sys.exit(1 if terminal.failed else 0)
