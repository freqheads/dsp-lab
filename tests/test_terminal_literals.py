"""Literal provenance, selective presentation, anchors and source offsets."""
from dataclasses import FrozenInstanceError
import unittest

from dsp_lab.terminal_literals import (
    TerminalLiteralMismatch, TerminalLiteralPolicy,
    match_ordered_terminal_literals, normalize_terminal_literal)


EXPLICIT = TerminalLiteralPolicy(
    csi=True, ascii_whitespace=True, numeric_highlight_braces=True)


class TerminalLiteralTests(unittest.TestCase):
    def test_default_preserves_every_latin1_byte_and_exact_offsets(self):
        raw = bytes(range(256)).decode('latin1')
        result = normalize_terminal_literal(raw, policy=TerminalLiteralPolicy())
        self.assertEqual(result.text, raw)
        self.assertEqual(result.raw_length, 256)
        for index in range(256):
            self.assertEqual(result.raw_range(index, index + 1), (index, index + 1))
        with self.assertRaises(FrozenInstanceError):
            result.text = 'changed'

    def test_explicit_presentation_and_half_open_raw_ranges(self):
        raw = ' \x1b[31mAA \t{$0a}\r\nBB\x1b[0m \n'
        result = normalize_terminal_literal(raw, policy=EXPLICIT)
        self.assertEqual(result.text, 'AA$0aBB')
        self.assertEqual(result.raw_range(0, 7),
                         (raw.index('AA'), raw.index('BB') + 2))
        self.assertEqual(result.raw_range(2, 5),
                         (raw.index('$0a'), raw.index('$0a') + 3))
        self.assertEqual(result.raw_range(1, 6),
                         (raw.index('AA') + 1, raw.index('BB') + 1))

    def test_only_ascii_whitespace_is_removed(self):
        raw = 'a \t\r\n\f\vb\u00a0c\u2003d'
        value = normalize_terminal_literal(
            raw, policy=TerminalLiteralPolicy(ascii_whitespace=True))
        self.assertEqual(value.text, 'ab\u00a0c\u2003d')
        self.assertEqual(value.raw_range(2, 3),
                         (raw.index('\u00a0'), raw.index('\u00a0') + 1))

    def test_unknown_escape_controls_and_punctuation_remain_literal(self):
        raw = '\x1b[2KX\x1b]title\x07Y\x1b[31\x08Z,;'
        result = normalize_terminal_literal(raw, policy=EXPLICIT)
        self.assertEqual(result.text, 'X\x1b]title\x07Y\x1b[31\x08Z,;')
        with self.assertRaises(TerminalLiteralMismatch):
            match_ordered_terminal_literals(raw, ['XYZ,;'], policy=EXPLICIT)

    def test_braces_are_strictly_numeric_and_opt_in(self):
        raw = '{$Ab12}'
        self.assertEqual(normalize_terminal_literal(raw, policy=EXPLICIT).text, '$Ab12')
        self.assertEqual(normalize_terminal_literal(
            raw, policy=TerminalLiteralPolicy()).text, raw)
        for invalid in ('{$}', '{FF}', '{$0X}', '{$1', '$1}', '{{{$1}}}'):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                normalize_terminal_literal(invalid, policy=EXPLICIT)

    def test_ordered_matches_cannot_reuse_or_overlap_occurrences(self):
        raw = ' $1 \x1b[31m$1\x1b[0m '
        matches = match_ordered_terminal_literals(raw, ['$1', '$1'], policy=EXPLICIT)
        self.assertEqual([(m.normalized_start, m.normalized_stop) for m in matches],
                         [(0, 2), (2, 4)])
        self.assertEqual([(m.raw_start, m.raw_stop) for m in matches],
                         [(raw.index('$1'), raw.index('$1') + 2),
                          (raw.rindex('$1'), raw.rindex('$1') + 2)])
        with self.assertRaises(TerminalLiteralMismatch) as error:
            match_ordered_terminal_literals(raw, ['$1'] * 3, policy=EXPLICIT)
        self.assertEqual(error.exception.needle_index, 2)
        self.assertFalse(error.exception.empty)
        with self.assertRaises(TerminalLiteralMismatch) as error:
            match_ordered_terminal_literals('ABABA', ['ABA', 'ABA'], policy=EXPLICIT)
        self.assertEqual(error.exception.needle_index, 1)

    def test_caller_anchors_bind_identical_bodies_to_distinct_observations(self):
        before = 'log before\r\nA=$12 B=$34\r\n'
        repeat = 'log repeat\r\nA=$12 B=$34\r\n'
        raw = 'log before\r\nA=\x1b[31m$12\x1b[0m B=$34\r\n' + repeat
        matches = match_ordered_terminal_literals(raw, [before, repeat], policy=EXPLICIT)
        self.assertEqual([m.needle_index for m in matches], [0, 1])
        with self.assertRaises(TerminalLiteralMismatch) as error:
            match_ordered_terminal_literals(before * 10, [before, repeat], policy=EXPLICIT)
        self.assertEqual(error.exception.needle_index, 1)
        self.assertNotIn('$12', str(error.exception))
        with self.assertRaises(TerminalLiteralMismatch):
            match_ordered_terminal_literals(raw, [before.replace('$12', '$13')],
                                           policy=EXPLICIT)

    def test_empty_success_is_distinct_from_missing_or_empty_required_literal(self):
        self.assertEqual(match_ordered_terminal_literals('', [], policy=EXPLICIT), ())
        with self.assertRaises(TerminalLiteralMismatch) as error:
            match_ordered_terminal_literals('anything', [' \r\n'], policy=EXPLICIT)
        self.assertEqual(error.exception.needle_index, 0)
        self.assertTrue(error.exception.empty)
        with self.assertRaises(TerminalLiteralMismatch) as error:
            match_ordered_terminal_literals('', ['required'], policy=EXPLICIT)
        self.assertFalse(error.exception.empty)

    def test_invalid_ranges_are_never_clamped(self):
        mapped = normalize_terminal_literal(' a b ', policy=EXPLICIT)
        for start, stop in [(-1, 1), (0, 0), (2, 2), (0, 3), (True, 2), (0, 1.0)]:
            with self.subTest(start=start, stop=stop), self.assertRaises(ValueError):
                mapped.raw_range(start, stop)
        with self.assertRaises(ValueError):
            normalize_terminal_literal('', policy=EXPLICIT).raw_range(0, 1)

    def test_input_and_policy_types_are_explicit(self):
        with self.assertRaises(TypeError):
            TerminalLiteralPolicy(csi=1)
        with self.assertRaises(TypeError):
            normalize_terminal_literal(b'bytes', policy=EXPLICIT)
        with self.assertRaises(TypeError):
            normalize_terminal_literal('text', policy=None)


if __name__ == '__main__':
    unittest.main()
