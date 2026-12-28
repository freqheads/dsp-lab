"""Delete only the two verified completed CMake roots after evidence retention."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import time

ROOT = Path('/private/tmp/dsp-lab-blocked-yin33-integration')
KEEP = ROOT / 'docs/validation/blocked-yin32'
EXACT = (Path('/private/tmp/dsp-lab-blocked-yin33-cmake-build'),
         Path('/private/tmp/dsp-lab-blocked-yin33-cmake-install'))
HEADER_HASH = 'bcb803d48c1f6dbbda94a5b1de41e0a01e7dfad6a951898b67cac436deee03b3'


def digest(path):
    value = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            value.update(block)
    return value.hexdigest()


def write(result):
    (KEEP / 'cleanup-result.json').write_text(json.dumps(result, indent=2) + '\n')


def verify_tree(saved):
    root = Path(saved['path'])
    assert root in EXACT and not root.is_symlink() and root.resolve() == root
    top = root.lstat()
    assert (top.st_dev, top.st_ino) == (saved['root_device'], saved['root_inode'])
    actual = set()
    for folder, dirs, files in os.walk(root, followlinks=False):
        actual.update(str((Path(folder) / name).relative_to(root)) for name in dirs + files)
    assert actual == {entry['relative_path'] for entry in saved['entries']}
    for entry in saved['entries']:
        relative = Path(entry['relative_path'])
        assert not relative.is_absolute() and '..' not in relative.parts
        path = root / relative
        info = path.lstat()
        assert (info.st_dev, info.st_ino, info.st_mode, info.st_size,
                info.st_mtime_ns, info.st_ctime_ns) == (
            entry['device'], entry['inode'], entry['mode'], entry['bytes'],
            entry['mtime_ns'], entry['ctime_ns']), path
        if entry['kind'] == 'file':
            assert stat.S_ISREG(info.st_mode) and digest(path) == entry['sha256'], path
        elif entry['kind'] == 'directory':
            assert stat.S_ISDIR(info.st_mode), path
        elif entry['kind'] == 'symlink':
            assert stat.S_ISLNK(info.st_mode) and os.readlink(path) == entry['target'], path
        else:
            raise RuntimeError('Unexpected saved node kind')


def main():
    plan_path = KEEP / 'cleanup-plan.json'
    plan = json.loads(plan_path.read_text())
    assert [row['path'] for row in plan['roots']] == [str(path) for path in EXACT]
    assert 'CMAKE_HOME_DIRECTORY:INTERNAL=' + str(ROOT) + '\n' in (EXACT[0] / 'CMakeCache.txt').read_text()
    assert digest(ROOT / 'src/dsp_lab/include/dsp_lab/runtime_blocked_yin.hpp') == HEADER_HASH
    assert digest(EXACT[1] / 'include/dsp_lab/runtime_blocked_yin.hpp') == HEADER_HASH
    for copy in json.loads((KEEP / 'retention-copies.json').read_text())['files']:
        assert digest(KEEP / copy['retained']) == copy['sha256']
    protected = json.loads((KEEP / 'protected-source-identities.json').read_text())['sha256']
    assert all(digest(ROOT / name) == value for name, value in protected.items())
    # Validate every owned entry before deleting either root.
    for saved in plan['roots']:
        verify_tree(saved)
    result = {'schema': 'dsp-lab-blocked32-owned-cmake-cleanup-result-v1',
              'status': 'running', 'started_unix': time.time(),
              'plan_sha256': digest(plan_path), 'all_saved_entries_revalidated': True,
              'exact_selected_roots': [str(path) for path in EXACT], 'removed': [],
              'byte_accounting': 'Exact logical bytes of regular-file entries; allocated bytes are stat observations, not a physical free-space claim.',
              'no_validation_rerun': True}
    write(result)
    try:
        for saved in plan['roots']:
            path = Path(saved['path'])
            shutil.rmtree(path)
            absent = not os.path.lexists(path)
            result['removed'].append({key: saved[key] for key in (
                'path', 'files', 'directories_below_root', 'symlinks',
                'regular_file_logical_bytes', 'regular_file_allocated_bytes')})
            result['removed'][-1]['absent_after_removal'] = absent
            write(result)
            assert absent
        result['protected_sources_unchanged'] = all(digest(ROOT / name) == value for name, value in protected.items())
        assert result['protected_sources_unchanged']
        result['remaining_meaningful_artifacts'] = [
            {'path': str(path), 'exists': path.exists()} for path in (
                ROOT, KEEP, Path('/private/tmp/dsp-lab-blocked-yin33-env'),
                Path('/private/tmp/dsp-lab-blocked-yin33-proposal'),
                Path('/private/tmp/dsp-lab-blocked-yin33-validation'),
                Path('/private/tmp/dsp-lab-blocked-yin33-validation/cmake/ctest.log'),
                Path('/private/tmp/dsp-lab-crossing-cache31-current30'))]
        assert all(row['exists'] for row in result['remaining_meaningful_artifacts'])
        result['removed_regular_files'] = sum(row['files'] for row in result['removed'])
        result['removed_regular_file_logical_bytes'] = sum(row['regular_file_logical_bytes'] for row in result['removed'])
        result['removed_regular_file_allocated_bytes'] = sum(row['regular_file_allocated_bytes'] for row in result['removed'])
        result['status'] = 'complete'
    except BaseException as error:
        result.update(status='failed-retained', error=repr(error))
        raise
    finally:
        result['ended_unix'] = time.time()
        write(result)
    print(json.dumps({key: result[key] for key in (
        'status', 'removed_regular_files', 'removed_regular_file_logical_bytes',
        'removed_regular_file_allocated_bytes', 'protected_sources_unchanged')}))


if __name__ == '__main__':
    main()
