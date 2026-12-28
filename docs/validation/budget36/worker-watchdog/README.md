# Worker order-test polling correction

Hosted run [51868438496](https://github.com/freqheads/dsp-lab/actions/runs/51868438496) failed the macOS worker order test at its five-second watchdog. The raw failed job is retained in ../ci-history. The runtime and all numerical/deadline acceptance policies are unchanged.

The original control predicate transfers at most one response then sleeps for each poll. Even ideal transport needs at least2,047 sleeps for2,048 payloads. A deliberate3ms polling control necessarily exceeds five seconds; its original-loop run aborts as expected. Batching up to eight bounded submit/receive steps per predicate lets the same3ms polling control complete while retaining every2,048 payload/FIFO/checksum/counter/zero-drop assertion and the identical five-second watchdog. It is not a new callback throughput guarantee.

The fixed contract, three focused Python methods and worker-only CMake test pass. Actual hosted sleep intervals were not traced, so the control demonstrates the test pacing defect without claiming a complete causal reconstruction of the runner. Full local and hosted suites are recorded separately. These control waits never occur in the transport callback API.
