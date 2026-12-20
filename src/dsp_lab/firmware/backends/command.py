"""One-shot external decoder transport with a documented JSON protocol."""
import json
import subprocess
from .base import Architecture, Instruction


class JsonCommandBackend:
    """Adapt a process that reads one JSON request and writes an instruction list.

    Request keys: schema_version, architecture, word_bits, address_step,
    base_address and words. Response: a JSON list of objects with address, words
    and text. Diagnostics belong on stderr; argv is executed without a shell.
    """
    def __init__(self, *, architecture: Architecture, command, timeout=30):
        if isinstance(command, (str, bytes)) or not command or timeout <= 0:
            raise ValueError('Provide an argv sequence and a positive timeout')
        self.architecture = architecture
        self.command = tuple(str(argument) for argument in command)
        self.timeout = timeout

    def disassemble(self, words, *, base_address):
        request = {'schema_version': 1, 'architecture': self.architecture.name,
                   'word_bits': self.architecture.word_bits,
                   'address_step': self.architecture.address_step,
                   'base_address': base_address, 'words': list(words)}
        result = subprocess.run(self.command, input=json.dumps(request), text=True,
                                capture_output=True, check=True, timeout=self.timeout)
        response = json.loads(result.stdout)
        if not isinstance(response, list):
            raise ValueError('Decoder response must be a JSON instruction list')
        for row in response:
            if not isinstance(row, dict) or set(row) != {'address', 'words', 'text'}:
                raise ValueError('Invalid decoder instruction record')
            yield Instruction(row['address'], tuple(row['words']), row['text'])
