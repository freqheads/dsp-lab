"""Installed-wheel resource/base-import checks, executed by isolated wheel Python."""
import importlib.metadata
import importlib.util
import json
from pathlib import Path
import sys

import dsp_lab
from dsp_lab.cpp import cmake_dir, get_include
from dsp_lab.provenance import ArtifactSnapshot, sha256


def main():
    expected = json.loads(Path(sys.argv[1]).read_text())
    package = Path(dsp_lab.__file__).resolve().parent
    prefix = Path(sys.prefix).resolve()
    assert package.is_relative_to(prefix), (package, prefix)
    assert dsp_lab.__version__ == '1.2.0.dev32'
    distribution = importlib.metadata.distribution('freqheads-dsp-lab')
    assert distribution.version == '1.2.0.dev32'
    direct = json.loads(distribution.read_text('direct_url.json'))
    assert not direct.get('dir_info', {}).get('editable', False), direct
    assert direct['url'].endswith('.whl'), direct
    absent = {name: importlib.util.find_spec(name) is None for name in
              ('numpy', 'scipy', 'PIL', 'mido', 'pedalboard')}
    assert all(absent.values()), absent
    actual = {name: sha256(package / name) for name in expected['resources']}
    assert actual == expected['resources']
    assert {name: sha256(package / name) for name in expected['python_sources']} == expected['python_sources']
    headers = sorted(path.name for path in (package / 'include/dsp_lab').glob('*.hpp'))
    assert len(headers) == 60, len(headers)
    assert get_include() == package / 'include'
    assert cmake_dir() == package / 'cmake'
    assert sha256(get_include() / 'dsp_lab/runtime_pitch_neumaier.hpp') == '50184ad11b2b6bd6d9a0a4125cbb81d50d41a5463f4d1c113907abdc2a28782c'
    assert sha256(get_include() / 'dsp_lab/runtime_blocked_yin.hpp') == 'bcb803d48c1f6dbbda94a5b1de41e0a01e7dfad6a951898b67cac436deee03b3'
    with ArtifactSnapshot() as snapshot:
        assert snapshot.read_json(sys.argv[1]) == expected
        assert snapshot.sha256(sys.argv[1]) == sha256(sys.argv[1])
    print(json.dumps({'version': dsp_lab.__version__, 'module': str(package),
                      'prefix': str(prefix), 'editable': False, 'optional_absent': absent,
                      'header_count': len(headers), 'resource_count': len(actual),
                      'resource_hashes_equal': True, 'direct_url': direct}, indent=2))


if __name__ == '__main__':
    main()
