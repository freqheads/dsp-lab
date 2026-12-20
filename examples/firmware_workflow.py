"""Run a processor-neutral analysis workflow using entirely synthetic bytes.

    python examples/firmware_workflow.py --output /tmp/dsp-lab-firmware-demo
"""
import argparse
from dataclasses import asdict
from pathlib import Path

from dsp_lab.firmware import (WordFormat, encode_words, decode_words, ChunkSpec, iter_chunks,
    SparseMemory, BackendRegistry, disassemble, compare_traces)
from dsp_lab.provenance import write_json, toolchain


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)

    # A device adapter would supply these layout choices from its own schema.
    format = WordFormat(storage_bytes=2, payload_bits=12, byteorder='big')
    payload = encode_words([1, 2, 3], format)
    container = b'CODE' + len(payload).to_bytes(4, 'big') + payload
    chunk = next(iter_chunks(container, spec=ChunkSpec()))
    words = decode_words(chunk.payload, format)

    memory = SparseMemory(word_bits=12, spaces=['program', 'data'])
    memory.write('program', 0x100, words)
    backend = BackendRegistry().create('hex-words', word_bits=12)
    listing = [asdict(instruction) for instruction in disassemble(words, backend, base_address=0x100)]
    trace = compare_traces([{'sample': 12, 'state': 3}], [{'sample': 12, 'state': 3}],
                           fields=['sample', 'state'])
    write_json(args.output/'analysis.json', {'dsp_lab': toolchain(), 'memory': memory.to_dict(),
                                           'listing': listing, 'trace': trace})
    print(args.output/'analysis.json')


if __name__ == '__main__': main()
