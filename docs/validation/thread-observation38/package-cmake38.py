"""Resume only unrun CMake checks after locating the existing offline tool."""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import time

ROOT = Path('/private/tmp/voxshift-host38')
REPO = ROOT/'dsp-lab'
OUT = ROOT/'validation'
CMAKE = Path('/private/tmp/fatstack-memory-tools-venv/bin/cmake')
CTEST = CMAKE.with_name('ctest')
CXX = '/private/tmp/dsp-lab-magnitude25-tools/c++'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


record = json.loads((OUT/'package-check.json').read_text())
assert [s['returncode'] for s in record['steps']] == [0,0,0,0]
history = OUT/'history'
(history/'missing-cmake-package-check.json').write_text(json.dumps(record,indent=2)+'\n')
record['continuation_recipe_sha256'] = sha(__file__)
record['cmake_version'] = subprocess.check_output([str(CMAKE),'--version'],text=True).strip()
clean = dict(os.environ,PIP_NO_INDEX='1',PYTHONDONTWRITEBYTECODE='1');clean.pop('PYTHONPATH',None)


def run(name, argv):
    step = dict(name=name,argv=list(map(str,argv)),cwd=str(ROOT),started_unix=time.time())
    with (OUT/(name+'.log')).open('w') as log:
        p = subprocess.run(step['argv'],cwd=ROOT,env=clean,stdout=log,stderr=subprocess.STDOUT)
    step.update(returncode=p.returncode,ended_unix=time.time(),log_sha256=sha(OUT/(name+'.log')))
    record['steps'].append(step)
    (OUT/'package-check.json').write_text(json.dumps(record,indent=2)+'\n')
    if p.returncode:
        raise RuntimeError(name+' failed; log retained')


try:
    installed = record['installed']
    run('wheel-consumer-configure',[CMAKE,'-S',ROOT/'wheel-consumer','-B',ROOT/'cmake-wheel',
        '-DDSPLab_DIR='+installed['cmake'],'-DCMAKE_CXX_COMPILER='+CXX])
    run('wheel-consumer-build',[CMAKE,'--build',ROOT/'cmake-wheel','--parallel','2'])
    run('wheel-consumer-run',[ROOT/'cmake-wheel/observe'])
    assert json.loads((OUT/'wheel-consumer-run.log').read_text())['schema']=='dsp-lab-thread-observation-example-v1'
    run('source-cmake-configure',[CMAKE,'-S',REPO,'-B',ROOT/'cmake-source','-DDSP_LAB_BUILD_TESTS=ON',
        '-DDSP_LAB_BUILD_EXAMPLES=ON','-DCMAKE_CXX_COMPILER='+CXX])
    run('source-cmake-build',[CMAKE,'--build',ROOT/'cmake-source','--parallel','2','--target',
        'dsp-lab-thread-observation-test','dsp-lab-runtime-profile-test','dsp-lab-thread-observation-example'])
    run('source-cmake-ctest',[CTEST,'--test-dir',ROOT/'cmake-source','--output-on-failure',
        '-R','^dsp-lab-(thread-observation|runtime-profile)$'])
    run('source-cmake-install',[CMAKE,'--install',ROOT/'cmake-source','--prefix',ROOT/'cmake-install'])
    assert sha(ROOT/'cmake-install/include/dsp_lab/runtime_thread_observation.hpp')==record['archives']['observation_header_sha256']
    record['passed'] = True
finally:
    record['ended_unix'] = time.time()
    (OUT/'package-check.json').write_text(json.dumps(record,indent=2)+'\n')
print(json.dumps(dict(passed=record.get('passed',False),steps=len(record['steps']),headers=len(record['archives']['packaged_headers']))))
