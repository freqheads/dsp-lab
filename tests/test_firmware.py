"""Generic binary-analysis contracts, using synthetic words and fictional decoders."""
import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from dsp_lab.firmware import (WordFormat, WordReader, decode_words, encode_words, sign_extend,
    read_hex_words, ChunkSpec, iter_chunks, iter_record_payloads, SparseMemory, compare_traces,
    Architecture, Instruction, BackendRegistry, HexWordBackend, JsonCommandBackend, disassemble)
from dsp_lab.firmware.backends.dsp56300 import Dsp56300Backend


class BinaryWords(unittest.TestCase):
    def test_signed_formats_and_storage_padding(self):
        for format in (WordFormat(2, 12, 'big', True), WordFormat(4, 20, 'little', True),
                       WordFormat(8, 64, 'big', True), WordFormat(4, 16, 'big', True, 8)):
            values = [-(1 << (format.payload_bits-1)), -1, 0, (1 << (format.payload_bits-1))-1]
            self.assertEqual(decode_words(encode_words(values, format), format), values)
        with self.assertRaises(ValueError): decode_words(b'\xff\xff', WordFormat(2, 12, 'big'))
        with self.assertRaises(ValueError): decode_words(b'\x00', WordFormat(2, 12, 'big'))
        with self.assertRaises(ValueError): encode_words([4096], WordFormat(2, 12, 'big'))
        self.assertEqual(sign_extend(0x800, 12), -2048)
        self.assertEqual(read_hex_words('0a ff', word_bits=8), [10, 255])
        with self.assertRaises(ValueError): read_hex_words('100', word_bits=8)

    def test_random_access_addresses_and_count_validation(self):
        format = WordFormat(2, 16, 'little')
        data = encode_words([10, 20, 30], format)
        reader = WordReader(data, format, base_address=0x100, address_step=2)
        self.assertEqual(reader.word_at(0x102), 20)
        self.assertEqual(reader[-1], 30)
        self.assertEqual(reader[1:], [20, 30])
        with self.assertRaises(IndexError): reader.word_at(0x101)
        with self.assertRaises(IndexError): reader.word_at(0x106)
        with self.assertRaises(ValueError): decode_words(data, format, expected_words=4)

    def test_chunks_padding_and_fixed_record_layouts(self):
        data = b'AB'+(3).to_bytes(2,'big')+b'xyz'+b'\0'+b'CD'+(0).to_bytes(2,'big')
        chunks = list(iter_chunks(data, spec=ChunkSpec(2,2,'big',2)))
        self.assertEqual([(c.tag,c.payload_offset,c.payload) for c in chunks],
                         [(b'AB',4,b'xyz'),(b'CD',12,b'')])
        with self.assertRaises(ValueError): list(iter_chunks(data[:-1], spec=ChunkSpec(2,2,'big',2)))
        records = list(iter_record_payloads(b'A12B34xx',record_size=3,payload_offset=1,payload_size=2,trailer_bytes=2))
        self.assertEqual(records,[(0,0,b'12'),(1,3,b'34')])
        with self.assertRaises(ValueError): list(iter_record_payloads(b'A12B3',record_size=3,payload_offset=1,payload_size=2))


class MemoryAndTraces(unittest.TestCase):
    def test_overlaps_are_explicit_and_failed_writes_are_atomic(self):
        memory = SparseMemory(word_bits=12, spaces=['code','data'])
        memory.write('code',4,[10,20])
        with self.assertRaises(ValueError): memory.write('code',3,[99,98])
        self.assertEqual(memory.to_dict()['code'],{4:10,5:20})
        self.assertEqual(memory.write('code',4,[10],overlap='verify'),[4])
        with self.assertRaises(ValueError): memory.write('code',4,[11],overlap='verify')
        memory.write('code',4,[11],overlap='replace')
        other = SparseMemory(word_bits=12,spaces=['code','data'])
        other.write('code',4,[12,20])
        differences = memory.diff(other)
        self.assertEqual([(d.space,d.address,d.before,d.after) for d in differences],[('code',4,11,12)])
        self.assertEqual(memory.read('data',0,2,fill=0),[0,0])
        memory.write('data', 16, [7,8], address_step=4)
        self.assertEqual(memory.read('data',16,2,address_step=4),[7,8])
        with self.assertRaises(ValueError): memory.write('data',0,[4096])

    def test_integer_trace_comparison_never_rounds_through_float(self):
        reference=[{'counter':2**63,'sample':.25}]
        candidate=[{'counter':2**63+1,'sample':.250001}]
        self.assertEqual(compare_traces(reference,candidate,fields=['counter'])['mismatch_count'],1)
        self.assertTrue(compare_traces(reference,candidate,fields=['sample'],atol=.00001)['matched'])
        with self.assertRaises(ValueError): compare_traces(reference,candidate,fields=['missing'])
        with self.assertRaises(ValueError): compare_traces(reference,[],fields=['counter'])
        with self.assertRaises(ValueError): compare_traces([{'x':float('nan')}],[{'x':0}],fields=['x'])


class ChipBackends(unittest.TestCase):
    def test_raw_listing_registry_and_address_steps(self):
        registry = BackendRegistry()
        backend = registry.create('hex-words',word_bits=16,address_step=2)
        rows=list(disassemble([1,2],backend,base_address=0x100))
        self.assertEqual([r.address for r in rows],[0x100,0x102])
        self.assertEqual(rows[0].text,'.word 0x0001')
        with self.assertRaises(ValueError): registry.register('hex-words',HexWordBackend)
        with self.assertRaises(ValueError): list(disassemble([256],HexWordBackend(word_bits=8)))

    def test_backend_coverage_and_words_are_validated(self):
        class Invalid:
            architecture=Architecture('synthetic',8)
            def disassemble(self,words,*,base_address):
                yield Instruction(base_address,(99,),'invented')
        with self.assertRaises(ValueError): list(disassemble([1],Invalid()))
        class Incomplete(Invalid):
            def disassemble(self,words,*,base_address): return iter(())
        with self.assertRaises(ValueError): list(disassemble([1],Incomplete()))

    def test_external_json_decoder_protocol(self):
        code="import json,sys;r=json.load(sys.stdin);json.dump([{'address':r['base_address']+i*r['address_step'],'words':[w],'text':'synthetic'} for i,w in enumerate(r['words'])],sys.stdout)"
        backend=JsonCommandBackend(architecture=Architecture('example',16,2),command=[sys.executable,'-c',code])
        rows=list(disassemble([0x1234,0xabcd],backend,base_address=64))
        self.assertEqual([row.address for row in rows],[64,66])

    def test_dsp56300_listing_transport_uses_no_device_addresses(self):
        with tempfile.TemporaryDirectory() as directory:
            executable=Path(directory)/'driver';executable.write_text('synthetic path')
            backend=Dsp56300Backend(executable=executable)
            listing='000100  123456          nop\n000101  abcdef  000001  synthetic extension\n'
            with patch('dsp_lab.firmware.backends.dsp56300.subprocess.run',return_value=SimpleNamespace(stdout=listing)):
                rows=list(disassemble([0x123456,0xabcdef,1],backend,base_address=0x100))
            self.assertEqual([len(row.words) for row in rows],[1,2])


if __name__=='__main__': unittest.main()
