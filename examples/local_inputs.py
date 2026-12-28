"""Synthetic completed archive inspection; no plugin or network required."""
import io
from pathlib import Path
import tarfile
import tempfile

from dsp_lab.tar_io import inspect_plain_tar


def main():
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder).resolve()
        archive = root / 'input.tar'
        with tarfile.open(archive, 'w') as bundle:
            member = tarfile.TarInfo('Inputs/example.bin')
            member.size = 3
            bundle.addfile(member, io.BytesIO(b'abc'))
        result = inspect_plain_tar(archive, prefix=('Inputs',),
                                   max_regular_bytes=1024, expected_regular_files=1,
                                   select_extensions=('.bin',), destination=root / 'selected')
        assert result['regular_bytes'] == 3
        assert (root / 'selected/example.bin').read_bytes() == b'abc'
        print(result['members'][0]['sha256'])


if __name__ == '__main__':
    main()
