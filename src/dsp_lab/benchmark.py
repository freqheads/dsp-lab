"""Validate raw timing samples and summarize explicit sequential A/B pairs.

The native measured loop lives in ``dsp_lab/benchmark.hpp``. This module owns
neither execution/transport nor workload, reset, quality or acceptance policy.
All reported samples remain visible; timings are never fitted or filtered.
"""
import json
import math
import statistics
from collections.abc import Mapping


def _integer(value, name, *, zero=False):
    if isinstance(value, bool) or not isinstance(value, int) or value < (0 if zero else 1):
        raise ValueError(name+' must be '+('a nonnegative' if zero else 'a positive')+' integer')
    return value


def _seconds(value, name, *, zero=False):
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ValueError(name+' must be finite seconds')
    try:
        result = float(value)
    except (OverflowError, ValueError):
        raise ValueError(name+' must be finite seconds') from None
    if not math.isfinite(result) or (result < 0 if zero else result <= 0):
        raise ValueError(name+' must be '+('nonnegative' if zero else 'positive')+' finite seconds')
    return result


def _json_copy(value):
    try:
        return json.loads(json.dumps(value, allow_nan=False))
    except (TypeError, ValueError, OverflowError):
        raise ValueError('Benchmark records must contain only finite JSON values') from None


def paired_order(pair_count):
    """Return sequential A/B, B/A run orders for an explicit positive pair count.

    Each two-tuple contains ``reference`` and ``candidate`` exactly once. Across
    two pairs this forms ABBA. The caller executes them serially, recording the
    order and source/build/environment identity. No worker, command, timer or
    random generator is started. Invalid/bool counts raise ``ValueError``.
    """
    _integer(pair_count, 'pair_count')
    return [('reference', 'candidate') if index % 2 == 0 else ('candidate', 'reference')
            for index in range(pair_count)]


def validate_sample(sample):
    """Copy one raw timing record, rejecting malformed/nonfinite measurements.

    Required fields: ``wall_seconds`` (positive), ``cpu_seconds`` (nonnegative)
    and ``iterations`` (positive integer, excluding bool). Optional
    ``warmup_iterations`` is a nonnegative integer. Times are raw elapsed totals
    for the batch, including timer/call/fence overhead, before normalization.
    Zero CPU time is retained for low-resolution clocks; a paired CPU ratio
    involving zero is undefined. Additional finite JSON metadata/checksums are
    preserved in the detached result. Does not read files, run a command, alter
    controls or assert that workload output/quality is correct. The consumer
    must independently validate/consume output and declare the clock backend.
    Raises ``ValueError`` without mutating the input.
    """
    if not isinstance(sample, Mapping):
        raise ValueError('A timing sample must be a mapping')
    result = _json_copy(dict(sample))
    if not all(key in result for key in ('wall_seconds', 'cpu_seconds', 'iterations')):
        raise ValueError('A timing sample requires wall_seconds, cpu_seconds and iterations')
    result['wall_seconds'] = _seconds(result['wall_seconds'], 'wall_seconds')
    result['cpu_seconds'] = _seconds(result['cpu_seconds'], 'cpu_seconds', zero=True)
    _integer(result['iterations'], 'iterations')
    if 'warmup_iterations' in result:
        _integer(result['warmup_iterations'], 'warmup_iterations', zero=True)
    return result


def _summary(values):
    undefined = sum(value is None for value in values)
    if undefined:
        return {'count': len(values), 'undefined_count': undefined,
                'minimum': None, 'median': None, 'maximum': None, 'mad': None}
    if not all(math.isfinite(value) for value in values):
        raise ValueError('Derived timing statistics overflowed')
    median = statistics.median(values)
    return {'count': len(values), 'undefined_count': 0, 'minimum': min(values),
            'median': median, 'maximum': max(values),
            'mad': statistics.median(abs(value-median) for value in values)}


def summarize_pairs(pairs):
    """Return raw pairs and unfitted descriptive wall/process-CPU statistics.

    ``pairs`` is a nonempty iterable of mappings containing ``reference`` and
    ``candidate`` timing records accepted by :func:`validate_sample`. Members
    of each pair must have equal iterations and equal declared warmup counts.
    Optional ``order`` must contain both canonical labels once; other finite
    JSON pair metadata is retained. No requirement is imposed on the number of
    pairs or a speedup threshold; those are experiment policy.

    Raw elapsed times normalize by the explicit iteration count. Per-pair
    speedup is reference/candidate; reduction percent is
    ``100 * (1-candidate/reference)``. Summaries report min/median/max and median
    absolute deviation (MAD), not confidence intervals or a significance claim.
    If either CPU total in any pair is zero, paired CPU ratio/reduction summary
    fields are ``None`` rather than dropping that pair. Every raw record stays
    in ``pairs``. Output/checksum equality, compiler/hardware comparability,
    callback deadlines, listening acceptance and pass/fail remain caller policy.
    No processes, files, fits, retries, exclusions or concurrent jobs are used.
    Invalid/empty inputs and nonfinite derived ratios raise ``ValueError``.
    """
    try:
        iterator = iter(pairs)
    except TypeError:
        raise ValueError('pairs must be a nonempty iterable') from None
    rows = []
    for index, item in enumerate(iterator):
        if not isinstance(item, Mapping) or 'reference' not in item or 'candidate' not in item:
            raise ValueError('Each timing pair requires reference and candidate samples')
        metadata = _json_copy({key: value for key, value in item.items()
                               if key not in ('reference', 'candidate')})
        if 'order' in metadata and metadata['order'] not in (['reference', 'candidate'], ['candidate', 'reference']):
            raise ValueError('order must name reference and candidate exactly once')
        reference, candidate = (validate_sample(item[key]) for key in ('reference', 'candidate'))
        if reference['iterations'] != candidate['iterations']:
            raise ValueError('Paired samples must measure equal iteration counts')
        if reference.get('warmup_iterations') != candidate.get('warmup_iterations'):
            raise ValueError('Paired samples must declare equal warmup counts')
        derived = {}
        for metric in ('wall', 'cpu'):
            try:
                a, b = (row[metric+'_seconds']/row['iterations'] for row in (reference, candidate))
            except OverflowError:
                raise ValueError('Normalized timing is outside the finite range') from None
            if metric == 'wall' and (a <= 0 or b <= 0):
                raise ValueError('Normalized wall time must remain positive')
            speedup = a/b if a > 0 and b > 0 else None
            reduction = 100*(1-b/a) if a > 0 and b > 0 else None
            values = [a, b] + [value for value in (speedup, reduction) if value is not None]
            if not all(math.isfinite(value) for value in values):
                raise ValueError('Derived timing statistics overflowed')
            derived[metric] = {'reference_seconds_per_iteration': a,
                               'candidate_seconds_per_iteration': b,
                               'speedup': speedup, 'reduction_percent': reduction}
        rows.append({'pair_index': index, 'reference': reference, 'candidate': candidate,
                     'metadata': metadata, 'derived': derived})
    if not rows:
        raise ValueError('At least one explicit timing pair is required')
    summaries = {metric: {field: _summary([row['derived'][metric][field] for row in rows])
                         for field in ('reference_seconds_per_iteration', 'candidate_seconds_per_iteration',
                                       'speedup', 'reduction_percent')}
                 for metric in ('wall', 'cpu')}
    return {'schema': 'dsp-lab-paired-timing-v1', 'pair_count': len(rows),
            'normalization': 'raw batch totals divided only by explicit iterations',
            'filtering': 'none', 'statistics': summaries, 'pairs': rows}
