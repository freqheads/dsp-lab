// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_logic.hpp>
#include <dsp_lab/runtime_word_bits.hpp>
#include <cstdio>
int main(){namespace r=dsp_lab::runtime;
 const auto rol=r::rotateLeftOneDsp56300Accumulator24({0xababcdef012345ULL,0x8880ff});
 const auto inv=r::notDsp56300Accumulator24({0xababcdef012345ULL,0x8880ff});
 const auto bit=r::changeDsp56300Word24Bit({0x200,0x8880fe},9);
 if(!rol||!inv||!bit)return 1;
 std::printf("%llx %x\n%llx %x\n%x %x\n",(unsigned long long)rol->accumulator,rol->status,(unsigned long long)inv->accumulator,inv->status,bit->word,bit->status);
}
