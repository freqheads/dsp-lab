"""Explicit binary word formats, independent of processor or device layouts."""
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable, Sequence, Union


def sign_extend(value: int, bits: int) -> int:
    """Interpret an unsigned ``bits``-wide payload as a signed two's-complement value."""
    if not isinstance(bits, int) or bits < 1:
        raise ValueError('bits must be a positive integer')
    if not isinstance(value, int) or not 0 <= value < 1 << bits:
        raise ValueError('Value does not fit the unsigned payload')
    return value - (1 << bits) if value & (1 << (bits - 1)) else value


@dataclass(frozen=True)
class WordFormat:
    """Describe storage bytes, meaningful payload bits, byte order and signedness.

    For example, a 24-bit DSP may use three packed bytes on disk or a 24-bit
    payload in a four-byte debugger slot. These are distinct explicit formats.
    Padding bits must be zero; bit_offset selects low padding before the
    payload. Signedness applies to the payload, not its storage slot.
    """
    storage_bytes: int
    payload_bits: int
    byteorder: str
    signed: bool = False
    bit_offset: int = 0

    def __post_init__(self):
        if not isinstance(self.storage_bytes, int) or self.storage_bytes < 1:
            raise ValueError('storage_bytes must be a positive integer')
        if not isinstance(self.payload_bits, int) or not 1 <= self.payload_bits <= 8 * self.storage_bytes:
            raise ValueError('payload_bits must fit the storage slot')
        if not isinstance(self.bit_offset, int) or self.bit_offset < 0 or self.bit_offset + self.payload_bits > 8 * self.storage_bytes:
            raise ValueError('bit_offset leaves too little room for the payload')
        if self.byteorder not in ('big', 'little'):
            raise ValueError('byteorder must be big or little')


class WordReader(Sequence[int]):
    """Read words by index or address without allocating an entire decoded snapshot.

    ``base_address`` is the address of index zero; ``address_step`` is the
    number of address units occupied by each word. Indexing validates the
    selected payload. Use ``decode_words`` when every word must be validated.
    """
    def __init__(self, data: bytes, format: WordFormat, *, base_address: int = 0,
                 address_step: int = 1):
        if len(data) % format.storage_bytes:
            raise ValueError('Byte count is not a whole number of storage words')
        if not isinstance(base_address, int) or base_address < 0:
            raise ValueError('base_address must be a nonnegative integer')
        if not isinstance(address_step, int) or address_step < 1:
            raise ValueError('address_step must be a positive integer')
        self._data = memoryview(data)
        self.format = format
        self.base_address = base_address
        self.address_step = address_step

    def __len__(self):
        return len(self._data) // self.format.storage_bytes

    def __getitem__(self, index: Union[int, slice]):
        if isinstance(index, slice):
            return [self[i] for i in range(*index.indices(len(self)))]
        if index < 0:
            index += len(self)
        if not 0 <= index < len(self):
            raise IndexError('Word index outside the image')
        offset = index * self.format.storage_bytes
        value = int.from_bytes(self._data[offset:offset + self.format.storage_bytes], self.format.byteorder)
        mask = ((1 << self.format.payload_bits) - 1) << self.format.bit_offset
        if value & ~mask:
            raise ValueError(f'Nonzero padding bits at word index {index}')
        value >>= self.format.bit_offset
        return sign_extend(value, self.format.payload_bits) if self.format.signed else value

    def word_at(self, address: int) -> int:
        """Read a processor address, rejecting misalignment and out-of-image access."""
        relative = address - self.base_address
        if relative < 0 or relative % self.address_step:
            raise IndexError('Address is below the image or is not word-aligned')
        return self[relative // self.address_step]


def decode_words(data: bytes, format: WordFormat, *, expected_words=None) -> list:
    """Decode and validate every word; optionally require an exact word count."""
    reader = WordReader(data, format)
    if expected_words is not None and len(reader) != expected_words:
        raise ValueError('Unexpected word count')
    return list(reader)


def encode_words(values: Iterable[int], format: WordFormat) -> bytes:
    """Encode signed/unsigned payloads with zero storage padding and explicit endianness."""
    low = -(1 << (format.payload_bits - 1)) if format.signed else 0
    high = (1 << (format.payload_bits - (1 if format.signed else 0))) - 1
    output = bytearray()
    for value in values:
        if not isinstance(value, int) or not low <= value <= high:
            raise ValueError('Value does not fit the configured word format')
        # Negative payloads are two's complement inside the payload width only.
        unsigned = value + (1 << format.payload_bits) if value < 0 else value
        output.extend((unsigned << format.bit_offset).to_bytes(format.storage_bytes, format.byteorder))
    return bytes(output)


def read_hex_words(text: str, *, word_bits: int) -> list:
    """Parse whitespace-separated hexadecimal words and validate their unsigned width."""
    if not isinstance(word_bits, int) or word_bits < 1:
        raise ValueError('word_bits must be a positive integer')
    values = [int(token, 16) for token in text.split()]
    if any(not 0 <= value < 1 << word_bits for value in values):
        raise ValueError('Hexadecimal word outside the configured payload width')
    return values
