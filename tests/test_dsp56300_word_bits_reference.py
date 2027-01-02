"""Strict scalar/opcode reference-envelope checks; no external CPU required."""
import importlib.util
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location(
    'word_bits_reference_tool', Path(__file__).resolve().parents[1] /
    'tools/check_dsp56300_word_bits.py')
TOOL = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(TOOL)


def transcript():
    lines = ['MemoryBuffer@213: MMU based DSP memory setup successful',
             'Jit@154: No profiler detected']
    lines += [f'OPCODE BSET_X0 bit={bit} opcode={0x0ac460 | bit:06x} '
              f'words=1 cycles=2 text=bset #${bit:x},x0' for bit in range(24)]
    lines += ['PASS synthetic_word_bit_set cases=360448 positions=24 '
              'boundaryCases=294912 randomCases=65536 carry0=180224 carry1=180224 '
              'literalFacts=24 fullCoreAndRaw16=1 dataReads=0 writes=0 '
              'actualInstructions=360448 actualModelCycles=720896 '
              'firmwareUsed=0 hardwareClaim=0']
    return '\n'.join(lines) + '\n'


class WordBitsReferenceEnvelope(unittest.TestCase):
    def test_complete_envelope(self):
        result = TOOL.check_output(transcript())
        self.assertEqual(result['cases'], 360448)
        self.assertEqual(result['positions'], 24)

    def test_requires_real_mmu_and_clean_diagnostics(self):
        for invalid in [transcript().replace('MMU based DSP memory setup successful',
                                             'fallback heap memory'),
                        transcript().split('\n', 1)[1],
                        transcript() + 'unrelated warning\n']:
            with self.assertRaises(ValueError):
                TOOL.check_output(invalid)

    def test_all_exact_encodings_and_destinations(self):
        text = transcript()
        for invalid in [text.replace('opcode=0ac477', 'opcode=0ac478'),
                        text.replace('words=1 cycles=2', 'words=2 cycles=2', 1),
                        text.replace('text=bset #$0,x0', 'text=nop'),
                        text.replace('OPCODE BSET_X0 bit=23', 'OPCODE BSET_X0 bit=22')]:
            with self.assertRaises(ValueError):
                TOOL.check_output(invalid)

    def test_rejects_partial_or_mislabelled_domains(self):
        text = transcript()
        for old, new in [('cases=360448', 'cases=1'), ('fullCoreAndRaw16=1', 'fullCoreAndRaw16=0'),
                         ('actualModelCycles=720896', 'actualModelCycles=720895'),
                         ('firmwareUsed=0', 'firmwareUsed=1'),
                         ('hardwareClaim=0', 'hardwareClaim=1'), ('writes=0', 'writes=1')]:
            with self.assertRaises(ValueError):
                TOOL.check_output(text.replace(old, new))

    def test_requires_both_data_bit_carry_controls(self):
        for invalid in [transcript().replace('carry0=180224', 'carry0=0'),
                        transcript().replace('carry1=180224', 'carry1=180223'),
                        transcript().replace('carry1=180224 ', '')]:
            with self.assertRaises(ValueError):
                TOOL.check_output(invalid)

    def test_rejects_duplicate_or_malformed_scalar_fields(self):
        for old, new in [('cases=360448', 'cases=1 cases=360448'),
                         ('cases=360448', 'cases=0360448'),
                         ('cases=360448', 'cases=360448,'),
                         ('hardwareClaim=0', 'hardwareClaim=0 unknownDiagnostic=1'),
                         ('hardwareClaim=0', 'hardwareClaim=0 trailing-warning')]:
            with self.assertRaises(ValueError):
                TOOL.check_output(transcript().replace(old, new))

    def test_requires_exact_fixed_diagnostics(self):
        for old in ['MemoryBuffer@213: MMU based DSP memory setup successful',
                    'Jit@154: No profiler detected']:
            with self.assertRaises(ValueError):
                TOOL.check_output(transcript().replace(old, old + ' unexpected-diagnostic'))
        with self.assertRaises(ValueError):
            TOOL.check_output(transcript() + 'Jit@154: No profiler detected\n')
