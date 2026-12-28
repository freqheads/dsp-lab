"""Bounded source-override suite/package recipe; no CPU or published-pin claim."""
from pathlib import Path
import hashlib,json,os,resource,shutil,subprocess,sys,tarfile,time,zipfile
ROOT=Path('/private/tmp/voxshift-opt40-shared-checks')
REPO=Path('/private/tmp/voxshift-opt40-mirror')
OUT=ROOT/'records'
PYTHON=Path('/private/tmp/voxshift-interleave30-published-env/bin/python')
CXX=Path('/private/tmp/dsp-lab-magnitude25-tools/c++')
CMAKE=Path('/private/tmp/voxshift-host38/git-consumer-env/bin/cmake')
CTEST=CMAKE.with_name('ctest')
HEADER=REPO/'src/dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp'
EXPECTED='b05caa88442bffabd571405804fc2e4ecbec1a0a97fcc7c456a4ca75faa2e2a7'
resource.setrlimit(resource.RLIMIT_CORE,(0,resource.getrlimit(resource.RLIMIT_CORE)[1]))
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
assert sha(HEADER)==EXPECTED
ENV=dict(os.environ,PYTHONPATH=str(REPO/'src'),PYTHONDONTWRITEBYTECODE='1',PIP_NO_INDEX='1',PIP_CACHE_DIR=str(ROOT/'pip-cache'),TMPDIR=str(ROOT/'tmp'),CXX=str(CXX),CXXFLAGS='',CMAKE=str(CMAKE),PATH=str(CMAKE.parent)+os.pathsep+str(CXX.parent)+os.pathsep+os.environ['PATH'])
CLEAN=dict(ENV);CLEAN.pop('PYTHONPATH',None)
record=dict(schema='dsp-lab-opt40-development-qualification-v1',status='running',started_unix=time.time(),recipe_sha256=sha(__file__),steps=[],header_sha256=EXPECTED,declared_import_policy='Approved read-only dependency interpreter; PYTHONPATH selects isolated dirty source. No published candidate Git installation is claimed.',source_root=str(REPO),source_base='3ef60db5648d3bdf6fcd728e77b0e7751f8469e3',environment_overrides={k:ENV[k] for k in ['PYTHONPATH','PYTHONDONTWRITEBYTECODE','PIP_NO_INDEX','PIP_CACHE_DIR','TMPDIR','CXX','CXXFLAGS','CMAKE']},core_dump_soft_limit=0,preexisting_generated={name:(REPO/name).exists() for name in ['build','dist','src/freqheads_dsp_lab.egg-info']})
def save(): (OUT/'result.json').write_text(json.dumps(record,indent=2)+'\n')
def run(name,argv,cwd=REPO,env=ENV,timeout=1200):
    step=dict(name=name,argv=list(map(str,argv)),cwd=str(cwd),started_unix=time.time());record['steps'].append(step);save();print(json.dumps({'stage':name}),flush=True)
    try:
        with (OUT/(name+'.log')).open('wb') as log:
            p=subprocess.run(step['argv'],cwd=cwd,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=timeout)
        step['returncode']=p.returncode
    except BaseException as error:
        step.update(returncode=None,error=repr(error));raise
    finally:
        step.update(ended_unix=time.time(),log_sha256=sha(OUT/(name+'.log')));save()
    if p.returncode:raise RuntimeError(name+' failed; exact output retained')
    return (OUT/(name+'.log')).read_text(errors='replace')
