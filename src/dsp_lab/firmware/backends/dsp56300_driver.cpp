// Generic DSP56300 command-line wrapper. No device or firmware addresses.
// Build against the optional upstream decoder; see docs/FIRMWARE.md.
#include "dsp56kEmu/disasm.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 3) { std::cerr << "usage: disassemble HEXWORDS START_ADDRESS\n"; return 2; }
    std::ifstream input(argv[1]);
    if (!input) return 2;
    std::vector<uint32_t> words;
    uint32_t word;
    while (input >> std::hex >> word) {
        if (word > 0xffffff) throw std::runtime_error("not a 24-bit word");
        words.push_back(word);
    }
    uint32_t base = std::stoul(argv[2], nullptr, 0);
    dsp56k::Opcodes opcodes;
    dsp56k::Disassembler decoder(opcodes);
    for (size_t i=0; i<words.size();) {
        std::string text;
        uint32_t length = decoder.disassemble(text, words[i], i+1<words.size()?words[i+1]:0, 0, 0, base+i);
        if (length < 1 || length > 2) length=1;
        std::cout << std::hex << std::setfill('0') << std::setw(6) << base+i << "  "
                  << std::setw(6) << words[i] << "  ";
        if (length==2 && i+1<words.size()) std::cout << std::setw(6) << words[i+1];
        else std::cout << "      ";
        std::cout << "  " << text << "\n";
        i += length;
    }
}
