"""Explicit terminal-presentation normalization and literal provenance ranges.

No terminal emulation, register parsing, inferred output or cross-span search.
Callers select an owning span, compose their anchors, and decide acceptance.
"""
from bisect import bisect_right
from dataclasses import dataclass
import re
from typing import Iterable, Tuple


@dataclass(frozen=True)
class TerminalLiteralPolicy:
    """Opt-in removals; all other characters remain literal.

    Highlight normalization accepts only numeric ``{$HEX}`` brace pairs and
    rejects every other brace, including an unmatched brace. Whitespace means
    ASCII space, tab, CR, LF, FF and VT, never Unicode ``\\s``.
    """
    csi: bool = False
    ascii_whitespace: bool = False
    numeric_highlight_braces: bool = False

    def __post_init__(self):
        if any(type(value) is not bool for value in (
                self.csi, self.ascii_whitespace, self.numeric_highlight_braces)):
            raise TypeError('Terminal literal policy fields must be booleans')


@dataclass(frozen=True)
class NormalizedTerminalLiteral:
    """Factory-produced immutable text and character-offset mapping.

    Offsets are half-open Python character intervals. For caller-decoded
    Latin-1 input, they are also byte offsets into that exact original input.
    Removed leading/trailing presentation is excluded from returned ranges.
    Direct construction is not a supported mapping-validation entry point.
    """
    text: str
    raw_length: int
    _segments: Tuple[Tuple[int, int, int, int], ...]
    _starts: Tuple[int, ...]

    def raw_range(self, start: int, stop: int) -> Tuple[int, int]:
        """Map a nonempty normalized interval to its original raw interval.

        Internal removed characters remain inside the enclosing raw range.
        Invalid/empty intervals raise ValueError; inputs are never clamped.
        """
        if (type(start) is not int or type(stop) is not int or
                not 0 <= start < stop <= len(self.text)):
            raise ValueError('Require a nonempty in-range normalized interval')

        def locate(index):
            segment = self._segments[bisect_right(self._starts, index) - 1]
            if not segment[0] <= index < segment[1]:
                raise ValueError('Normalized index is outside a retained segment')
            return segment[2] + index - segment[0]

        return locate(start), locate(stop - 1) + 1


@dataclass(frozen=True)
class TerminalLiteralMatch:
    """One required literal's half-open normalized and raw character ranges."""
    needle_index: int
    normalized_start: int
    normalized_stop: int
    raw_start: int
    raw_stop: int


class TerminalLiteralMismatch(ValueError):
    """First failed required needle; no raw or needle content is disclosed."""
    def __init__(self, needle_index: int, *, empty: bool = False):
        self.needle_index = needle_index
        self.empty = empty
        reason = 'is empty' if empty else 'was not found in order'
        super().__init__(f'Required terminal literal {needle_index} {reason}')


def normalize_terminal_literal(
        raw: str, *, policy: TerminalLiteralPolicy) -> NormalizedTerminalLiteral:
    """Normalize only selected presentation, retaining exact offset provenance.

    CSI syntax is ESC ``[`` + parameter bytes 0x30..0x3f + intermediate bytes
    0x20..0x2f + final byte 0x40..0x7e. Unknown/incomplete escapes, other
    controls, non-ASCII whitespace, case and punctuation remain literal.
    Non-numeric/unmatched braces raise ValueError when brace removal is on.
    This allocates text/segment storage and is intended for offline inspection.
    """
    if not isinstance(raw, str) or not isinstance(policy, TerminalLiteralPolicy):
        raise TypeError('Require text and an explicit TerminalLiteralPolicy')
    patterns = []
    if policy.csi:
        patterns.append(r'\x1b\[[0-?]*[ -/]*[@-~]')
    if policy.ascii_whitespace:
        patterns.append(r'[ \t\r\n\f\v]+')
    if policy.numeric_highlight_braces:
        if re.search(r'[{}]', re.sub(r'\{\$[0-9a-fA-F]+\}', '', raw)):
            raise ValueError('Only numeric {$HEX} highlight braces are admitted')
        patterns.append(r'[{}]')
    removals = re.finditer('|'.join(patterns), raw) if patterns else ()
    pieces = []
    segments = []
    cursor = count = 0
    for match in removals:
        if match.start() > cursor:
            piece = raw[cursor:match.start()]
            pieces.append(piece)
            segments.append((count, count + len(piece), cursor, match.start()))
            count += len(piece)
        cursor = match.end()
    if cursor < len(raw):
        pieces.append(raw[cursor:])
        segments.append((count, count + len(raw) - cursor, cursor, len(raw)))
    return NormalizedTerminalLiteral(
        ''.join(pieces), len(raw), tuple(segments), tuple(s[0] for s in segments))


def match_ordered_terminal_literals(
        raw: str, needles: Iterable[str], *,
        policy: TerminalLiteralPolicy) -> Tuple[TerminalLiteralMatch, ...]:
    """Find every complete normalized needle in one caller-selected raw span.

    Anchors must be supplied as part of each needle. Search starts at the prior
    match's normalized end, so matches cannot overlap or reuse an occurrence.
    Empty input needles and missing matches raise TerminalLiteralMismatch with
    the first failed index. No partial match list is returned. An empty needle
    iterable succeeds with an empty tuple. There is no search in other spans,
    line inference, content reconstruction, fitting or fallback normalization.
    """
    span = normalize_terminal_literal(raw, policy=policy)
    matches = []
    cursor = 0
    for index, needle in enumerate(needles):
        text = normalize_terminal_literal(needle, policy=policy).text
        if not text:
            raise TerminalLiteralMismatch(index, empty=True)
        at = span.text.find(text, cursor)
        if at < 0:
            raise TerminalLiteralMismatch(index)
        stop = at + len(text)
        start_raw, stop_raw = span.raw_range(at, stop)
        matches.append(TerminalLiteralMatch(index, at, stop, start_raw, stop_raw))
        cursor = stop
    return tuple(matches)