try:
    run('development-source-provenance',[PYTHON,'-B','-c',
        'import importlib.metadata as m,json,sys,dsp_lab;from dsp_lab.cpp import get_include;from dsp_lab.provenance import toolchain;print(json.dumps({"python":sys.executable,"module":dsp_lab.__file__,"include":str(get_include()),"distribution_metadata":toolchain(),"dependency_versions":{n:m.version(n) for n in ["numpy","scipy","Pillow","mido","build","setuptools","wheel"]}},indent=2))'])
    provenance=json.loads((OUT/'development-source-provenance.log').read_text())
    assert Path(provenance['module']).resolve()==REPO/'src/dsp_lab/__init__.py'
    assert Path(provenance['include']).resolve()==REPO/'src/dsp_lab/include'
    record['development_source_provenance']=provenance;save()
    run('full-unittest',[PYTHON,'-B','-m','unittest','discover','-s','tests','-v'])
    run('api-drift',[PYTHON,'-B','tools/build_api_docs.py','--output','docs','--check'])
    run('distribution-build',[PYTHON,'-B','-m','build','--no-isolation','--outdir',ROOT/'dist'])
    wheel,=(ROOT/'dist').glob('*.whl');sdist,=(ROOT/'dist').glob('*.tar.gz')
    source_headers={str(p.relative_to(REPO/'src/dsp_lab/include')):sha(p) for p in sorted((REPO/'src/dsp_lab/include').rglob('*.hpp'))}
    with zipfile.ZipFile(wheel) as archive:
        for name,expected in source_headers.items():assert hashlib.sha256(archive.read('dsp_lab/include/'+name)).hexdigest()==expected
        assert archive.read('dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp')==HEADER.read_bytes()
    with tarfile.open(sdist) as archive:
        members=archive.getnames();prefix=members[0].split('/')[0]
        for name,expected in source_headers.items():assert hashlib.sha256(archive.extractfile(prefix+'/src/dsp_lab/include/'+name).read()).hexdigest()==expected
        assert prefix+'/docs/RUNTIME_DSP.md' in members
        assert prefix+'/tests/cpp/runtime_paired_real_fft_test.cpp' in members
    record['archives']=dict(wheel=dict(path=str(wheel),bytes=wheel.stat().st_size,sha256=sha(wheel)),sdist=dict(path=str(sdist),bytes=sdist.stat().st_size,sha256=sha(sdist)),packaged_header_count=len(source_headers),all_packaged_headers_exact=source_headers);save()
    run('wheel-target-install',[PYTHON,'-B','-m','pip','install','--no-index','--no-deps','--no-compile','--ignore-installed','--target',ROOT/'wheel-site',wheel],cwd=ROOT,env=CLEAN)
    locations=run('wheel-only-import',[PYTHON,'-I','-B','-c',
        'import sys;sys.path.insert(0,'+repr(str(ROOT/'wheel-site'))+');import json,dsp_lab;from dsp_lab.cpp import get_include,cmake_dir;print(json.dumps({"module":dsp_lab.__file__,"include":str(get_include()),"cmake":str(cmake_dir())}))'],cwd=ROOT,env=CLEAN)
    installed=json.loads(locations);assert Path(installed['module']).is_relative_to(ROOT/'wheel-site')
    assert sha(Path(installed['include'])/'dsp_lab/runtime_paired_real_fft.hpp')==EXPECTED
    record['wheel_only_import']=installed;save()
    consumer=ROOT/'wheel-consumer';consumer.mkdir()
    shutil.copyfile(REPO/'examples/cpp_paired_real_fft.cpp',consumer/'example.cpp')
    shutil.copyfile(REPO/'tests/cpp/runtime_paired_real_fft_test.cpp',consumer/'contract.cpp')
    (consumer/'CMakeLists.txt').write_text("""cmake_minimum_required(VERSION 3.16)
project(MirrorWheelConsumer LANGUAGES CXX)
find_package(DSPLab CONFIG REQUIRED)
enable_testing()
add_executable(pair-example example.cpp)
target_link_libraries(pair-example PRIVATE DSPLab::runtime)
add_test(NAME pair-example COMMAND pair-example)
foreach(mode IN ITEMS off fast)
  add_executable(pair-${mode} contract.cpp)
  target_link_libraries(pair-${mode} PRIVATE DSPLab::runtime)
  target_compile_options(pair-${mode} PRIVATE -O2 -fno-fast-math -ffp-contract=${mode})
  add_test(NAME pair-${mode} COMMAND pair-${mode})
endforeach()
""")
    run('wheel-cmake-configure',[CMAKE,'-S',consumer,'-B',ROOT/'cmake-wheel','-DDSPLab_DIR='+installed['cmake'],'-DCMAKE_CXX_COMPILER='+str(CXX),'-DCMAKE_EXPORT_COMPILE_COMMANDS=ON'],cwd=ROOT,env=CLEAN)
    run('wheel-cmake-build',[CMAKE,'--build',ROOT/'cmake-wheel','--parallel','2'],cwd=ROOT,env=CLEAN)
    run('wheel-cmake-tests',[CTEST,'--test-dir',ROOT/'cmake-wheel','--output-on-failure'],cwd=ROOT,env=CLEAN)
    shutil.copyfile(ROOT/'cmake-wheel/compile_commands.json',OUT/'wheel-compile-commands.json')
    record['wheel_cmake_binary_hashes']={name:sha(ROOT/'cmake-wheel'/name) for name in ['pair-example','pair-off','pair-fast']};save()
    run('source-cmake-configure',[CMAKE,'-S',REPO,'-B',ROOT/'cmake-source','-DDSP_LAB_BUILD_TESTS=ON','-DDSP_LAB_BUILD_EXAMPLES=ON','-DCMAKE_CXX_COMPILER='+str(CXX),'-DCMAKE_EXPORT_COMPILE_COMMANDS=ON'],cwd=ROOT,env=CLEAN)
    run('source-cmake-build',[CMAKE,'--build',ROOT/'cmake-source','--parallel','2','--target','dsp-lab-paired-real-fft-off-test','dsp-lab-paired-real-fft-fast-test','dsp-lab-paired-real-fft-example'],cwd=ROOT,env=CLEAN)
    run('source-cmake-tests',[CTEST,'--test-dir',ROOT/'cmake-source','--output-on-failure','-R','^dsp-lab-paired-real-fft-(off|fast)$'],cwd=ROOT,env=CLEAN)
    run('source-cmake-example',[ROOT/'cmake-source/dsp-lab-paired-real-fft-example'],cwd=ROOT,env=CLEAN)
    run('source-cmake-install',[CMAKE,'--install',ROOT/'cmake-source','--prefix',ROOT/'cmake-install'],cwd=ROOT,env=CLEAN)
    assert sha(ROOT/'cmake-install/include/dsp_lab/runtime_paired_real_fft.hpp')==EXPECTED
    assert sha(HEADER)==EXPECTED
    record.update(status='shared_suite_api_packages_and_affected_cmake_passed',cpu_timing_claim=False,arm_runtime_claim=False,published_candidate_install_claim=False)
except BaseException as error:
    record.update(status='failure_retained',error=repr(error));raise
finally:
    record.update(ended_unix=time.time(),header_unchanged=sha(HEADER)==EXPECTED);save()
