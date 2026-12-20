"""Schema-neutral numeric trace comparison; callers choose fields and tolerances."""
import json
import math
from pathlib import Path


def read_jsonl_trace(path):
    """Read nonempty JSON-object lines; field meanings remain part of the caller's schema."""
    records = []
    for line in Path(path).read_text().splitlines():
        if not line.strip():
            continue
        record = json.loads(line)
        if not isinstance(record, dict):
            raise ValueError('Trace records must be JSON objects')
        records.append(record)
    return records


def compare_traces(reference, candidate, *, fields, atol=0., rtol=0., max_differences=20):
    """Compare selected numeric fields at matching record indices.

    Defaults compare integer/register words exactly, without float conversion.
    Nonzero atol/rtol explicitly enable approximate comparison. Missing fields,
    nonfinite values and unequal record counts are errors, not skipped records.
    """
    if len(reference) != len(candidate):
        raise ValueError('Trace record counts differ')
    fields = tuple(fields)
    if (not fields or len(fields) != len(set(fields)) or not math.isfinite(atol)
            or not math.isfinite(rtol) or atol < 0 or rtol < 0 or max_differences < 0):
        raise ValueError('Invalid fields, tolerances or difference limit')
    differences = []
    mismatch_count = 0
    for index, (expected, actual) in enumerate(zip(reference, candidate)):
        for field in fields:
            if field not in expected or field not in actual:
                raise ValueError('Missing trace field: ' + field)
            left, right = expected[field], actual[field]
            if (not isinstance(left, (int, float)) or not isinstance(right, (int, float))
                    or not math.isfinite(left) or not math.isfinite(right)):
                raise ValueError('Trace fields must be finite numeric values')
            equal = left == right
            if not equal and (atol or rtol):
                equal = math.isclose(left, right, abs_tol=atol, rel_tol=rtol)
            if not equal:
                mismatch_count += 1
                if len(differences) < max_differences:
                    differences.append({'record': index, 'field': field, 'reference': left, 'candidate': right})
    return {'records': len(reference), 'fields': list(fields),
            'compared_values': len(reference) * len(fields), 'mismatch_count': mismatch_count,
            'matched': mismatch_count == 0, 'atol': atol, 'rtol': rtol, 'differences': differences}
