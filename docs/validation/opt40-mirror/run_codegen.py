from pathlib import Path
import os,subprocess,json,hashlib,sys
root=Path(__file__).resolve().parent
role=sys.argv[1]
d=json.loads((root/'setup.json').read_text())
argv=d['argv_prefix']+(['-g'] if role.endswith('-debug') else [])+['-S',str(root/'voxshift-src/VoxShift.cpp'),'-o',str(root/(role+'.s'))]
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(root/'zig-global-cache'),ZIG_LOCAL_CACHE_DIR=str(root/'zig-local-cache'))
p=subprocess.run(argv,capture_output=True,text=True,env=env,timeout=120)
(root/(role+'-stdout.txt')).write_text(p.stdout)
(root/(role+'-stderr.txt')).write_text(p.stderr)
a=root/(role+'.s')
record={'argv':argv,'returncode':p.returncode,'stdout':p.stdout,'stderr':p.stderr,'assembly_sha256':hashlib.sha256(a.read_bytes()).hexdigest() if a.exists() else None,'assembly_bytes':a.stat().st_size if a.exists() else None}
(root/(role+'-codegen.json')).write_text(json.dumps(record,indent=2)+'\n')
print(json.dumps({k:v for k,v in record.items() if k not in ('argv','stdout','stderr')}))
sys.exit(p.returncode)
