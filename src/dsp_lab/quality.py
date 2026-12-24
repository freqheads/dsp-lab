"""Explicit-support, unfitted residual measurements; NumPy is optional on import."""


def windowed_residual_metrics(reference, candidate, *, supports,
                              normalization_floor, level_floor):
    """Measure residuals independently in exact caller-supplied frame supports.

    ``reference`` and ``candidate`` are equal, nonempty finite real numeric
    arrays shaped (frames, channels). Both are converted separately to float64
    BEFORE candidate-reference subtraction. ``supports`` is a nonempty iterable
    of integer (start, stop) pairs with 0 <= start < stop <= frames. Boolean
    indices are invalid; NumPy integer indices are accepted. Supports may
    overlap, repeat or be out of order, and their exact order/bounds are retained.
    No windows, masks, exclusions, channels, gain, delay or phase are inferred.

    Return a detached JSON-safe dict with one ``supports`` entry per supplied
    support and one ``channels`` entry per channel. For each support/channel:
    ``reference_rms_fs``, ``candidate_rms_fs`` and ``residual_rms_fs`` are linear
    RMS; ``nrms`` is residual RMS / max(reference RMS, normalization_floor).
    ``max_abs_error_fs`` is max(abs(candidate-reference)); its ``*_frame`` is
    the first absolute recording-frame index attaining that maximum, including
    the support's first frame when all residuals are zero. Raw per-signal RMS,
    DC, absolute peak, samples strictly beyond 1 FS, and floored RMS dBFS are
    returned independently. ``level_delta_db`` is candidate minus reference
    floored RMS dBFS; ``peak_increase_fs`` is candidate peak minus reference
    peak; ``residual_dc_fs`` is the mean signed residual. No limiting or
    normalization is applied to input samples. Floors are caller-supplied
    strictly positive finite real scalars, in linear amplitude/sample units.

    Adjacent RESIDUAL differences use right-frame ownership: for each integer
    k in [max(start, 1), stop), measure e[k]-e[k-1], where e=candidate-reference.
    Thus a support starting after frame zero explicitly reads its predecessor
    residual and cannot lose a boundary edge. ``adjacent_start_frame``,
    ``adjacent_stop_frame``, ``adjacent_frames`` and
    ``adjacent_predecessor_frame`` expose that edge support/dependency.
    ``max_adjacent_residual_difference_fs`` and
    ``adjacent_residual_rms_fs`` summarize those edges, not raw audio slopes.
    The maximum's ``*_frame`` is its first right-hand recording frame. A
    support containing only recording frame zero has no edge: both values are
    zero and its maximum frame and predecessor are None.

    All arithmetic/accumulation is float64. RMS and means use peak scaling to
    avoid square/sum overflow and preserve very quiet nonzero values. Invalid
    audio, shapes, supports or floors, or unrepresentable float64 residuals,
    edge differences or ratios raise ValueError; no NaN/infinity is returned.
    NumPy is imported only on use. Inputs are never changed; no audio, array,
    file, plugin, sample-rate policy, reset state or threshold is retained.
    Working storage is O(frames*channels + largest_support*channels); reporting
    costs O(number_of_supports*channels). This is a measurement, not a sonic,
    pitch, spectral, listening, latency or acceptance verdict.
    """
    import math
    import numbers
    import operator
    import numpy as np

    def real_array(value, name):
        try:
            values = np.asarray(value)
            if values.dtype.kind not in 'iuf':
                raise ValueError
            with np.errstate(over='raise', invalid='raise'):
                values = np.asarray(values, dtype=np.float64)
        except (TypeError, ValueError, OverflowError, FloatingPointError) as error:
            raise ValueError(name + ' must be finite real numeric data') from error
        if not np.isfinite(values).all():
            raise ValueError(name + ' must be finite real numeric data')
        return values

    def floor_value(value, name):
        try:
            if isinstance(value, (bool, np.bool_)) or not isinstance(value, numbers.Real):
                raise ValueError
            result = float(value)
        except (TypeError, ValueError, OverflowError) as error:
            raise ValueError(name + ' must be a positive finite real scalar') from error
        if not math.isfinite(result) or result <= 0:
            raise ValueError(name + ' must be a positive finite real scalar')
        return result

    def integer(value):
        try:
            if isinstance(value, (bool, np.bool_)):
                raise TypeError
            return operator.index(value)
        except TypeError as error:
            raise ValueError('supports must contain integer (start, stop) pairs') from error

    def raw(values):
        peak = np.max(np.abs(values), axis=0)
        scale = np.where(peak == 0, 1.0, peak)
        scaled = values / scale
        return (scale * np.sqrt(np.mean(scaled * scaled, axis=0, dtype=np.float64)),
                scale * np.mean(scaled, axis=0, dtype=np.float64), peak)

    reference = real_array(reference, 'reference')
    candidate = real_array(candidate, 'candidate')
    if (reference.ndim != 2 or reference.shape != candidate.shape
            or reference.shape[0] < 1 or reference.shape[1] < 1):
        raise ValueError('Require equal nonempty (frames, channels) audio arrays')
    norm_floor = floor_value(normalization_floor, 'normalization_floor')
    db_floor = floor_value(level_floor, 'level_floor')
    try:
        declared = tuple(supports)
    except TypeError as error:
        raise ValueError('supports must be a nonempty iterable of integer pairs') from error
    if not declared:
        raise ValueError('supports must be a nonempty iterable of integer pairs')
    bounds = []
    for support in declared:
        try:
            pair = tuple(support)
        except TypeError as error:
            raise ValueError('supports must contain integer (start, stop) pairs') from error
        if len(pair) != 2:
            raise ValueError('supports must contain integer (start, stop) pairs')
        start, stop = map(integer, pair)
        if not 0 <= start < stop <= len(reference):
            raise ValueError('Each support must satisfy 0 <= start < stop <= frames')
        bounds.append((start, stop))

    result = {
        'metric': 'windowed_residual_metrics-v1',
        'arithmetic': 'float64_before_subtraction',
        'frames': int(reference.shape[0]),
        'channels': int(reference.shape[1]),
        'normalization_floor': norm_floor,
        'level_floor': db_floor,
        'adjacent_difference_policy': 'right_frame_owned',
        'supports': [],
    }
    try:
        with np.errstate(over='raise', invalid='raise', divide='raise', under='ignore'):
            residual = candidate - reference
            for start, stop in bounds:
                r, c, e = reference[start:stop], candidate[start:stop], residual[start:stop]
                reference_rms, reference_dc, reference_peak = raw(r)
                candidate_rms, candidate_dc, candidate_peak = raw(c)
                error_rms, error_dc, error_peak = raw(e)
                denominator = np.maximum(reference_rms, norm_floor)
                nrms = error_rms / denominator
                reference_level = 20 * np.log10(np.maximum(reference_rms, db_floor))
                candidate_level = 20 * np.log10(np.maximum(candidate_rms, db_floor))
                level_delta = candidate_level - reference_level
                peak_increase = candidate_peak - reference_peak
                worst = start + np.argmax(np.abs(e), axis=0)
                edge_start = max(start, 1)
                edges = residual[edge_start:stop] - residual[edge_start-1:stop-1]
                if len(edges):
                    edge_rms, _, edge_peak = raw(edges)
                    edge_worst = edge_start + np.argmax(np.abs(edges), axis=0)
                else:
                    edge_rms = edge_peak = np.zeros(reference.shape[1], dtype=np.float64)
                    edge_worst = [None] * reference.shape[1]
                measured = {
                    'reference_rms_fs': reference_rms, 'candidate_rms_fs': candidate_rms,
                    'residual_rms_fs': error_rms, 'normalization_denominator_fs': denominator,
                    'nrms': nrms, 'max_abs_error_fs': error_peak,
                    'reference_dc_fs': reference_dc, 'candidate_dc_fs': candidate_dc,
                    'residual_dc_fs': error_dc, 'reference_peak_fs': reference_peak,
                    'candidate_peak_fs': candidate_peak, 'peak_increase_fs': peak_increase,
                    'reference_level_dbfs': reference_level,
                    'candidate_level_dbfs': candidate_level, 'level_delta_db': level_delta,
                    'adjacent_residual_rms_fs': edge_rms,
                    'max_adjacent_residual_difference_fs': edge_peak,
                }
                if not all(np.isfinite(values).all() for values in measured.values()):
                    raise ValueError('Measurements exceed finite float64 analysis range')
                channels = []
                for channel in range(reference.shape[1]):
                    channels.append({
                        'channel': channel,
                        **{key: float(values[channel]) for key, values in measured.items()},
                        'max_abs_error_frame': int(worst[channel]),
                        'max_adjacent_residual_difference_frame': (
                            None if edge_worst[channel] is None else int(edge_worst[channel])),
                        'reference_over_1fs_count': int(np.count_nonzero(np.abs(r[:, channel]) > 1)),
                        'candidate_over_1fs_count': int(np.count_nonzero(np.abs(c[:, channel]) > 1)),
                    })
                result['supports'].append({
                    'start_frame': start, 'stop_frame': stop, 'frames': stop-start,
                    'adjacent_start_frame': edge_start, 'adjacent_stop_frame': stop,
                    'adjacent_frames': stop-edge_start,
                    'adjacent_predecessor_frame': edge_start-1 if len(edges) else None,
                    'channels': channels,
                })
    except (FloatingPointError, OverflowError) as error:
        raise ValueError('Measurements exceed finite float64 analysis range') from error
    return result
