"""Test of values entered in settings menu in emulator. Argument is the path to the emulator."""
import re
from terminal import *
import terminal


def shown(t, keys, wait=0.25):
    """Send keys and return the text drawn, without control codes"""
    t.out = b''
    for key in keys if isinstance(keys, list) else [keys]:
        t.key(key, wait)
    # Reverse video is removed, so that "A1 / A2" is found whichever LED is inverted
    text = re.sub(r'\x1b\[\d*m', '', t.out.decode(errors='replace'))
    return re.sub(r'\x1b(\[[?\d;]*[A-Za-z]|[78])', ' ', text)


t = T()
text = shown(t, 'S', 0.4)
for keys, value in (('d1.5u', '1.500 us'), ('c750n', '750 ns'), ('x1m', '1.000 ms'), ('x1000', '1.000 ms'), ('t50n', '50 ns'),
                    ('t.05', '50 ns'), ('d.1', '100 ns'), ('d2u', '2.000 us'), ('c1', '1.000 us'), ('x.6u', '600 ns'), ('t100n', '100 ns')):
    ck('time %s is %s' % (keys, value), '  ' + value in shown(t, list(keys + '\r'), 0.12))
for keys in ('d99n', 't49n', 'l1.1m', 'd0'):
    ck('time %s refused' % keys, '\a' in shown(t, list(keys + '\r'), 0.12))
    t.pump(0.8)
ck('SPI clock', '5.000 MHz' in text and '6.818 MHz' in shown(t, 'k7M\r') and '500.0 kHz' in shown(t, 'k500k\r'))
for value, limit in (('50M', '8.824 MHz'), ('20k', '300.0 kHz'), ('999999999M', '8.824 MHz'), ('0', '300.0 kHz')):
    text = shown(t, list('k' + value + '\r'), 0.12)  # As if typed
    ck('SPI clock of %s is limited' % value, limit in text and '\a' not in text)

t.key('\x1d')
sys.exit(1 if terminal.failed else 0)
