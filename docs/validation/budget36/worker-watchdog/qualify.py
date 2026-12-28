"""Bounded worker test pacing controls and explicitly authorized checks only."""
from pathlib import Path
import difflib
import hashlib
import json
import os
import subprocess
import sys

sys.dont_write_bytecode=True
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace,run_case

ROOT=Path('/private/tmp/voxshift-budget36/worker-watchdog36')
SOURCE=Path('/private/tmp/voxshift-budget36/dsp-lab')
CXX=Path('/private/tmp/dsp-lab-magnitude25-tools/c++')
CMAKE_BIN=Path('/private/tmp/fatstack-memory-tools-venv/lib/python3.13/site-packages/cmake/data/bin')
CPP=SOURCE/'tests/cpp/rt_bounded_worker_test.cpp'

def ident(path):return {'path':str(path),'sha256':sha256(path)}
def headers():return {p.name:sha256(p)for p in sorted((SOURCE/'src/dsp_lab/include/dsp_lab').glob('*.hpp'))}
def environment():
    result=dict(os.environ,PYTHONDONTWRITEBYTECODE='1',PYTHONNOUSERSITE='1',PIP_NO_INDEX='1',CXX=str(CXX),CXXFLAGS='',PYTHONPATH=str(SOURCE/'src'))
    result['PATH']=os.pathsep.join((str(CMAKE_BIN),str(CXX.parent),str(Path(sys.executable).parent),'/opt/homebrew/bin',result.get('PATH','')))
    result.pop('PYTHONHOME',None)
    return result

def checkpoint():
    assert not (ROOT/'checkpoint.json').exists()
    original=(ROOT/'rt_bounded_worker_test.original.cpp').read_text();fixed=CPP.read_text()
    assert original.count('std::this_thread::sleep_for(1ms);')==1
    control=original.replace('std::this_thread::sleep_for(1ms);','std::this_thread::sleep_for(3ms);')
    (ROOT/'rt_bounded_worker_test.old3ms.cpp').write_text(control)
    (ROOT/'test-pacing-fix.diff').write_text(''.join(difflib.unified_diff(original.splitlines(True),fixed.splitlines(True),fromfile='9010/tests/cpp/rt_bounded_worker_test.cpp',tofile='fixed/tests/cpp/rt_bounded_worker_test.cpp')))
    subject_headers=headers();env=environment();record={'schema':'dsp-lab-worker-watchdog-pacing-checkpoint-v1','status':'running',
        'scope':'Test-only pacing correction: unchanged5second watchdog/2048 payloads/FIFO/checksums/counters/zero-output-drop assertions. No runtime/header/quality/admission changes. No throughput or sole hosted-CI-cause claim.',
        'driver':ident(Path(__file__)),'original':ident(ROOT/'rt_bounded_worker_test.original.cpp'),'controlled_old3ms':ident(ROOT/'rt_bounded_worker_test.old3ms.cpp'),
        'fixed_test':ident(CPP),'source_patch':ident(ROOT/'test-pacing-fix.diff'),'runtime_headers_before':subject_headers,
        'environment':{key:env[key]for key in('CXX','CXXFLAGS','PYTHONPATH','PATH')},'stages':[]}
    def save():write_json(ROOT/'checkpoint.json',record)
    def run(name,args,*,expected=0,timeout=120):
        args=list(map(str,args));row={'name':name,'requested_argv':args,'expected_exit':expected};record['stages'].append(row);save()
        result=run_case(args,env=env,capture_output=True,text=True,timeout=timeout)
        path=ROOT/(name+'.log');path.write_text(result.stdout+'\nSTDERR:\n'+result.stderr)
        row.update(actual_completed_argv=list(result.args),returncode=result.returncode,log=ident(path),stdout=result.stdout,stderr=result.stderr);save()
        assert result.returncode==expected,(name,result.returncode,result.stderr)
        print(name+' expected_exit='+str(expected)+' actual_exit='+str(result.returncode),flush=True);return result
    scratch=None
    try:
        with audio_workspace()as scratch:
            record['owned_workspace']=str(scratch);save()
            common=[str(CXX),'-std=c++17','-O2','-pthread','-Wall','-Wextra','-Werror','-pedantic',
                    '-I'+str(SOURCE/'src/dsp_lab/include'),'-I'+str(SOURCE/'tests/cpp')]
            for name,path,expected in [('old3ms',ROOT/'rt_bounded_worker_test.old3ms.cpp',-6),('fixed3ms',CPP,0)]:
                binary=scratch/name
                run('compile-'+name,[*common,path,'-o',binary])
                record[name+'_binary_sha256']=sha256(binary);save()
                result=run('run-'+name,[binary],expected=expected,timeout=30)
                if name=='old3ms':assert result.stderr.strip()=='ordered transfer watchdog'
                else:assert result.stdout=='bounded worker contracts passed; callback allocations/deletions 0/0\n'
            run('focused-three-unittests',[sys.executable,'-B','-m','unittest','discover','-s',SOURCE/'tests','-p','test_rt_bounded_worker.py','-v'],timeout=300)
            build=scratch/'cmake'
            run('cmake-configure',[CMAKE_BIN/'cmake','-S',SOURCE,'-B',build,'-G','Unix Makefiles','-DDSP_LAB_BUILD_TESTS=ON','-DCMAKE_BUILD_TYPE=Release','-DCMAKE_CXX_COMPILER='+str(CXX)],timeout=300)
            run('cmake-build-worker-only',[CMAKE_BIN/'cmake','--build',build,'--parallel','2','--target','dsp-lab-bounded-worker-test'],timeout=300)
            run('ctest-worker-only',[CMAKE_BIN/'ctest','--test-dir',build,'-R','^dsp-lab-bounded-worker$','--output-on-failure','-V'],timeout=120)
        assert headers()==subject_headers
        record.update(status='passed_old3ms_expected_abort_fixed3ms_focused3_and_worker_cmake',runtime_headers_unchanged=True)
    except BaseException as error:record.update(status='failed_retained_no_extra_retry',error=repr(error));raise
    finally:
        record.update(owned_workspace_removed=scratch is not None and not scratch.exists(),cleanup='Control binaries and CMake objects/cache were removed by DSP Lab workspaces; original/control/fixed source identities, patch, actual argv and first outcomes retained.')
        save()

