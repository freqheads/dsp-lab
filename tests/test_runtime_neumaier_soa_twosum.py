"""Additive SoA/TwoSum source, strict state/query and old-policy preservation.

All new-policy comparisons are exact. Retain any query/materialization mismatch
as a failure; changing the getter or flushing before the query is not a repair.
"""
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import compare_programs, get_include, include_flags

ROOT=Path(__file__).resolve().parents[1]
OLD_SHA='f2bed3c34ced811598ab2f2dbda5890ab4b165415280c75ff3a42838efb3fdd5'
V29_SHA='2441ee734764c91404fcaf3100ee61dd1a41e434864dd92a015908914ded48b8'


def interleave29_header(text):
    """Reverse only marked replay-order additions to the exact published29 source."""
    pattern=re.compile(r'^[ \t]*// INTERLEAVE30_BEGIN (\w+)\n.*?'
                       r'^[ \t]*// INTERLEAVE30_END \1\n',re.MULTILINE|re.DOTALL)
    names=[match.group(1) for match in pattern.finditer(text)]
    if names!=['backend','enum','policy_guard','traits','kernel',
               'startup_remove','startup_add','steady']:
        raise AssertionError('Unexpected replay-order source boundaries: '+repr(names))
    old_backend='enum class RollingYinBackend { scalar, neon4, neon4TwoSum, neon4SoA, neon4SoATwoSum };\n'
    text=pattern.sub(lambda match:old_backend if match.group(1)=='backend' else '',text)
    additional='Backend == RollingYinBackend::neon4SoATwoSum || Backend == RollingYinBackend::neon4SoATwoSumInterleaved4'
    if text.count(additional)!=6:
        raise AssertionError('Unexpected appended backend dispatch count')
    text=text.replace(additional,'Backend == RollingYinBackend::neon4SoATwoSum')
    storage=('Backend == RollingYinBackend::neon4SoATwoSum ||\n'
             '                                               Backend == RollingYinBackend::neon4SoATwoSumInterleaved4;')
    if text.count(storage)!=1:
        raise AssertionError('Unexpected appended backend storage dispatch count')
    text=text.replace(storage,'Backend == RollingYinBackend::neon4SoATwoSum;')
    if hashlib.sha256(text.encode()).hexdigest()!=V29_SHA:
        raise AssertionError('Published29 original bodies/defaults/layout/source changed')
    return text
# Reverse only the explicit additive compile-time wiring, retaining old bodies.
PROJECTION=(
    ('// The appended composition uses separate storage and the existing TwoSum pair.\n'
     'enum class RollingYinBackend { scalar, neon4, neon4TwoSum, neon4SoA, neon4SoATwoSum };',
     'enum class RollingYinBackend { scalar, neon4, neon4TwoSum, neon4SoA };',1),
    ('                  Backend == RollingYinBackend::neon4TwoSum || Backend == RollingYinBackend::neon4SoA ||\n'
     '                  Backend == RollingYinBackend::neon4SoATwoSum,',
     '                  Backend == RollingYinBackend::neon4TwoSum || Backend == RollingYinBackend::neon4SoA,',1),
    ('    static constexpr bool separateLagStorage = Backend == RollingYinBackend::neon4SoA ||\n'
     '                                               Backend == RollingYinBackend::neon4SoATwoSum;',
     '    static constexpr bool separateLagStorage = Backend == RollingYinBackend::neon4SoA;',1),
    ('    // Both SoA requests instantiate this storage. The ordinary two specializations',
     '    // Only neon4SoA instantiates this storage. The ordinary two specializations',1),
    ('        if constexpr (Backend == RollingYinBackend::neon4TwoSum ||\n'
     '                      Backend == RollingYinBackend::neon4SoATwoSum) {',
     '        if constexpr (Backend == RollingYinBackend::neon4TwoSum) {',1),
    ('        if constexpr (Backend == RollingYinBackend::neon4SoATwoSum)\n'
     '            return RollingYinBackend::neon4TwoSum;\n'
     '        else if constexpr (separateLagStorage) return RollingYinBackend::neon4;',
     '        if constexpr (separateLagStorage) return RollingYinBackend::neon4;',1),
    ('                          Backend == RollingYinBackend::neon4TwoSum || Backend == RollingYinBackend::neon4SoA ||\n'
     '                          Backend == RollingYinBackend::neon4SoATwoSum) {',
     '                          Backend == RollingYinBackend::neon4TwoSum || Backend == RollingYinBackend::neon4SoA) {',1),
    ('        if constexpr (Backend == RollingYinBackend::neon4 || Backend == RollingYinBackend::neon4SoA ||\n'
     '                      Backend == RollingYinBackend::neon4SoATwoSum) {',
     '        if constexpr (Backend == RollingYinBackend::neon4 || Backend == RollingYinBackend::neon4SoA) {',2),
)


