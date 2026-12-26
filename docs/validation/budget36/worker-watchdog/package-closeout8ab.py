"""One final package-only check: exact 8ab code plus explicit completion docs."""
from pathlib import Path
import hashlib
import io
import json
import os
import subprocess
import sys
import tarfile
import zipfile

sys.dont_write_bytecode=True
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace,run_case

SOURCE=Path(__file__).resolve().parents[4]
DOCS=SOURCE/'docs/validation/budget36/worker-watchdog'
TMP=Path('/private/tmp/voxshift-budget36/package-closeout8ab')
VOX=Path('/Users/cnolet/Documents/ChatGPT/VoxShift Plugin/evidence/blocked-pitch/budget36/shared')
BASELINE=Path('/private/tmp/voxshift-budget36/published-env36/lib/python3.13/site-packages')
OLD='7c0f17a3e4654168d47b8e6eefb9916699415b96'
PIN='8ab2dd68f2c4a01ec5f209355d6c2ea31759b7ec'
FIXED='tests/cpp/rt_bounded_worker_test.cpp'
OVERLAY=('full-suite.json','full-suite.log','full-suite-closeout.md','full-suite-retention.json','package-closeout8ab.py')

def digest(data):return hashlib.sha256(data).hexdigest()
def ident(path):return {'path':str(path),'sha256':sha256(path),'bytes':Path(path).stat().st_size}
def git(args):
    command=['git','-C',str(SOURCE),*args];result=subprocess.run(command,check=True,capture_output=True)
    return result.stdout,{'actual_argv':list(result.args),'returncode':result.returncode,'stdout_sha256':digest(result.stdout)}
