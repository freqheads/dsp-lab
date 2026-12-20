"""Prepare local, counterbalanced ABX listening sessions without altering audio.

This module creates stimuli and records answers; it does not conduct listening,
choose an equivalence margin, score identity, or normalize/align recordings.
"""
import json
from pathlib import Path
import random
import shutil

from .provenance import sha256, write_json


_PAGE = r'''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Blind ABX session</title>
<style>body{font:18px system-ui;max-width:850px;margin:3rem auto;padding:1rem;background:#15151c;color:#eee}button,select{font:inherit;padding:.7rem;margin:.3rem}audio{width:100%;margin:1rem 0}.note{color:#c2c2cf}button[aria-pressed=true]{outline:3px solid #b887ff}</style>
<h1>Blind ABX session</h1><p class="note">A and B are different processors. X is one of them. Listen, then choose whether X matches A or B. No correctness feedback is shown.</p>
<p class="note">Captures are unchanged: level, startup, latency and tail differences remain audible. This session tests discrimination under these conditions. Failure to discriminate does not establish sonic identity.</p>
<label for="trial">Trial</label> <select id="trial"></select><p id="label"></p>
<div><button data-play="A">Play A</button><button data-play="B">Play B</button><button data-play="X">Play X</button></div>
<audio id="audio" controls preload="none"></audio>
<div><button data-answer="A" aria-pressed="false">X matches A</button><button data-answer="B" aria-pressed="false">X matches B</button></div>
<p id="progress" role="status"></p><button id="export">Export responses</button>
<script id="session-data" type="application/json">__DATA__</script>
<script>
const session=JSON.parse(document.querySelector('#session-data').textContent);
const choice=document.querySelector('#trial'),audio=document.querySelector('#audio');
const responses={};let active;
for (const trial of session.trials) {const o=document.createElement('option');o.value=trial.id;o.textContent=trial.id;choice.append(o)}
function show(){audio.pause();audio.removeAttribute('src');audio.load();active=session.trials.find(t=>t.id===choice.value);document.querySelector('#label').textContent=active.label;for(const b of document.querySelectorAll('[data-answer]'))b.setAttribute('aria-pressed',String(responses[active.id]?.answer===b.dataset.answer));document.querySelector('#progress').textContent=`${Object.keys(responses).length} / ${session.trials.length} answered. Export responses before closing this page.`}
choice.addEventListener('change',show);
for(const b of document.querySelectorAll('[data-play]'))b.addEventListener('click',async()=>{audio.pause();audio.src=active.audio[b.dataset.play];audio.currentTime=0;try{await audio.play()}catch(e){document.querySelector('#progress').textContent='Playback failed: '+e.message}});
for(const b of document.querySelectorAll('[data-answer]'))b.addEventListener('click',()=>{responses[active.id]={answer:b.dataset.answer,recorded_utc:new Date().toISOString()};for(const a of document.querySelectorAll('[data-answer]'))a.setAttribute('aria-pressed',String(a===b));document.querySelector('#progress').textContent=`${Object.keys(responses).length} / ${session.trials.length} answered. Export responses before closing this page.`});
document.querySelector('#export').addEventListener('click',()=>{const data={schema:'dsp-lab-abx-responses-v1',session_id:session.session_id,trials:session.trials.map(t=>({trial_id:t.id,...(responses[t.id]||{answer:null})}))};const url=URL.createObjectURL(new Blob([JSON.stringify(data,null,2)+'\n'],{type:'application/json'}));const a=document.createElement('a');a.href=url;a.download='abx-responses.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000)});
show();window.abxSession={session,responses};
</script></html>'''


