"""Processor-neutral firmware-analysis mechanisms; device policies stay in adapters."""
from .words import WordFormat, WordReader, sign_extend, decode_words, encode_words, read_hex_words
from .containers import ChunkSpec, Chunk, iter_chunks, iter_record_payloads
from .memory import SparseMemory, MemoryDifference
from .traces import read_jsonl_trace, compare_traces
from .backends import (Architecture, Instruction, DisassemblerBackend, BackendRegistry,
                       HexWordBackend, JsonCommandBackend, Dsp56300Backend, disassemble)

__all__ = ['WordFormat', 'WordReader', 'sign_extend', 'decode_words', 'encode_words',
           'read_hex_words', 'ChunkSpec', 'Chunk', 'iter_chunks', 'iter_record_payloads',
           'SparseMemory', 'MemoryDifference', 'read_jsonl_trace', 'compare_traces',
           'Architecture', 'Instruction', 'DisassemblerBackend', 'BackendRegistry',
           'HexWordBackend', 'JsonCommandBackend', 'Dsp56300Backend', 'disassemble']
