"""Register a fictional 16-bit decoder without modifying DSP Lab.

This intentionally tiny instruction set demonstrates the interface, not any
commercial processor. Replace the decoder body with a real architecture library.
"""
from dsp_lab.firmware import Architecture, Instruction, BackendRegistry, disassemble


class Example16Backend:
    architecture = Architecture('example16', word_bits=16, address_step=2)

    def disassemble(self, words, *, base_address):
        offset = 0
        while offset < len(words):
            address = base_address + offset*self.architecture.address_step
            if words[offset] == 0:
                yield Instruction(address, (0,), 'nop')
                offset += 1
            elif words[offset] == 1 and offset+1 < len(words):
                operand = words[offset+1]
                yield Instruction(address, (1, operand), f'literal {operand}')
                offset += 2
            else:
                yield Instruction(address, (words[offset],), f'.word 0x{words[offset]:04x}')
                offset += 1


def main():
    registry = BackendRegistry()
    registry.register('example16', Example16Backend)
    for row in disassemble([0,1,42,0], registry.create('example16'), base_address=0x100):
        print(f'{row.address:04x}: {row.text}')


if __name__ == '__main__': main()
