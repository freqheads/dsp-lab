"""Bounded case execution; plugin adapters own case semantics and reports."""
from concurrent.futures import ThreadPoolExecutor, as_completed


def completed_cases(function, cases, jobs=2):
    """Yield results as bounded independent cases finish, propagating worker errors.

    function owns each case's settings, files, and validation. Consumers choose
    IDs, output directories, result ordering, retry/resume policy and summaries.
    Keep benchmark timing separate from concurrently executed workloads.
    """
    if isinstance(jobs, bool) or not isinstance(jobs, int) or jobs < 1:
        raise ValueError('jobs must be a positive integer')
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        futures = [pool.submit(function, case) for case in cases]
        for future in as_completed(futures):
            yield future.result()
