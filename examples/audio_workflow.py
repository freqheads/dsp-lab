"""Generate and compare synthetic audio with the public APIs; no plugin needed."""
import argparse
from pathlib import Path
from scipy.io import wavfile
from dsp_lab.signals import generate
from dsp_lab.waveform import compare
from dsp_lab.provenance import write_json, sha256, toolchain


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    rate = 48000
    reference = generate('tone', sample_rate=rate, seconds=1, frequency=500, level_db=-12)
    candidate = reference*.5
    path = args.output/'input.wav'
    wavfile.write(path, rate, reference)
    report = compare(reference, candidate, rate)
    write_json(args.output/'comparison.json', {'dsp_lab': toolchain(), 'input_sha256': sha256(path), **report})
    print(f"Measured level difference: {report['level_delta_db']:.6f} dB")


if __name__ == '__main__': main()
