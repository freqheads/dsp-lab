"""Processor-neutral disassembler contracts, validation and optional discovery."""
from dataclasses import dataclass
from importlib import metadata
from typing import Iterable, Protocol, Sequence


@dataclass(frozen=True)
class Architecture:
    """Describe instruction words and how their indices advance processor addresses."""
    name: str
    word_bits: int
    address_step: int = 1

    def __post_init__(self):
        if not isinstance(self.name, str) or not self.name:
            raise ValueError('Architecture name is required')
        if not isinstance(self.word_bits, int) or self.word_bits < 1:
            raise ValueError('word_bits must be a positive integer')
        if not isinstance(self.address_step, int) or self.address_step < 1:
            raise ValueError('address_step must be a positive integer')


@dataclass(frozen=True)
class Instruction:
    """One listing record, including the exact input words consumed by the decoder."""
    address: int
    words: tuple
    text: str

    def __post_init__(self):
        object.__setattr__(self, 'words', tuple(self.words))
        if (not isinstance(self.address, int) or isinstance(self.address, bool)
                or self.address < 0 or not isinstance(self.text, str)):
            raise ValueError('Instruction needs a nonnegative address and text')


class DisassemblerBackend(Protocol):
    """Implement this batch interface to add a processor without changing DSP Lab.

    A backend may use a Python library, a native extension, or one external tool
    invocation. It owns decoding; the common driver checks input coverage and
    address accounting. Listings are candidates, not proof of executable code.
    """
    architecture: Architecture

    def disassemble(self, words: Sequence[int], *, base_address: int) -> Iterable[Instruction]:
        ...


def disassemble(words, backend: DisassemblerBackend, *, base_address: int = 0):
    """Yield validated instructions; reject invented words, gaps and incomplete coverage.

    The backend's address_step defines address units independently of storage
    byte width. No device memory map, entry point or firmware version is assumed.
    Consume the iterator fully to validate coverage of the complete input.
    """
    architecture = backend.architecture
    values = tuple(words)
    if not isinstance(base_address, int) or base_address < 0:
        raise ValueError('base_address must be a nonnegative integer')
    if any(not isinstance(v, int) or isinstance(v, bool) or not 0 <= v < 1 << architecture.word_bits for v in values):
        raise ValueError('Input words do not fit the architecture')
    consumed = 0
    for instruction in backend.disassemble(values, base_address=base_address):
        count = len(instruction.words)
        address = base_address + consumed * architecture.address_step
        if any(not isinstance(v, int) or isinstance(v, bool) for v in instruction.words):
            raise ValueError('Backend words must be unsigned integers')
        if count < 1 or instruction.address != address:
            raise ValueError('Backend made no progress or returned a noncontiguous address')
        if instruction.words != values[consumed:consumed + count] or consumed + count > len(values):
            raise ValueError('Backend output does not match its input words')
        consumed += count
        yield instruction
    if consumed != len(values):
        raise ValueError('Backend did not consume the complete input')


class HexWordBackend:
    """Produce a lossless raw-word listing when instruction semantics are unavailable."""
    def __init__(self, *, word_bits=8, address_step=1):
        self.architecture = Architecture('hex-words', word_bits, address_step)

    def disassemble(self, words, *, base_address):
        digits = (self.architecture.word_bits + 3) // 4
        for index, word in enumerate(words):
            yield Instruction(base_address + index * self.architecture.address_step,
                              (word,), f'.word 0x{word:0{digits}x}')


class BackendRegistry:
    """Register decoder factories explicitly, with opt-in installed-plugin discovery."""
    def __init__(self):
        self._factories = {}
        self.register('hex-words', HexWordBackend)

    def register(self, name, factory, *, replace=False):
        """Add a callable factory; reject accidental duplicate backend names."""
        if not isinstance(name, str) or not name or not callable(factory):
            raise ValueError('Backend name and callable factory required')
        if name in self._factories and not replace:
            raise ValueError('Backend already registered: ' + name)
        self._factories[name] = factory

    def names(self):
        """Return registered names without instantiating or importing optional tools."""
        return tuple(sorted(self._factories))

    def create(self, name, **options):
        """Construct a registered backend with its documented backend-specific options."""
        if name not in self._factories:
            raise ValueError('Unknown backend: ' + name)
        backend = self._factories[name](**options)
        if not isinstance(backend.architecture, Architecture) or not callable(backend.disassemble):
            raise TypeError('Factory did not return a disassembler backend')
        return backend

    def load_entry_points(self, *, group='dsp_lab.disassemblers'):
        """Load explicitly requested installed factories from the standard entry-point group.

        Optional plugins are ordinary installed Python code. Discovery is never
        performed just by importing DSP Lab or constructing a registry.
        """
        available = metadata.entry_points()
        entries = available.select(group=group) if hasattr(available, 'select') else available.get(group, ())
        for entry in entries:
            self.register(entry.name, entry.load())