def full():
    prior=json.loads((ROOT/'checkpoint.json').read_text());assert prior['status']=='passed_old3ms_expected_abort_fixed3ms_focused3_and_worker_cmake'
    assert ident(CPP)==prior['fixed_test']and headers()==prior['runtime_headers_before']
    path=ROOT/'full-suite.json';assert not path.exists()
    env=environment();args=[sys.executable,'-B','-m','unittest','discover','-s',str(SOURCE/'tests'),'-v']
    record={'schema':'dsp-lab-worker-watchdog-full-suite-v1','status':'running','checkpoint':ident(ROOT/'checkpoint.json'),'fixed_test':ident(CPP),
        'requested_argv':args,'environment':{key:env[key]for key in('CXX','CXXFLAGS','PYTHONPATH','PATH')},
        'scope':'One authorized complete shared suite after test-only pacing fix; no runtime code changes, plugin/device work or CPU measurement.'}
    write_json(path,record)
    try:
        result=run_case(args,env=env,capture_output=True,text=True,timeout=1800)
        log=ROOT/'full-suite.log';log.write_text(result.stdout+'\nSTDERR:\n'+result.stderr)
        record.update(actual_completed_argv=list(result.args),returncode=result.returncode,log=ident(log),stdout_tail=result.stdout[-6000:],stderr_tail=result.stderr[-6000:])
        assert result.returncode==0,result.stderr[-6000:]
        assert ident(CPP)==prior['fixed_test']and headers()==prior['runtime_headers_before']
        record.update(status='passed_full_shared_suite_test_only_fix',fixed_source_and_runtime_headers_unchanged=True)
    except BaseException as error:record.update(status='failed_retained_no_extra_retry',error=repr(error));raise
    finally:write_json(path,record)
    print(record['status'])

if __name__=='__main__':
    if sys.argv[1:]==['checkpoint']:checkpoint()
    elif sys.argv[1:]==['full']:full()
    else:raise SystemExit('checkpoint | full')