def write(record):write_json(TMP/'receipt.json',record)
def main():
    TMP.mkdir(exist_ok=False)
    head,head_command=git(['rev-parse','HEAD']);assert head.decode().strip()==PIN
    names,names_command=git(['diff','--name-only',OLD,PIN]);changed=names.decode().splitlines()
    assert [name for name in changed if not name.startswith('docs/')]==[FIXED]
    runtime_diff,runtime_command=git(['diff','--exit-code',OLD,PIN,'--','src','CMakeLists.txt','cmake','MANIFEST.in','pyproject.toml','examples','tools']);assert not runtime_diff
    working_code,working_command=git(['diff','--exit-code','HEAD','--','src','tests','CMakeLists.txt','cmake','MANIFEST.in','pyproject.toml','examples','tools']);assert not working_code
    direct_files=list(BASELINE.glob('freqheads_dsp_lab-*.dist-info/direct_url.json'));assert len(direct_files)==1
    direct=json.loads(direct_files[0].read_text());assert direct['vcs_info']['commit_id']==OLD and not direct.get('dir_info',{}).get('editable')
    baseline={'dsp_lab/'+str(path.relative_to(BASELINE/'dsp_lab')):sha256(path)for path in sorted((BASELINE/'dsp_lab').rglob('*'))
        if path.is_file()and '__pycache__'not in path.parts and path.suffix!='.pyc'}
    assert len(baseline)==109
    suite=json.loads((DOCS/'full-suite.json').read_text());assert suite['status']=='passed_full_shared_suite_test_only_fix'and suite['returncode']==0
    fixed,_=git(['show',PIN+':'+FIXED]);assert digest(fixed)==sha256(SOURCE/FIXED)==suite['fixed_test']['sha256']
    overlay={name:ident(DOCS/name)for name in OVERLAY}
    record={'schema':'dsp-lab-budget36-final-8ab-package-closeout-v1','status':'running','consumer_pin_kept':PIN,'compiled_consumer_provenance_pin':OLD,
        'scope':'Package-only build/member verification. Exact published8ab runtime/test source with explicitly listed new docs-only completion overlay for the evidence follow-up; no DSP/CMake/consumer/host repeats or compiled8ab claim.',
        'driver':ident(Path(__file__)),'python':sys.executable,'source_git':{'base_pin':PIN,'commands':[head_command,names_command,runtime_command,working_command],
          'old7c_to_8ab_non_documentation_delta':[FIXED],'runtime_build_code_unchanged_from7c':True,'working_runtime_test_code_clean':True},
        'new_completion_docs_overlay':overlay,'baseline_actual7c_install':{'direct_url':direct,'direct_url_file':ident(direct_files[0]),'package_members':baseline},
        'fixed_test':{'sha256':digest(fixed),'full_suite_receipt':ident(DOCS/'full-suite.json')},'stages':[]}
    write(record);work=None;archives=[]
    try:
        with audio_workspace()as work:
            record['owned_workspace']=str(work);source=work/'sourcecopy';source.mkdir()
            data,archive_command=git(['archive','--format=tar',PIN]);record['source_git']['archive_command']=archive_command
            with tarfile.open(fileobj=io.BytesIO(data),mode='r:')as archive:archive.extractall(source,filter='data')
            for name,row in overlay.items():
                target=source/'docs/validation/budget36/worker-watchdog'/name
                assert not target.exists();target.write_bytes((DOCS/name).read_bytes());assert sha256(target)==row['sha256']
            assert sha256(source/FIXED)==digest(fixed)
            dist=work/'dist';args=[sys.executable,'-m','build','--no-isolation','--outdir',str(dist),str(source)]
            env=dict(os.environ,PYTHONDONTWRITEBYTECODE='1',PYTHONNOUSERSITE='1',PIP_NO_INDEX='1',PIP_NO_CACHE_DIR='1');env.pop('PYTHONPATH',None);env.pop('PYTHONHOME',None)
            result=run_case(args,env=env,capture_output=True,text=True,timeout=300)
            record['stages'].append({'stage':'wheel-sdist-build-only','actual_argv':list(result.args),'returncode':result.returncode,
                'stdout_sha256':digest(result.stdout.encode()),'stderr_sha256':digest(result.stderr.encode()),'stdout_tail':result.stdout[-2000:],'stderr_tail':result.stderr[-2000:]})
            write(record);result.check_returncode()
            wheels=list(dist.glob('*.whl'));sdists=list(dist.glob('*.tar.gz'));assert len(wheels)==len(sdists)==1
            wheel,sdist=wheels[0],sdists[0];archives=[wheel,sdist];record['archives_before_cleanup']=[ident(path)for path in archives]
            with zipfile.ZipFile(wheel)as archive:
                payload={row.filename:digest(archive.read(row))for row in archive.infolist()if not row.is_dir()and row.filename.startswith('dsp_lab/')}
                assert payload==baseline
                record.update(wheel_all109_package_members_exact7c=True,wheel_header_count=sum(name.startswith('dsp_lab/include/dsp_lab/')and name.endswith('.hpp')for name in payload))
                assert record['wheel_header_count']==63
            with tarfile.open(sdist,'r:gz')as archive:
                members=archive.getnames();prefix=members[0].split('/')[0]+'/'
                names={name.removeprefix(prefix)for name in members}
                actual_fixed=archive.extractfile(prefix+FIXED).read();assert actual_fixed==fixed
                record['sdist_fixed_test_exact8ab']=True
                docs=[]
                for path in sorted((source/'docs').rglob('*')):
                    if not path.is_file()or path.suffix not in('.md','.json'):continue
                    name=str(path.relative_to(source));assert name in names,name
                    assert archive.extractfile(prefix+name).read()==path.read_bytes(),name
                    docs.append({'path':name,'sha256':sha256(path)})
                index=json.loads(archive.extractfile(prefix+'docs/api-index.json').read());assert index['version']=='1.2.0.dev36'
                record.update(sdist_all_manifest_declared_md_json_exact=True,sdist_manifest_declared_docs=docs,api_index_version=index['version'],sdist_member_count=len(names),
                    completion_overlay_membership=[{'path':'docs/validation/budget36/worker-watchdog/'+name,'in_sdist':'docs/validation/budget36/worker-watchdog/'+name in names,
                      'declared_by_existing_manifest':Path(name).suffix in('.md','.json')}for name in OVERLAY])
            assert all(ident(DOCS/name)==row for name,row in overlay.items())
            assert sha256(SOURCE/FIXED)==digest(fixed)
            assert {name:sha256(BASELINE/name)for name in baseline}==baseline
            record.update(status='passed_final_8ab_package_only_with_completion_docs_overlay',runtime_test_and_overlay_sources_unchanged=True)
    except BaseException as error:record.update(status='failed_retained_no_automatic_retry',error=repr(error));raise
    finally:
        record.update(owned_workspace_removed=work is not None and not work.exists(),all_new_archives_removed=bool(archives)and all(not path.exists()for path in archives),
            cleanup='Exact8ab sourcecopy, docs overlay copy, setuptools intermediates, new wheel/sdist and process scratch removed by DSP Lab workspaces. Only archive/member hashes and this receipt remain; all old receipts/archives/environments untouched.')
        write(record)
        for path in(DOCS/'package-closeout8ab.json',VOX/'final-package8ab.json'):
            assert not path.exists();write_json(path,record)
    print(json.dumps({key:record[key]for key in('status','wheel_all109_package_members_exact7c','wheel_header_count','sdist_fixed_test_exact8ab','sdist_all_manifest_declared_md_json_exact','owned_workspace_removed','all_new_archives_removed')}))

if __name__=='__main__':main()
