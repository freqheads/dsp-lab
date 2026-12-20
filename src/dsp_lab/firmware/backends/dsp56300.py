"""Optional DSP56300 listing adapter; no device addresses or firmware formats."""
from pathlib import Path
import re
import subprocess
import tempfile
from .base import Architecture, Instruction

# The packaged C++ driver prints address, two word columns, then instruction text.
_LINE = re.compile(r'^([0-9a-fA-F]+)  ([0-9a-fA-F]{6})  ([0-9a-fA-F]{6}| {6})  (.*)$')


def driver_source() -> Path:
    """Return the packaged C++ wrapper source to build with the upstream disassembler."""
    return Path(__file__).with_name('dsp56300_driver.cpp')


class Dsp56300Backend:
    """Run a compiled DSP56300 driver once, with temporary word input and explicit base.

    Build the packaged driver against the optional upstream DSP56300 library.
    The backend does not identify models, reconstruct containers or infer code
    entry points. Those decisions belong to a device adapter.
    """
    architecture = Architecture('dsp56300', 24, 1)

    def __init__(self, *, executable, timeout=30):
        self.executable = str(Path(executable).resolve(strict=True))
        if timeout <= 0:
            raise ValueError('timeout must be positive')
        self.timeout = timeout

    def disassemble(self, words, *, base_address):
        if not 0 <= base_address <= 0xffffff:
            raise ValueError('DSP56300 base address must fit 24 bits')
        with tempfile.TemporaryDirectory(prefix='dsp-lab-disassembly-') as directory:
            path = Path(directory) / 'input.words'
            path.write_text(''.join(f'{word:06x}\n' for word in words))
            result = subprocess.run([self.executable, str(path), str(base_address)],
                                    text=True, capture_output=True, check=True, timeout=self.timeout)
        for line in result.stdout.splitlines():
            match = _LINE.fullmatch(line)
            if not match:
                raise ValueError('Malformed DSP56300 driver listing')
            address, first, second, text = match.groups()
            payload = (int(first, 16),) + ((int(second, 16),) if second.strip() else ())
            yield Instruction(int(address, 16), payload, text)
