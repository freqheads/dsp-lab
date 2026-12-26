"""Offline source/package API qualification for the Host38 shared change."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess
import tarfile
import time
import zipfile

ROOT = Path('/private/tmp/voxshift-host38')
REPO = ROOT / 'dsp-lab'
OUT = ROOT / 'validation'
PYTHON = Path('/Users/cnolet/Documents/ChatGPT/VoxShift Plugin/.venv/bin/python')
CXX = '/private/tmp/dsp-lab-magnitude25-tools/c++'
OUT.mkdir(exist_ok=True)
record = dict(schema='dsp-lab-host38-package-check-v1', started_unix=time.time(),
              recipe_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(), steps=[])


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def run(name, argv, cwd=REPO, env=None):
    step = dict(name=name, argv=list(map(str,argv)), cwd=str(cwd), started_unix=time.time())
    with (OUT / (name + '.log')).open('w') as log:
        result = subprocess.run(step['argv'],cwd=cwd,env=env,stdout=log,stderr=subprocess.STDOUT)
    step.update(returncode=result.returncode, ended_unix=time.time(), log_sha256=sha(OUT / (name + '.log')))
    record['steps'].append(step)
    (OUT / 'package-check.json').write_text(json.dumps(record,indent=2)+'\n')
    if result.returncode:
        raise RuntimeError(name + ' failed; retained log')


try:
    environment = dict(os.environ, PYTHONPATH=str(REPO / 'src'), PIP_NO_INDEX='1', PYTHONDONTWRITEBYTECODE='1')
    run('api-check',[PYTHON,'tools/build_api_docs.py','--output','docs','--check'],env=environment)
    run('package-build',[PYTHON,'-m','build','--no-isolation','--outdir',ROOT/'package'],env=environment)
    wheel, = (ROOT/'package').glob('*.whl')
    sdist, = (ROOT/'package').glob('*.tar.gz')
    header = REPO/'src/dsp_lab/include/dsp_lab/runtime_thread_observation.hpp'
    profile = REPO/'src/dsp_lab/include/dsp_lab/runtime_profile.hpp'
    with zipfile.ZipFile(wheel) as archive:
        names = archive.namelist()
        assert archive.read('dsp_lab/include/dsp_lab/runtime_thread_observation.hpp') == header.read_bytes()
        assert archive.read('dsp_lab/include/dsp_lab/runtime_profile.hpp') == profile.read_bytes()
        headers = sorted(x for x in names if x.startswith('dsp_lab/include/dsp_lab/') and x.endswith('.hpp'))
    with tarfile.open(sdist) as archive:
        names = archive.getnames()
        assert any(x.endswith('/docs/api/thread-observation.md') for x in names)
        assert any(x.endswith('/examples/cpp_thread_observation.cpp') for x in names)
        assert any(x.endswith('/tests/cpp/runtime_thread_observation_test.cpp') for x in names)
    record['archives'] = dict(wheel_sha256=sha(wheel),sdist_sha256=sha(sdist),packaged_headers=headers,
                              observation_header_sha256=sha(header),profile_header_sha256=sha(profile))
    run('fresh-venv',[PYTHON,'-m','venv',ROOT/'wheel-env'],cwd=ROOT)
    clean = dict(os.environ,PIP_NO_INDEX='1',PYTHONDONTWRITEBYTECODE='1');clean.pop('PYTHONPATH',None)
    installed_python = ROOT/'wheel-env/bin/python'
    run('install-wheel',[installed_python,'-m','pip','install','--no-index','--no-deps',wheel],cwd=ROOT,env=clean)
    locations = subprocess.run([str(installed_python),'-I','-c',
        'from dsp_lab.cpp import get_include,cmake_dir;import json;print(json.dumps({"include":str(get_include()),"cmake":str(cmake_dir())}))'],
        cwd=ROOT,env=clean,text=True,capture_output=True,check=True)
    installed = json.loads(locations.stdout)
    assert sha(Path(installed['include'])/'dsp_lab/runtime_thread_observation.hpp') == sha(header)
    assert sha(Path(installed['include'])/'dsp_lab/runtime_profile.hpp') == sha(profile)
    record['installed'] = installed
    consumer = ROOT/'wheel-consumer';consumer.mkdir()
    (consumer/'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.16)
project(ThreadObservationWheel LANGUAGES CXX)
find_package(DSPLab CONFIG REQUIRED)
find_package(Threads REQUIRED)
add_executable(observe "'''+str(REPO/'examples/cpp_thread_observation.cpp')+'''")
target_link_libraries(observe PRIVATE DSPLab::runtime Threads::Threads)
''')
    run('wheel-consumer-configure',['cmake','-S',consumer,'-B',ROOT/'cmake-wheel',
        '-DDSPLab_DIR='+installed['cmake'],'-DCMAKE_CXX_COMPILER='+CXX],cwd=ROOT,env=clean)
    run('wheel-consumer-build',['cmake','--build',ROOT/'cmake-wheel','--parallel','2'],cwd=ROOT,env=clean)
    run('wheel-consumer-run',[ROOT/'cmake-wheel/observe'],cwd=ROOT,env=clean)
    assert json.loads((OUT/'wheel-consumer-run.log').read_text())['schema']=='dsp-lab-thread-observation-example-v1'
    run('source-cmake-configure',['cmake','-S',REPO,'-B',ROOT/'cmake-source','-DDSP_LAB_BUILD_TESTS=ON',
        '-DDSP_LAB_BUILD_EXAMPLES=ON','-DCMAKE_CXX_COMPILER='+CXX],cwd=ROOT,env=clean)
    run('source-cmake-build',['cmake','--build',ROOT/'cmake-source','--parallel','2','--target',
        'dsp-lab-thread-observation-test','dsp-lab-runtime-profile-test','dsp-lab-thread-observation-example'],cwd=ROOT,env=clean)
    run('source-cmake-ctest',['ctest','--test-dir',ROOT/'cmake-source','--output-on-failure',
        '-R','^dsp-lab-(thread-observation|runtime-profile)$'],cwd=ROOT,env=clean)
    run('source-cmake-install',['cmake','--install',ROOT/'cmake-source','--prefix',ROOT/'cmake-install'],cwd=ROOT,env=clean)
    assert sha(ROOT/'cmake-install/include/dsp_lab/runtime_thread_observation.hpp') == sha(header)
    record['passed'] = True
finally:
    record['ended_unix'] = time.time()
    (OUT/'package-check.json').write_text(json.dumps(record,indent=2)+'\n')
