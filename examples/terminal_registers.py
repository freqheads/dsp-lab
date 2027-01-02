"""Run a synthetic PTY/register protocol example without any vendor runtime."""
import os
import sys
from dsp_lab.terminal import PtySession
from dsp_lab.firmware.suite56 import parse_suite56_registers

code = "print('READY');input();print('a2=$00 a1=$000002 a0=$000000 b2=$00 b1=$000000 b0=$000000 sr=$000300 pc=$000101');input()"
with PtySession([sys.executable, '-u', '-c', code], cwd=os.getcwd(), env=dict(os.environ), fresh_worker=True) as session:
    startup = session.read_until_quiet(timeout=5, quiet=.1)
    assert b'READY' in startup.data and not startup.timed_out
    session.send_line('snapshot')
    result = session.read_until_quiet(timeout=5, quiet=.1)
    assert not result.timed_out and not result.eof
    registers = parse_suite56_registers(result.data, required=('a2', 'a1', 'a0', 'b2', 'b1', 'b0', 'sr', 'pc'))
    assert registers['a1'] == 2 and registers['pc'] == 0x101
    print(registers)
