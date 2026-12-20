"""Bounded chunk/record iteration with caller-owned container semantics."""
from dataclasses import dataclass
from typing import Iterator


@dataclass(frozen=True)
class ChunkSpec:
    """Describe a tag/length header and payload alignment, without assuming IFF.

    Alignment is relative to the supplied ``start`` position. Length fields
    describe payload bytes unless ``length_includes_header`` is selected.
    Container magic, model names and section meanings belong to the caller.
    """
    tag_bytes: int = 4
    length_bytes: int = 4
    byteorder: str = 'big'
    alignment: int = 1
    length_includes_header: bool = False

    def __post_init__(self):
        if any(not isinstance(n, int) or n < 1 for n in
               (self.tag_bytes, self.length_bytes, self.alignment)):
            raise ValueError('Header widths and alignment must be positive integers')
        if self.byteorder not in ('big', 'little'):
            raise ValueError('byteorder must be big or little')


@dataclass(frozen=True)
class Chunk:
    """One decoded header with absolute byte offsets and an uninterpreted payload."""
    tag: bytes
    header_offset: int
    payload_offset: int
    payload: bytes


def iter_chunks(data: bytes, *, spec: ChunkSpec = ChunkSpec(), start: int = 0,
                end=None) -> Iterator[Chunk]:
    """Yield bounded chunks, rejecting incomplete headers, payloads and padding."""
    end = len(data) if end is None else end
    if not 0 <= start <= end <= len(data):
        raise ValueError('Chunk range outside the supplied bytes')
    header_size = spec.tag_bytes + spec.length_bytes
    position = start
    while position < end:
        if position + header_size > end:
            raise ValueError('Truncated chunk header')
        payload_offset = position + header_size
        length = int.from_bytes(data[position + spec.tag_bytes:payload_offset], spec.byteorder)
        if spec.length_includes_header:
            length -= header_size
        if length < 0 or payload_offset + length > end:
            raise ValueError('Truncated chunk payload or invalid length')
        payload_end = payload_offset + length
        # Some formats pad records; others pack them tightly. Never guess.
        extent = payload_end - start
        following = start + ((extent + spec.alignment - 1) // spec.alignment) * spec.alignment
        if following > end:
            raise ValueError('Truncated chunk alignment padding')
        yield Chunk(data[position:position + spec.tag_bytes], position, payload_offset,
                    data[payload_offset:payload_end])
        position = following


def iter_record_payloads(data: bytes, *, record_size: int, payload_offset: int,
                         payload_size: int, trailer_bytes: int = 0):
    """Yield ``(index, record_offset, payload)`` for a caller-described fixed record.

    Counter fields, record identifiers and checks belong in the device adapter.
    A fixed trailer may be excluded explicitly; partial records are rejected.
    """
    if (record_size < 1 or payload_offset < 0 or payload_size < 0
            or payload_offset + payload_size > record_size or trailer_bytes < 0
            or trailer_bytes > len(data)):
        raise ValueError('Invalid fixed-record layout')
    usable = len(data) - trailer_bytes
    if usable % record_size:
        raise ValueError('Truncated fixed-size record')
    for index, offset in enumerate(range(0, usable, record_size)):
        begin = offset + payload_offset
        yield index, offset, data[begin:begin + payload_size]
