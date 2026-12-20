#!/usr/bin/env python3
"""Generate and validate one SDK test WAV, then delete it; retain only scalars."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import wave

from .workspace import audio_workspace


def main():
    """Run a caller-supplied SDK host, validate its temporary PCM16 output, and retain scalars."""
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host',type=Path,required=True)
    parser.add_argument('--plugin',type=Path,required=True)
    parser.add_argument('--seconds',type=float,default=3)
    parser.add_argument('--block',type=int,default=128)
    parser.add_argument('--report',type=Path)
    args=parser.parse_args()
    if not 0 < args.seconds <= 30 or not 1 <= args.block <= 8192:
        parser.error('seconds must be in (0,30] and block in [1,8192]')
    with audio_workspace() as root:
        path=root/'host.wav'
        command=[str(args.host.resolve()),str(args.plugin.resolve()),'test',
                 '--seconds',str(args.seconds),'--block',str(args.block),'--wav',str(path)]
        subprocess.run(command,cwd=root,check=True)
        with wave.open(str(path),'rb') as audio:
            rate=audio.getframerate()
            frames=audio.getnframes()
            if (audio.getnchannels()!=2 or audio.getsampwidth()!=2
                    or audio.getcomptype()!='NONE' or rate<=0
                    or frames!=round(args.seconds*rate)):
                raise ValueError('Unexpected SDK PCM16 stereo test WAV')
            count=0
            while chunk:=audio.readframes(4096):
                count+=len(chunk)
            if count!=frames*4:
                raise ValueError('Truncated SDK test WAV')
        digest=hashlib.sha256()
        with path.open('rb') as stream:
            for chunk in iter(lambda:stream.read(65536),b''):
                digest.update(chunk)
        report=dict(status='PASS',sample_rate=rate,frames=frames,channels=2,
                    sample_width_bytes=2,wav_sha256=digest.hexdigest())
    report['generated_audio_removed']=not root.exists()
    if args.report:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
