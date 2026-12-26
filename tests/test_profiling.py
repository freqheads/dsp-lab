import json
from pathlib import Path
import tempfile
import unittest
import warnings
import zipfile
from dsp_lab.profiling import read_profile_zip

class ProfileReader(unittest.TestCase):
    def test_bounded_read_only_archive(self):
        report = {'schema': 1, 'kind': 'summary', 'session_id': 's', 'build_tag': 'baseline', 'rows': []}
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/'export.zip'
            def put(items):
                with warnings.catch_warnings():
                    warnings.simplefilter('ignore', UserWarning)
                    with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED) as z:
                        for name, data in items:
                            z.writestr(name, data)
            good = json.dumps(report)
            put([('Plugin/Profiles/s.json', good), ('Plugin/audio.wav', b'not read'),
                 ('Plugin/Profiles/s-metadata.jsonl', '{"thread_id":1234}\n')])
            result = read_profile_zip(path, prefix='Plugin/Profiles')
            self.assertEqual(result['reports'][0]['report'], report)
            self.assertEqual(len(result['reports']), 1)
            self.assertEqual(result['selected_bytes'], len(good.encode()))
            self.assertEqual(len(result['source_zip_sha256']), 64)
            self.assertEqual(list(Path(folder).iterdir()), [path])
            for kwargs in ({'max_file_bytes': 5}, {'max_total_bytes': 5}, {'max_files': 0}):
                with self.assertRaises(ValueError):
                    read_profile_zip(path, prefix='Plugin/Profiles', **kwargs)
            for bad in ('', '../Plugin', '/Plugin', 'Plugin\\Profiles', 'Plugin//Profiles'):
                with self.assertRaises(ValueError):
                    read_profile_zip(path, prefix=bad)
            with self.assertRaises(ValueError):
                read_profile_zip(path, prefix='Missing')
            for bad in ('{"schema":1,"schema":1}', '{"x":NaN}', '{"x":1e999}', '[]', '{', '{"schema":true}'):
                put([('Plugin/Profiles/s.json', bad)])
                with self.assertRaises(ValueError):
                    read_profile_zip(path, prefix='Plugin/Profiles')
            for name in ('../s.json', 'sub/s.json', 'sub\\s.json'):
                put([('Plugin/Profiles/'+name, good)])
                with self.assertRaises(ValueError):
                    read_profile_zip(path, prefix='Plugin/Profiles')
            put([('Plugin/Profiles/s.json', good)]*2)
            with self.assertRaises(ValueError):
                read_profile_zip(path, prefix='Plugin/Profiles')
            link = zipfile.ZipInfo('Plugin/Profiles/link.json')
            link.create_system = 3; link.external_attr = (0o120777 << 16)
            put([(link, good)])
            with self.assertRaises(ValueError):
                read_profile_zip(path, prefix='Plugin/Profiles')
            put([('Plugin/Profiles/a.json', good), ('Plugin/Profiles/b.json', good)])
            with self.assertRaises(ValueError):
                read_profile_zip(path, prefix='Plugin/Profiles', max_files=1)