def prepare_abx(pairs, output_dir, *, answer_key, seed, trials_per_pair=4, metadata=None):
    """Create a fresh local ABX page and a separate private assignment manifest.

    ``pairs`` is a sequence of dictionaries with distinct string ``id``, optional
    participant-visible ``label``, and two source paths ``first``/``second``.
    Optional ``first_sha256``/``second_sha256`` must match the source files.
    Sources must be existing WAV files. Audio bytes are copied unchanged to
    opaque, per-trial filenames; X has a distinct filename even when matching A.

    ``seed`` is an explicit integer (not a secret); keep it with the answer key.
    ``trials_per_pair`` must be a positive multiple of four: every pair receives
    equal counts of both A/B assignments crossed with both X choices. Trial order
    is shuffled reproducibly. The output and answer-key paths must not exist,
    and the key must be outside the public output tree. The private key records
    source paths, hashes, assignments, seed and finite JSON metadata. The public
    page contains no assignment key, hashes, seed or processor identity.

    Returns paths/counts; no listener answers are collected by Python. The page
    exports choices without grading or identity claims. Developer tools, timing,
    source waveforms or access to the key can unblind a technically able listener;
    use an independent facilitator and restrict key/source access for formal work.
    Missing files raise OSError, bad arguments/identity raise ValueError, and
    existing output/key paths raise FileExistsError. Failed preparation retains
    its new output directory with failure.json; original captures are untouched.
    """
    if isinstance(seed, bool) or not isinstance(seed, int):
        raise ValueError('An explicit integer seed is required')
    if (isinstance(trials_per_pair, bool) or not isinstance(trials_per_pair, int)
            or trials_per_pair < 4 or trials_per_pair % 4):
        raise ValueError('trials_per_pair must be a positive multiple of four')
    if metadata is not None and not isinstance(metadata, dict):
        raise ValueError('metadata must be a finite JSON object')
    json.dumps(metadata, allow_nan=False)
    output=Path(output_dir).resolve();key=Path(answer_key).resolve()
    if output==key or output in key.parents:
        raise ValueError('The private answer key must be outside the public output tree')
    if output.exists():raise FileExistsError(output)
    if key.exists():raise FileExistsError(key)
    items=[];identifiers=set()
    for pair in pairs:
        identity=pair.get('id')
        if not isinstance(identity,str) or not identity or identity in identifiers:
            raise ValueError('Pair ids must be distinct nonempty strings')
        identifiers.add(identity)
        item={'id':identity,'label':pair.get('label',identity)}
        if not isinstance(item['label'],str):raise ValueError('Pair labels must be strings')
        for role in ('first','second'):
            source=Path(pair[role]).resolve(strict=True)
            if not source.is_file() or source.suffix.lower()!='.wav':raise ValueError('Stimuli must be WAV files')
            digest=sha256(source)
            if role+'_sha256' in pair and pair[role+'_sha256']!=digest:
                raise ValueError('Stimulus hash mismatch: '+identity+' '+role)
            item[role]={'path':str(source),'sha256':digest}
        items.append(item)
    if not items:raise ValueError('At least one pair is required')
    rng=random.Random(seed);assignments=[]
    for item in items:
        for _ in range(trials_per_pair//4):
            for swapped in (False,True):
                for x_is_a in (False,True):assignments.append((item,swapped,x_is_a))
    rng.shuffle(assignments)
    output.mkdir(parents=True,exist_ok=False)
    try:
        media=output/'media';media.mkdir()
        public=[];private=[]
        for number,(item,swapped,x_is_a) in enumerate(assignments,1):
            trial_id=f'T{number:04d}';a='second' if swapped else 'first';b='first' if swapped else 'second'
            roles={'A':a,'B':b,'X':a if x_is_a else b};audio={}
            for button,role in roles.items():
                filename=f'{rng.getrandbits(128):032x}.wav';dest=media/filename
                shutil.copyfile(item[role]['path'],dest)
                if sha256(dest)!=item[role]['sha256']:raise ValueError('Copied stimulus hash mismatch')
                audio[button]='media/'+filename
            public.append({'id':trial_id,'label':item['label'],'audio':audio})
            private.append({'trial_id':trial_id,'pair_id':item['id'],'A':a,'B':b,
                            'X':roles['X'],'correct_answer':'A' if x_is_a else 'B'})
        # Identity hashes the public ordering and opaque paths, not private roles.
        import hashlib
        session_id=hashlib.sha256(json.dumps(public,sort_keys=True).encode()).hexdigest()
        session={'schema':'dsp-lab-abx-session-v1','session_id':session_id,'trials':public}
        write_json(output/'session.json',session)
        payload=json.dumps(session,allow_nan=False).replace('<','\\u003c')
        (output/'index.html').write_text(_PAGE.replace('__DATA__',payload))
        write_json(key,{'schema':'dsp-lab-abx-key-v1','session_id':session_id,'seed':seed,
                       'trials_per_pair':trials_per_pair,'pairs':items,'trials':private,
                       'metadata':metadata or {},'policy':'byte-preserved audio; no alignment, normalization or grading'})
        key.chmod(0o600)
        return {'index':str(output/'index.html'),'session':str(output/'session.json'),
                'answer_key':str(key),'trial_count':len(public),'session_id':session_id}
    except Exception as error:
        write_json(output/'failure.json',{'status':'failed','error':str(error)})
        raise
