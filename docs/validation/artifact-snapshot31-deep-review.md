# Pending deep JSON revision — source only

The reviewed helper, its separate patch and all passed14-test/process/API
receipts remain unchanged. The separate `artifact_snapshot31_deep_regression.py`
is an unexecuted two-case regression draft. Do not import or execute it before
the coordinator's explicit quiet END.

Both fixtures contain600 nested containers plus a small mutable leaf. The test
first requires the ordinary `json.loads` decoder to accept the same text. It
then verifies structure and leaf values with an iterative walk, mutates the
returned leaf, and walks a second returned copy to check isolation. It does not
change `sys.setrecursionlimit` or compare deep containers recursively.

The current `_freeze`/`_thaw` implementation adds Python calls at every level;
generator/comprehension frames can reject decoder-valid nesting, with the exact
boundary depending on Python version and the surrounding call stack. The new
regression must run against that unchanged implementation before a correction.

If reproduced, use a small explicit postorder stack for freezing and thawing.
Keep the current private method names and public API. Each work item contains a
container and an expanded marker. On first visit, schedule that container after
its child containers. On the expanded visit, construct its shallow result from
already converted children. Preserve dict insertion order by iterating original
items when constructing the result. Preserve scalar objects unchanged. Freeze
results into mapping proxies/tuples; thaw into fresh ordinary dicts/lists.

A local map from container identity to its completed result is sufficient:
the decoder produces an acyclic tree, and the root argument keeps every input
node alive until conversion returns. This avoids Python calls per nesting level
while keeping state local to one conversion. No global cache, recursion-limit
change, JSON encode/decode roundtrip, `deepcopy`, altered parser/error policy,
schema change or mutable internal container escape is needed. `read_json`'s
existing failure guard still invalidates a failed conversion. File/hash/version
collection and every existing global provenance function stay unchanged.

After END, first archive and verify the old helper source, old14-test source,
separate API patch, generated API files and finalized passed receipts/logs with
an explicit revision index. Run and retain the bounded regression's actual
outcome against that archived source. Only a reproduced failure justifies the
iterative correction. Retain the failure, then rerun helper/provenance/API checks
under fresh revision-specific receipts. The C++ cache port, headers and prior
kernel evidence stay separate and unchanged. No broad build or device step is
authorized by this draft.
