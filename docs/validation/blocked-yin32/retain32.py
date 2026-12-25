"""Retain existing blocked32 validation evidence; never run validation tools."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat

ROOT = Path('/private/tmp/dsp-lab-blocked-yin33-integration')
SOURCE = Path('/private/tmp/dsp-lab-blocked-yin33-validation')
DEST = ROOT / 'docs/validation/blocked-yin32'
BUILD = Path('/private/tmp/dsp-lab-blocked-yin33-cmake-build')
INSTALL = Path('/private/tmp/dsp-lab-blocked-yin33-cmake-install')
HEADER_HASH = 'bcb803d48c1f6dbbda94a5b1de41e0a01e7dfad6a951898b67cac436deee03b3'
CHAT_ID = re.compile(rb'\b[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\b', re.I)


def digest(path):
    result = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            result.update(chunk)
    return result.hexdigest()


def identity(path):
    path = Path(path)
    return {'path': str(path), 'bytes': path.stat().st_size, 'sha256': digest(path)}


def write(name, value):
    target = DEST / name
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(value, indent=2) + '\n')


def protected_sources():
    result = {}
    for folder, dirs, files in os.walk(ROOT, followlinks=False):
        at = Path(folder)
        dirs[:] = [name for name in dirs if name not in ('.git', '__pycache__')
                   and at / name != ROOT / 'docs/validation']
        for name in files:
            path = at / name
            if path.is_file() and not path.is_symlink():
                result[str(path.relative_to(ROOT))] = digest(path)
    return result


def inventory(root):
    if root.is_symlink() or not root.is_dir() or root.resolve() != root:
        raise RuntimeError('Cleanup root must be an exact real directory: ' + str(root))
    rows = []
    for folder, dirs, files in os.walk(root, followlinks=False):
        for name in sorted(dirs + files):
            path = Path(folder) / name
            info = path.lstat()
            row = {'relative_path': str(path.relative_to(root)), 'mode': info.st_mode,
                   'device': info.st_dev, 'inode': info.st_ino, 'nlink': info.st_nlink,
                   'bytes': info.st_size, 'mtime_ns': info.st_mtime_ns,
                   'ctime_ns': info.st_ctime_ns}
            if stat.S_ISREG(info.st_mode):
                row.update(kind='file', sha256=digest(path), allocated_bytes=info.st_blocks * 512)
            elif stat.S_ISDIR(info.st_mode):
                row['kind'] = 'directory'
            elif stat.S_ISLNK(info.st_mode):
                row.update(kind='symlink', target=os.readlink(path))
            else:
                raise RuntimeError('Unexpected cleanup node type: ' + str(path))
            rows.append(row)
    info = root.lstat()
    return {'path': str(root), 'root_device': info.st_dev, 'root_inode': info.st_ino,
            'files': sum(row['kind'] == 'file' for row in rows),
            'directories_below_root': sum(row['kind'] == 'directory' for row in rows),
            'symlinks': sum(row['kind'] == 'symlink' for row in rows),
            'regular_file_logical_bytes': sum(row['bytes'] for row in rows if row['kind'] == 'file'),
            'regular_file_allocated_bytes': sum(row['allocated_bytes'] for row in rows if row['kind'] == 'file'),
            'entries': rows}


def main():
    if DEST.exists() and not ((SOURCE / 'history/retention01-padded-ctest/failure.json').is_file()
                              and not (DEST / 'status.json').exists()):
        raise RuntimeError('Fresh retention destination or documented incomplete retention required')
    before = protected_sources()
    cache = (BUILD / 'CMakeCache.txt').read_text()
    assert 'CMAKE_HOME_DIRECTORY:INTERNAL=' + str(ROOT) + '\n' in cache
    assert digest(ROOT / 'src/dsp_lab/include/dsp_lab/runtime_blocked_yin.hpp') == HEADER_HASH
    assert digest(INSTALL / 'include/dsp_lab/runtime_blocked_yin.hpp') == HEADER_HASH
    DEST.mkdir(exist_ok=True)
    copies = []

    def retain(source, relative):
        source, relative = Path(source), Path(relative)
        assert source.is_file() and not source.is_symlink()
        assert source.suffix in ('.json', '.log', '.py', '.md', '.txt', '.yaml', '.cmake')
        payload = source.read_bytes()
        assert not CHAT_ID.search(payload), source
        target = DEST / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        assert digest(source) == digest(target)
        copies.append({'source': str(source), 'retained': str(relative), **identity(target)})

    for path in sorted(SOURCE.rglob('*')):
        if path.is_file() and path != SOURCE / 'cmake/ctest.log':
            retain(path, path.relative_to(SOURCE))
    for source, relative in [
        (Path('/private/tmp/dsp-lab-blocked-yin33-development-env.json'), 'environment/development-env.json'),
        (Path('/private/tmp/dsp-lab-blocked-yin33-constraints.txt'), 'environment/constraints.txt'),
        (Path('/private/tmp/dsp-lab-blocked-yin33-generic-tests-source-preparation.json'), 'generic-source-preparation.json'),
        (BUILD / 'CMakeCache.txt', 'cmake/CMakeCache.txt'),
        (BUILD / 'compile_commands.json', 'cmake/compile_commands.json'),
        (BUILD / 'CTestTestfile.cmake', 'cmake/CTestTestfile.cmake'),
        (BUILD / 'install_manifest.txt', 'cmake/install_manifest.txt'),
        (BUILD / 'DSPLabConfig.cmake', 'cmake/DSPLabConfig.cmake'),
        (BUILD / 'DSPLabConfigVersion.cmake', 'cmake/DSPLabConfigVersion.cmake'),
        (BUILD / 'CMakeFiles/CMakeConfigureLog.yaml', 'cmake/CMakeConfigureLog.yaml'),
        (BUILD / 'CMakeFiles/4.5.1/CMakeCXXCompiler.cmake', 'cmake/CMakeCXXCompiler.cmake'),
        (BUILD / 'Testing/Temporary/CTestCostData.txt', 'cmake/CTestCostData.txt'),
    ]:
        retain(source, relative)

    raw = SOURCE / 'cmake/ctest.log'
    text = raw.read_text()
    results = []
    contracts = []
    contract_json = []
    for line_number, line in enumerate(text.splitlines(), 1):
        match = re.match(r'^\s*(\d+)/(\d+) Test\s+#(\d+): (\S+) \.+\s+Passed\s+([0-9.]+) sec$', line)
        if match:
            ordinal, total, number, name, elapsed = match.groups()
            results.append({'ordinal': int(ordinal), 'of': int(total), 'test_number': int(number),
                            'name': name, 'status': 'Passed', 'elapsed_seconds_observed': float(elapsed)})
        match = re.match(r'^(66|67): (\{.*\})$', line)
        if match:
            report = json.loads(match.group(2))
            if report.get('schema') == 'dsp-lab-blocked-yin-contracts-v1':
                contracts.append({'test_number': int(match.group(1)), 'source_line': line_number, 'report': report})
                contract_json.append(match.group(2))
    assert len(results) == 67 and all(row['of'] == 67 for row in results)
    assert len({row['test_number'] for row in results}) == 67
    assert len(contracts) == 2 and all(row['report']['failures'] == 0 for row in contracts)
    assert '100% tests passed out of 67' in text
    (DEST / 'cmake/blocked-yin-contracts.jsonl').write_text('\n'.join(contract_json) + '\n')
    write('cmake/ctest-summary.json', {
        'schema': 'dsp-lab-blocked32-retained-ctest-summary-v1',
        'derived_only_from_existing_log': True, 'raw_log': identity(raw),
        'raw_log_retained_externally_unchanged': True,
        'tests': 67, 'passed': 67, 'failed': 0, 'results': results,
        'blocked_yin_contracts': contracts,
        'scope': 'Native contract checks; elapsed observations do not establish callback CPU or device acceptance.',
    })
    for row in contracts:
        write('cmake/blocked-yin-' + ('default' if row['test_number'] == 66 else 'off') + '.json', row['report'])

    full_text = (SOURCE / 'full-python/suite.log').read_text()
    skips = [line for line in full_text.splitlines() if line.startswith('test_') and " ... skipped '" in line]
    follow_text = (SOURCE / 'cmake-availability-followup.log').read_text()
    followups = [line for line in follow_text.splitlines() if line.startswith('test_') and line.endswith(' ... ok')]
    assert len(skips) == 6 and 'Ran 261 tests' in full_text and 'OK (skipped=6)' in full_text
    assert len(followups) == 3 and 'Ran 3 tests' in follow_text and '\nOK\n' in follow_text
    remaining = [line for line in skips if 'External' in line]
    assert len(remaining) == 3
    old_api = json.loads((SOURCE / 'history/api01-version-index/api-index-before.json').read_text())
    new_api = json.loads((SOURCE / 'api-regenerated/api-index.json').read_text())
    old_version, new_version = old_api.pop('version'), new_api.pop('version')
    assert old_version == '1.2.0.dev31' and new_version == '1.2.0.dev32'
    assert old_api == new_api and len(new_api['symbols']) == 87
    observation = json.loads((SOURCE / 'api-check-corrected-observed.json').read_text())
    assert observation['observed_tool_result']['exit_code'] == 0
    assert digest(ROOT / 'docs/api-index.json') == observation['current_api_index_sha256']
    assert (SOURCE / 'api-regenerated/api-index.json').read_bytes() == (ROOT / 'docs/api-index.json').read_bytes()
    assert (SOURCE / 'api-regenerated/reference.md').read_bytes() == (ROOT / 'docs/reference.md').read_bytes()
    package = json.loads((SOURCE / 'package32/scope.json').read_text())
    assert package['status'] == 'pass' and package['outer_workspace_removed']
    assert len(package['stages']) == 11
    for stage in package['stages']:
        path = Path(stage['path'])
        assert digest(path) == stage['sha256']
        process = json.loads(path.read_text())
        assert process['returncode'] == 0
        assert process['argv'] == process['actual_completed_process_args']
        assert process['finalized_after_run_case_cleanup']
    plan = {'schema': 'dsp-lab-blocked32-owned-cmake-cleanup-plan-v1',
            'authorization': 'Parent requested cleanup of these exact two completed CMake roots and confirmed no active job needs them.',
            'cmake_home_directory': str(ROOT), 'installed_new_header_sha256': HEADER_HASH,
            'artifact_hashes_saved_before_deletion': True,
            'roots': [inventory(BUILD), inventory(INSTALL)]}
    write('cleanup-plan.json', plan)
    write('retention-copies.json', {'schema': 'dsp-lab-blocked32-byte-exact-retention-v1', 'files': copies})
    write('protected-source-identities.json', {'scope': 'All regular source files outside docs/validation, .git and __pycache__; unchanged during retention.', 'sha256': before})
    assert protected_sources() == before
    status = {'schema': 'dsp-lab-blocked32-shared-validation-status-v1',
              'status': 'retained-awaiting-owned-scratch-cleanup',
              'scope': 'Shared native quality/contracts, CMake/install and wheel packaging; no callback CPU/device/consumer admission.',
              'focused': {'methods': 2, 'actual_exit': 0, 'recipes': ['compiler-default', 'off'], 'example': True},
              'full_python': {'methods': 261, 'original_skips': 6, 'actual_exit': 0, 'original_skip_rows': skips,
                              'unchanged_source_observed': True},
              'cmake_availability_followup': {'methods': 3, 'skips': 0, 'actual_exit': 0, 'method_rows': followups,
                                               'original_full_suite_skip_record_unchanged': True},
              'remaining_optional_external_vital_skips': remaining,
              'cmake': {'stages': 5, 'all_actual_exits': 0, 'ctest_passed': 67, 'ctest_failed': 0,
                        'example_passed': True, 'installed_headers': 60, 'raw_ctest_log': identity(raw)},
              'package': {'stages': 11, 'all_actual_exits': 0, 'outer_workspace_removed': True,
                          'installed_wheel_examples': 3, 'sdist_header_hashes_equal': 60,
                          'fresh_base_optional_dependencies_absent': True},
              'api': {'symbols': 87, 'symbols_unchanged': True, 'only_index_change': 'version dev31 to dev32',
                      'corrected_check_actual_exit': 0, 'corrected_check_evidence_kind': observation['evidence_kind']},
              'failures_retained': ['launcher cwd conflict before tests/compiler launch',
                                    'CMake executable discovery before configure/compiler launch',
                                    'API check exit1 from stale generated version metadata'],
              'header_sha256': HEADER_HASH, 'protected_sources_unchanged': True}
    write('status.json', status)
    print(json.dumps({'retained_files': len(copies), 'ctest_tests': len(results), 'blocked_contract_rows': len(contracts),
                      'cleanup_roots': [{key: row[key] for key in ('path', 'files', 'regular_file_logical_bytes', 'regular_file_allocated_bytes')}
                                        for row in plan['roots']], 'destination': str(DEST)}))


if __name__ == '__main__':
    main()
