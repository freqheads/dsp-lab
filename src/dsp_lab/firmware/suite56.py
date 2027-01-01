"""Strict read-only parsing of externally supplied Suite56 register responses.

No simulator, license, Wine, VM or firmware is bundled or installed. Device
selection, instruction fixtures and interpretation belong to the consumer.
"""
import re

_ANSI = re.compile(r'\x1b\[[0-?]*[ -/]*[@-~]|\x1b\][^\x07]*(?:\x07|\x1b\\)')
_FIELD = re.compile(r'(?<![a-zA-Z0-9_])([a-z][a-z0-9]{0,3})=\s*'
                    r'(\{\$[0-9a-fA-F]+\}|\$[0-9a-fA-F]+)(?![a-zA-Z0-9_}])', re.I)
_REGISTERS = frozenset(('pc sr omr la lc sp ssh ssl ep sz sc vba x0 x1 y0 y1 '
                        'a0 a1 a2 b0 b1 b2').split()
                       + [p + str(i) for p in ('r', 'n', 'm') for i in range(8)])


def parse_suite56_registers(response, *, required):
    """Parse one fresh response, requiring every explicitly named register.

    ``response`` is raw bytes (Latin-1) or text. ``required`` is a nonempty
    iterable of distinct lowercase register names. Return observed hexadecimal
    register values as ints. Missing, duplicate, out-of-range fields or unknown
    required names raise ValueError; no zero defaults or cross-response merging.
    ANSI controls are stripped. Accumulator extensions are 8 bits; other
    supported registers are bounded to 24 bits. A complete valid response says
    nothing about whether it reflects the requested fixture: verify readback.
    """
    if isinstance(response, bytes):
        response = response.decode('latin1')
    if not isinstance(response, str):
        raise TypeError('Expected text or raw bytes')
    required = tuple(required)
    if not required or len(set(required)) != len(required) or any(x not in _REGISTERS for x in required):
        raise ValueError('Expected distinct known required register names')
    values = {}
    for name, raw in _FIELD.findall(_ANSI.sub('', response)):
        name = name.lower()
        if name not in _REGISTERS:
            continue
        if name in values:
            raise ValueError('Ambiguous duplicate register: ' + name)
        value = int(raw.strip('{}').removeprefix('$'), 16)
        if value >= 1 << (8 if name in ('a2', 'b2') else 24):
            raise ValueError('Out-of-range register: ' + name)
        values[name] = value
    missing = set(required) - values.keys()
    if missing:
        raise ValueError('Missing required registers: ' + ', '.join(sorted(missing)))
    return values
