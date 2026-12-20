"""Sparse memory images without chip-specific space names or loader opcodes."""
from dataclasses import dataclass
from typing import Optional


@dataclass(frozen=True)
class MemoryDifference:
    """One changed word; None means the address is absent from that image."""
    space: str
    address: int
    before: Optional[int]
    after: Optional[int]


class SparseMemory:
    """Store unsigned words in caller-named address spaces with explicit write policy."""
    def __init__(self, *, word_bits: int, spaces):
        if not isinstance(word_bits, int) or word_bits < 1:
            raise ValueError('word_bits must be a positive integer')
        names = tuple(spaces)
        if not names or len(names) != len(set(names)) or any(not isinstance(s, str) or not s for s in names):
            raise ValueError('Provide unique nonempty memory-space names')
        self.word_bits = word_bits
        self._spaces = {name: {} for name in names}

    def write(self, space: str, address: int, values, *, overlap: str = 'error', address_step: int = 1) -> list:
        """Atomically write consecutive addresses; return addresses already present.

        ``error`` rejects every overlap, ``replace`` overwrites it, and ``verify``
        permits only identical existing words. A rejected write changes nothing.
        address_step selects the spacing between words (for example, four byte
        addresses per word). Routing, packed commands and entry points stay in
        the adapter.
        """
        if space not in self._spaces:
            raise ValueError('Unknown memory space: ' + space)
        if (not isinstance(address, int) or address < 0 or overlap not in ('error', 'replace', 'verify')
                or not isinstance(address_step, int) or address_step < 1):
            raise ValueError('Invalid address or overlap policy')
        values = list(values)
        if any(not isinstance(v, int) or not 0 <= v < 1 << self.word_bits for v in values):
            raise ValueError('Write contains an out-of-range word')
        memory = self._spaces[space]
        previous = [address + i*address_step for i in range(len(values)) if address + i*address_step in memory]
        if overlap == 'error' and previous:
            raise ValueError('Overlapping memory write')
        if overlap == 'verify' and any(memory[p] != values[(p - address)//address_step] for p in previous):
            raise ValueError('Overlapping words differ')
        memory.update({address + i*address_step: value for i, value in enumerate(values)})
        return previous

    def read(self, space: str, address: int, count: int, *, fill=None, address_step: int = 1) -> list:
        """Read consecutive words; missing addresses raise KeyError unless fill is supplied."""
        if (not isinstance(address, int) or address < 0 or not isinstance(count, int) or count < 0
                or not isinstance(address_step, int) or address_step < 1):
            raise ValueError('Address/count must be nonnegative integers')
        if fill is not None and (not isinstance(fill, int) or not 0 <= fill < 1 << self.word_bits):
            raise ValueError('Fill does not fit the word width')
        memory = self._spaces[space]
        if fill is None:
            return [memory[i] for i in range(address, address + count*address_step, address_step)]
        return [memory.get(i, fill) for i in range(address, address + count*address_step, address_step)]

    def to_dict(self) -> dict:
        """Return a detached dictionary suitable for a caller's existing report format."""
        return {name: dict(values) for name, values in self._spaces.items()}

    def diff(self, other):
        """Return ordered changed addresses; compare words exactly without numeric fitting."""
        if self.word_bits != other.word_bits:
            raise ValueError('Memory word widths differ')
        result = []
        for space in sorted(set(self._spaces) | set(other._spaces)):
            before = self._spaces.get(space, {})
            after = other._spaces.get(space, {})
            for address in sorted(set(before) | set(after)):
                if before.get(address) != after.get(address):
                    result.append(MemoryDifference(space, address, before.get(address), after.get(address)))
        return result
