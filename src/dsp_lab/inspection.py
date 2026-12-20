"""Read-only binary inspection using installed platform tools."""
from pathlib import Path
import shutil
import subprocess
from .provenance import sha256, toolchain


def inspect_binary(path, mode='symbols', tool=None):
    """Run an installed symbol/disassembly tool against one executable file.

    mode chooses an nm-compatible symbol reader or objdump-compatible -d output.
    No shell is involved. Return the exact command, executable digest and tool
    output; architecture-specific interpretation remains with the consumer.
    """
    binary = Path(path).resolve(strict=True)
    if not binary.is_file():
        raise ValueError('Supply the executable file inside the plugin bundle')
    if mode not in ('symbols', 'disassemble'):
        raise ValueError('mode must be symbols or disassemble')
    choices = ('llvm-nm', 'nm') if mode == 'symbols' else ('llvm-objdump', 'objdump')
    executable = tool or next((shutil.which(name) for name in choices if shutil.which(name)), None)
    if not executable:
        raise ValueError('Install LLVM or platform developer tools, or pass --tool')
    command = [str(executable)] + (['-d'] if mode == 'disassemble' else []) + [str(binary)]
    result = subprocess.run(command, check=True, capture_output=True, text=True)
    return {'binary': str(binary), 'sha256': sha256(binary), 'command': command,
            'dsp_lab': toolchain(), 'stdout': result.stdout, 'stderr': result.stderr}
