#!/usr/bin/env python3
"""Create a qualitative A/B page from four generated, unchanged tone WAVs."""
import argparse
import json
import math
import struct
import wave

from dsp_lab.listening import prepare_ab
from dsp_lab.provenance import sha256
from dsp_lab.workspace import audio_workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', required=True)
    parser.add_argument('--answer-key', required=True)
    parser.add_argument('--seed', type=int, default=42)
    args = parser.parse_args()
    with audio_workspace() as scratch:
        paths = []
        for index, hz in enumerate((280, 330, 440, 550)):
            path = scratch/f'generated-{index}.wav'
            data = b''.join(struct.pack('<h', round(3000*math.sin(2*math.pi*hz*n/16000)))
                            for n in range(4000))
            with wave.open(str(path), 'wb') as stream:
                stream.setparams((1, 2, 16000, 0, 'NONE', 'not compressed'))
                stream.writeframes(data)
            paths.append(path)
        result = prepare_ab(
            [dict(id=f'generated-pair-{i}', first=paths[2*i], second=paths[2*i+1],
                  first_sha256=sha256(paths[2*i]), second_sha256=sha256(paths[2*i+1]))
             for i in range(2)], args.output, answer_key=args.answer_key,
            seed=args.seed, metadata={'fixture': 'Generated tones; no listener trial or quality claim'})
        print(json.dumps(result))


if __name__ == '__main__':
    main()
