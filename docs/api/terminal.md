# Optional interactive tool transport

`dsp_lab.terminal.PtySession` runs an explicitly supplied command in an owned
POSIX PTY. It uses only the standard library and installs no runtime or simulator.
Run it only in a fresh dedicated single-threaded interpreter worker, launched
with a normal subprocess exec from your application. `fresh_worker=True` is an
explicit caller attestation of this precondition. The Python thread-count guard
rejects a detected violation; it cannot detect native, ObjC or BLAS threads or
prove that forking an application process is safe. Do not call it from a threaded
application, GUI, notebook, or broad analysis process after framework imports.
Run the example with `python examples/terminal_registers.py` in its own process.
Always supply the working directory, complete environment, and argv as separate
arguments. Terminal dimensions default to 40 rows by 160 columns and can be
supplied explicitly (1–1000 cells per dimension). The child does not run through a shell. Importing the module does not
require Wine, a VM, a vendor binary, or a license. Actual PTY sessions require POSIX.

```python
import os
import sys
from dsp_lab.terminal import PtySession

with PtySession([sys.executable, '-u', '-c', "print('READY');input()"],
                cwd=os.getcwd(), env=dict(os.environ), fresh_worker=True) as session:
    startup = session.read_until_quiet(timeout=2, quiet=0.1)
    assert b'READY' in startup.data and not startup.timed_out
    session.send_line('done')
```

`read_until_quiet` returns only fresh bytes plus explicit `eof` and `timed_out`
flags. Timeouts preserve partial output. Silence with `require_output=True`
waits for the full timeout. Output quietness is not a readiness or success
signal: applications must verify their protocol. ANSI controls, local echoes,
and carriage returns remain in the raw byte transcript. The cumulative output
budget defaults to 4 MiB; overflow raises `BufferError` and preserves the bounded
prefix. Each UTF-8 command including its CR must fit in 4096 bytes and cannot
contain CR, LF, or NUL. Context exit terminates/reaps the owned child group and
closes the terminal, including exception paths. `closed` describes only the FD;
`cleanup_complete` separately records successful group signaling and reaping of
the owned leader. Permission failures raise, close the FD, and leave completion
false. Retry `close()` after restoring permission, or recover the recorded owned
PID/group externally. Retrying never closes a reused FD. An exited leader does
not imply its descendants exited; group signal failures remain errors even after
the leader was reaped. Grandchildren cannot be reaped by this process. No default child environment,
runtime discovery, simulator installation, or global process cleanup occurs.

`dsp_lab.firmware.suite56.parse_suite56_registers(response, required=...)`
parses one fresh Suite56 response with explicit required register names. It
accepts `$hex` and `{$hex}` fields and strips ANSI controls. Missing or duplicate
registers, malformed required values and values outside register bounds fail;
there is no zero filling or merging across replies. Require all six accumulator
components, full SR, and PC for an arithmetic before/after contract:

```python
from dsp_lab.firmware.suite56 import parse_suite56_registers

observed = parse_suite56_registers(
    b'a2=$00 a1=$000000 a0=$000000 b2=$00 b1=$000000 b0=$000000 '
    b'sr=$000300 pc=$000100',
    required=('a2', 'a1', 'a0', 'b2', 'b1', 'b0', 'sr', 'pc'))
assert observed['sr'] == 0x300
```

Consumers own device selection, exact input readback, instruction encoding,
execution validation, fixture interpretation, and vendor/runtime provenance.
The parser cannot establish silicon fidelity or whether a tool accepted a write.
Keep licensed tools and firmware external; DSP Lab does not redistribute them.

Transport investigation consulted Matt Borgerson's MIT-licensed
[simdrv.py](https://github.com/xemu-project/dsp56300/blob/f1b9fcdbd10049aba38ad3a952d2eb2628acfe98/tools/difftest/simdrv.py).
See [attribution](../SUITE56_ORIGIN.md).
