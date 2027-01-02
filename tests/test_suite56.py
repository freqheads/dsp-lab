import unittest
from dsp_lab.firmware.suite56 import parse_suite56_registers


class Suite56Tests(unittest.TestCase):
    def test_strict_complete_observed_snapshot(self):
        raw = b'\x1b[2Ja2={$7f} a1=$ffffff a0=$ffffff b2=$00 b1=$000000 b0=$000000 sr={$000300} pc=$000100'
        required = ('a2', 'a1', 'a0', 'b2', 'b1', 'b0', 'sr', 'pc')
        d = parse_suite56_registers(raw, required=required)
        self.assertEqual(d['a2'], 0x7f)
        self.assertEqual(d['a1'], 0xffffff)
        self.assertEqual(d['pc'], 0x100)
        self.assertEqual(d['sr'], 0x300)

    def test_no_defaults_merging_or_malformed_tokens(self):
        for response in ('pc=$100', 'sr=$300 sr=$300 pc=$100', 'sr=$1000000 pc=$100',
                         'sr=$300junk pc=$100', 'sr={$300 pc=$100', 'sr=$300} pc=$100'):
            with self.subTest(response=response), self.assertRaises(ValueError):
                parse_suite56_registers(response, required=('pc', 'sr'))
        with self.assertRaises(ValueError): parse_suite56_registers('a2=$100', required=('a2',))
        for required in ((), ('unknown',), ('pc', 'pc')):
            with self.assertRaises(ValueError): parse_suite56_registers('pc=$100', required=required)


if __name__ == '__main__': unittest.main()
