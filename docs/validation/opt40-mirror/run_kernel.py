from pathlib import Path
import subprocess,json,hashlib,sys
root=Path(__file__).resolve().parent
shared=Path('/private/tmp/voxshift-opt40-mirror')
compiler='/private/tmp/dsp-lab-magnitude25-tools/c++'
records=[]
for contraction in ['off','fast']:
 for role in ['baseline','candidate']:
  binary=root/(role+'-'+contraction+'-kernel')
  includes=(['-I'+str(root/'baseline-include')] if role=='baseline' else [])+['-I'+str(shared/'src/dsp_lab/include')]
  argv=[compiler,'-std=c++17','-O2','-Wall','-Werror','-pedantic','-fno-fast-math','-ffp-contract='+contraction,*includes,str(root/'exact_kernel.cpp'),'-o',str(binary)]
  p=subprocess.run(argv,capture_output=True,text=True,timeout=120)
  rec={'role':role,'contraction':contraction,'compile_argv':argv,'compile_rc':p.returncode,'compile_stdout':p.stdout,'compile_stderr':p.stderr}
  if p.returncode==0:
   transcript=root/(role+'-'+contraction+'.bin')
   p=subprocess.run([str(binary),str(transcript)],capture_output=True,text=True,timeout=120)
   rec.update(run_rc=p.returncode,stdout=p.stdout,stderr=p.stderr,binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest())
   if transcript.exists():rec.update(transcript_sha256=hashlib.sha256(transcript.read_bytes()).hexdigest(),transcript_bytes=transcript.stat().st_size)
  records.append(rec)
  (root/'kernel-results.json').write_text(json.dumps(records,indent=2)+'\n')
  print(json.dumps({k:v for k,v in rec.items() if k not in ('compile_argv','compile_stdout','compile_stderr')}),flush=True)
  if rec['compile_rc']!=0 or rec.get('run_rc')!=0:sys.exit(2)
 for_case=[r for r in records if r['contraction']==contraction]
 if for_case[0]['transcript_sha256']!=for_case[1]['transcript_sha256']:sys.exit(3)
