#!/usr/bin/env python3
"""Synthetic ROL/NOT/BCHG original-model witness; no firmware or plugin input."""
import argparse,json,subprocess,sys
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
p=argparse.ArgumentParser()
for name in ['original-source','original-build','source-epoch','output']:
    p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--ubsan',action='store_true')
a=p.parse_args();assert not a.output.exists()
root=Path(__file__).resolve().parents[1]
frozen=json.loads(a.source_epoch.read_text())['source_sha256']
assert all(sha256(root/name)==digest for name,digest in frozen.items())
cpu=a.original_source/'source/cpu/dsp56300/source'
backend=json.loads((a.original_build/'provenance.json').read_text())
assert backend['source_stable'] and backend['mode_probe']['stdout'].endswith('PASS g_useJIT=false FORCE_INTERPRETER DSP56300_DEBUGGER=1 innerDO_retired=5 onExec=5\n')
assert all(sha256(cpu/name)==digest for name,digest in backend['source_sha256'].items())
assert all(sha256(a.original_build/name)==digest for name,digest in backend['libraries_sha256'].items())
report={'scope':'Synthetic bare ROL1/NOT A/B and BCHG#0..23,A1/B1; exact raw56/fullSR/peer/context/raw16/independentSP_SC/PC/clock. Original model only; no firmware/parallel-transfer/vendor/hardware claim.','source_sha256':frozen,'source_epoch_sha256':sha256(a.source_epoch),'backend_provenance_sha256':sha256(a.original_build/'provenance.json'),'ubsan':a.ubsan,'runs':[]}
work=None
try:
    with audio_workspace() as work:
        report['owned_workspace']=str(work)
        target=work/'synthetic-reference'
        flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-DDSP56K_FORCE_INTERPRETER','-DDSP56300_DEBUGGER=1','-DASMJIT_STATIC','-I',str(root/'src/dsp_lab/include'),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src')]
        flags+=['-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer'] if a.ubsan else ['-O2']
        commands=[('build',['c++',*flags,root/'tests/cpp/dsp56300_seed_bit_ops_reference.cpp',*[a.original_build/name for name in backend['libraries_sha256']],'-lpthread','-o',target]),('check',[target])]
        for name,cmd in commands:
            result=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=600)
            report['runs'].append({'name':name,'command':list(map(str,cmd)),'exit':result.returncode,'stdout':result.stdout,'stderr':result.stderr});write_json(a.output,report)
            print(name,result.returncode,result.stdout[-3000:],result.stderr[-3000:],flush=True)
            assert not result.returncode and not result.stderr
            if name=='check':
                lines=result.stdout.splitlines()
                assert result.stdout.count('MMU based DSP memory setup successful')==1 and 'fallback' not in result.stdout.lower()
                assert sum(line.startswith('OPCODE ') for line in lines)==52
                assert sum(line.startswith('PASS synthetic_seed_bit_ops ') for line in lines)==1
                assert 'ROL=98304 NOT=98304 BCHG=98304 ' in result.stdout
                assert all(line.startswith(('MemoryBuffer@','Jit@','OPCODE ','PASS synthetic_seed_bit_ops ')) for line in lines)
        report['source_stable']=all(sha256(root/name)==digest for name,digest in frozen.items())
        report['original_stable']=all(sha256(cpu/name)==digest for name,digest in backend['source_sha256'].items()) and all(sha256(a.original_build/name)==digest for name,digest in backend['libraries_sha256'].items())
        assert report['source_stable'] and report['original_stable'];report['passed']=True
finally:
    report['owned_workspace_removed']=work is None or not work.exists();write_json(a.output,report)