def original_header():
    text=(get_include()/'dsp_lab/runtime_pitch_neumaier.hpp').read_text()
    text=interleave29_header(text)
    for current,old,count in PROJECTION:
        if text.count(current)!=count:
            raise AssertionError('Unexpected source projection count: '+current)
        text=text.replace(current,old)
    if hashlib.sha256(text.encode()).hexdigest()!=OLD_SHA:
        raise AssertionError('Old header bodies/defaults/layout/source changed')
    return text


class SoATwoSumSource(unittest.TestCase):
    def test_only_declared_additive_wiring_changes_original_header(self):
        original_header()


@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class SoATwoSumContracts(unittest.TestCase):
    def flags(self,policy):
        flags=['-std=c++17','-O2','-fno-fast-math','-Wall','-Wextra','-Werror','-pedantic',
               *shlex.split(os.environ.get('CXXFLAGS',''))]
        return flags+(['-ffp-contract=off'] if policy=='off' else [])

    def test_pending_frontiers_queries_lifecycle_and_allocations(self):
        for policy in ('default','off'):
            with self.subTest(policy=policy),tempfile.TemporaryDirectory() as directory:
                binary=Path(directory)/'contract'
                built=subprocess.run([os.environ.get('CXX','c++'),*self.flags(policy),*include_flags(),
                    str(ROOT/'tests/cpp/runtime_neumaier_soa_twosum_test.cpp'),'-o',str(binary)],
                    capture_output=True,text=True,timeout=120)
                self.assertEqual(built.returncode,0,built.stdout+built.stderr)
                ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=120)
                self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
                record=json.loads(ran.stdout)
                self.assertEqual(record['failures'],0,record)
                self.assertGreater(record['queries'],10000)
                self.assertEqual((record['requested'],record['storage']), (4,1))
                self.assertEqual(record['compiled'],2 if platform.machine().lower() in ('aarch64','arm64') else 0)
                self.assertEqual(record['candidate_bytes'],record['old_soa_bytes'])
                self.assertEqual(record['candidate_alignment'],record['old_soa_alignment'])
                self.assertEqual((record['processing_allocations'],record['processing_frees']),(0,0))

    def test_all_old_policy_complete_observations_default_off(self):
        with tempfile.TemporaryDirectory() as directory:
            frozen=Path(directory);(frozen/'dsp_lab').mkdir()
            (frozen/'dsp_lab/runtime_pitch_neumaier.hpp').write_text(original_header())
            for policy in ('default','off'):
                with self.subTest(policy=policy):
                    report=compare_programs(ROOT/'tests/cpp/runtime_neumaier_old_policies_trace.cpp',
                        [frozen,get_include()],[get_include()],compiler=os.environ.get('CXX','c++'),
                        flags=self.flags(policy),timeout=120)
                    self.assertTrue(report['equal'],report)
                    self.assertGreater(report['variants'][0]['bytes'],100000)
            fault=compare_programs(ROOT/'tests/cpp/runtime_neumaier_old_policies_trace.cpp',
                [frozen,get_include()],[get_include()],compiler=os.environ.get('CXX','c++'),
                flags=self.flags('default'),candidate_flags=[*self.flags('default'),'-DDSP_LAB_TEST_CORRUPT_OLD_TRACE=1'],timeout=120)
            self.assertFalse(fault['equal'])
            self.assertEqual(fault['first_differing_byte'],0)

    def test_runnable_explicit_composition_example(self):
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'example'
            built=subprocess.run([os.environ.get('CXX','c++'),*self.flags('default'),*include_flags(),
                str(ROOT/'examples/cpp_neumaier_soa_twosum.cpp'),'-o',str(binary)],
                capture_output=True,text=True,timeout=90)
            self.assertEqual(built.returncode,0,built.stdout+built.stderr)
            ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            record=json.loads(ran.stdout)
            self.assertEqual(record['requested'],4)
            self.assertEqual((record['storage'],record['lag_update'],record['startup_update']),(1,1,1))
            self.assertEqual(record['first_ready'],record['required_history'])


if __name__=='__main__':unittest.main()
