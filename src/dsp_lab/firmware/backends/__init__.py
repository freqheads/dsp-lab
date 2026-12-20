"""Stable backend interface plus opt-in external/architecture adapters."""
from .base import Architecture, Instruction, DisassemblerBackend, BackendRegistry, HexWordBackend, disassemble
from .command import JsonCommandBackend
from .dsp56300 import Dsp56300Backend, driver_source

__all__ = ['Architecture', 'Instruction', 'DisassemblerBackend', 'BackendRegistry',
           'HexWordBackend', 'disassemble', 'JsonCommandBackend', 'Dsp56300Backend', 'driver_source']
