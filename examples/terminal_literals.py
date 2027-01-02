"""Synthetic anchored terminal-output provenance; no child process is started."""
from dsp_lab.terminal_literals import TerminalLiteralPolicy, match_ordered_terminal_literals

raw = 'show first\r\nvalue=\x1b[31m$12\x1b[0m\r\nshow second\r\nvalue=$12\r\n'
needles = ['show first\nvalue={$12}', 'show second\nvalue={$12}']
policy = TerminalLiteralPolicy(csi=True, ascii_whitespace=True,
                              numeric_highlight_braces=True)
for match in match_ordered_terminal_literals(raw, needles, policy=policy):
    print(match.needle_index, match.raw_start, match.raw_stop)
