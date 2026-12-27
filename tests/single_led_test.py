"""Test of single LED menu in emulator. Argument is the path to the emulator."""
import re
from terminal import *
import terminal


def flashes():
    """Names of pixels, in the order that they flashed"""
    names = []
    for line in open(B + '.log'):
        m = re.search(r'FLASH (\w+) \(cell', line)
        if m:
            names.append(m[1])
    return names


def shown(t, key, wait=0.25):
    """Send key and return what was drawn"""
    t.out = b''
    t.key(key, wait)
    return t.out.decode(errors='replace')


def hold(t, key, n):
    """Send key n times, fast enough to count as being held down"""
    t.out = b''
    for i in range(n):
        t.key(key, 0.03)
    t.pump(0.2)
    return t.out.decode(errors='replace')


def last_frequency(text):
    # Only the frequency has one decimal in Hz or three in kHz, and it is drawn last
    return re.findall(r'[\d.]+ k?Hz', text)[-1]


all_cells = [r + str(c) for r in 'ABCDEFGHIJKLMNOP' for c in range(1, 17)]
prototype = [n for n in all_cells if n[0] in 'HI' or n[1:] in ('8', '9')
             or n in ('A1', 'A16', 'P1', 'P16')]

t = T()
t.pump(0.6)
t.key('p', 0.3)
text = shown(t, '1', 0.4)
ck('maximum rate in kHz', '490.2 kHz' in text and '490196' not in text)
ck('pixel shown when fixed', 'A1' in text)
ck('cursor moves fixed pixel', 'A2' in shown(t, '\x1b[C'))

text = shown(t, 'p')
ck('random, pixel not shown', 'random' in text and '--' in text and 'A2' not in text)
text = shown(t, '\x1b[C')
ck('cursor refused when random', '\a' in text and 'A3' not in text)
text = shown(t, 'p')
ck('sequence, pixel not shown', 'sequence' in text and '--' in text)
ck('cursor refused in sequence', '\a' in shown(t, '\x1b[B'))

# Intensity settings that are not used are hidden, and cannot be changed
text = shown(t, 'i')
ck('random intensity: fixed value hidden', '128' not in text and '255' in text and '--' in text)
for key in '<>m':
    text = shown(t, key)
    ck('"%s" refused when random' % key, '\a' in text and '128' not in text and '_' not in text)
t.typ('a20\r')
ck('minimum can be set when random', '20' in t.out.decode(errors='replace'))
text = shown(t, 'i')
values = re.sub(r'\x1b(\[[?\d;]*[A-Za-z]|[78])', ' ', text).split()
ck('fixed intensity: limits hidden', values[values.index('128'):][:3] == ['128', '--', '--'])
for key in 'ab':
    text = shown(t, key)
    ck('"%s" refused when fixed' % key, '\a' in text and '_' not in text)
ck('">" works when fixed', '129' in shown(t, '>'))

# Steps in frequency
ck('100 to 101 Hz', last_frequency(shown(t, '+')) == '101.0 Hz')
ck('101 to 100 Hz', last_frequency(shown(t, '-')) == '100.0 Hz')
f = last_frequency(hold(t, '+', 14))
ck('held for 14, 10 steps of 1 Hz and 4 of 10 Hz: ' + f, f == '150.0 Hz')
for start, key, end in (('29.9', '+', '30.0 Hz'), ('30', '+', '31.0 Hz'), ('30', '-', '29.9 Hz'),
                        ('300', '+', '310.0 Hz'), ('300', '-', '299.0 Hz'), ('990', '+', '1.000 kHz'),
                        ('3000', '+', '3.100 kHz'), ('30000', '+', '31.000 kHz'),
                        ('300000', '+', '310.000 kHz'), ('0.2', '-', '0.1 Hz')):
    t.typ('f' + start + '\r')
    f = last_frequency(shown(t, key))
    ck('%s Hz %s gives %s' % (start, key, f), f == end)
ck('beeps at minimum', '\a' in shown(t, '-'))
t.typ('f490000\r')
f = last_frequency(shown(t, '+'))
ck('limited to maximum: ' + f, f == '490.196 kHz')
ck('beeps at maximum', '\a' in shown(t, '+'))

# Sequence of pixels, more than once around for each version of the board
t.typ('f400\r')
n = len(flashes())
t.key('E', 1.6)
t.key('E', 0.4)
f = flashes()[n:]
ck('256 LED sequence, %d flashes' % len(f),
   len(f) > 512 and f == [all_cells[i % 256] for i in range(len(f))])
t.key('q')
t.key('q')
t.key('S', 0.3)
t.key('v')
t.key('q')
t.key('p', 0.3)
t.key('1', 0.4)
n = len(flashes())
t.key('E', 0.8)
t.key('E', 0.4)
f = flashes()[n:]
ck('64 LED sequence, %d flashes' % len(f), len(prototype) == 64 and
   len(f) > 128 and f == [prototype[i % 64] for i in range(len(f))])

t.key('\x1d')
sys.exit(1 if terminal.failed else 0)
