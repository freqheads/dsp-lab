"""The optional C++ API is tested with synthetic widths and storage formats."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import get_include, cmake_dir


@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')), 'Optional C++17 compiler unavailable')
class CppApi(unittest.TestCase):
    def test_floor_shift_contracts(self):
        source = Path(__file__).parent / 'cpp/words_test.cpp'
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / 'words-test'
            compiled = subprocess.run(
                [os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall',
                 '-Wextra', '-Werror', '-pedantic',
                 *shlex.split(os.environ.get('CXXFLAGS', '')),
                 '-I' + str(get_include()), str(source), '-o', str(binary)],
                capture_output=True, text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn('portable floor-shift contracts passed', result.stdout)
            self.assertIn('negative_control=detected', result.stdout)

    def test_fixed_width_signs_padding_and_read_bounds(self):
        code=r'''
#include <dsp_lab/words.hpp>
#include <cstdint>
#include <iostream>
int main(){
  for(unsigned bits=1;bits<=64;++bits){
    const auto sign=std::uint64_t{1}<<(bits-1);
    const auto minimum=-1-static_cast<std::int64_t>(sign-1);
    if(dsp_lab::sign_extend(sign,bits)!=minimum)return 1;
    if(dsp_lab::sign_extend(sign-1,bits)!=static_cast<std::int64_t>(sign-1))return 2;
  }
  const std::uint8_t data[]{0x00,0x08,0x00,0x00};
  const dsp_lab::WordFormat format{4,20,dsp_lab::ByteOrder::big};
  if(dsp_lab::read_signed_word(data,sizeof(data),0,format)!=-524288)return 3;
  bool failed=false;try{dsp_lab::read_unsigned_word(data,sizeof(data),1,format);}catch(const std::out_of_range&){failed=true;}
  if(!failed)return 4;
  const std::uint8_t padded[]{0xff,0xff};
  failed=false;try{dsp_lab::read_unsigned_word(padded,2,0,{2,12,dsp_lab::ByteOrder::big});}catch(const std::invalid_argument&){failed=true;}
  if(!failed)return 5;
  std::cout<<"portable C++ word API passed\n";
}
'''
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);source=root/'test.cpp';binary=root/'test'
            source.write_text(code)
            subprocess.run([os.environ.get('CXX','c++'),'-std=c++17',*shlex.split(os.environ.get('CXXFLAGS','')),
                            '-I'+str(get_include()),str(source),'-o',str(binary)],check=True,capture_output=True,text=True)
            result=subprocess.run([str(binary)],check=True,capture_output=True,text=True)
            self.assertIn('passed',result.stdout)
        self.assertTrue((cmake_dir()/'DSPLabConfig.cmake').is_file())


if __name__=='__main__': unittest.main()
