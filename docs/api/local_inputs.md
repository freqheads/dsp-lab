# Qualified local inputs and completed tar archives

`dsp_lab.paths` and `dsp_lab.tar_io` use only the standard library. They do not
open network connections, parse plugin presets, select campaign policies or
change audio samples. See the [generated reference](../reference.md) for exact
signatures and exceptions and the [runnable example](../../examples/local_inputs.py).

## Paths

`local_path(value, *, exists=True, linux_filesystems=(...))` returns an absolute
lexical `Path`. It rejects relative paths, traversal, URI/UNC/backslash spelling
and symlink components, including dangling symlinks. On macOS `/bin/df -P` must
report a `/dev/` device. Linux chooses the deepest matching mount in
`/proc/self/mountinfo` and checks its filesystem against the caller's allowlist.
The default includes ext2/3/4, xfs, btrfs, tmpfs, overlay, zfs and ramfs. Unknown
platforms and filesystems fail closed. This filesystem classification is a
locality heuristic, not authorization or a general filesystem security proof.

With `exists=False`, missing leaves/parents are accepted after qualifying the
closest existing ancestor; an existing target is also accepted. Check freshness
separately. `relative_path(root, value, *, exists=True, linux_filesystems=(...))`
qualifies the existing root, rejects empty/dot/traversal components in a strict
POSIX relative string and qualifies the joined target with the supplied policy.
Ordinary filesystem and subprocess exceptions propagate; rejected input raises
`ValueError`. No path is resolved to silently remove a rejected component.

These are read-only preflight checks, not a sandbox against concurrent mount,
symlink or directory replacement. Callers must own/trust input and output
parents during use. Device access policy, receipt schemas, closure checks and
allowed namespaces remain in consuming adapters.

## Plain tar inspection and extraction

`inspect_plain_tar(path, *, max_regular_bytes, prefix=(), allowed_members=None,
select_extensions=None, expected_regular_bytes=None, expected_regular_files=None,
case_sensitive=False, destination=None)` holds one read-only plain-tar descriptor
through complete validation and optional selected extraction.

- `prefix` explicitly scopes every member and is removed from extracted names.
  `allowed_members` optionally limits exact full names, including directories.
- The byte bound covers every regular file, including unselected files. Optional
  expected byte/file counts require exact equality before any materialization.
- Only regular files/directories are accepted. Names must be relative POSIX
  paths without empty, dot, traversal, backslash or NUL components. Links,
  special files, sparse records, duplicates and (by default) casefold collisions
  reject the complete archive. Plain framing must end with at least two zero
  blocks; truncated payloads and nonzero trailing/concatenated data reject.
- `select_extensions=None` selects every regular file; an iterable selects
  case-insensitive suffixes. Empty selection is permitted.
- `destination=None` performs inspection only. Otherwise the target must be new,
  have an existing trusted parent, and have no symlink ancestor. The target is
  created only after every member and count has passed. Exclusive file creation
  and bounded streaming avoid overwriting files or loading payloads into RAM.
  On failure/interruption only this call's newly created target is removed.
  Cleanup errors propagate; callers must report any remaining owned directory.
- Result metadata contains total regular bytes/files, selected count, and one
  member row per regular file in archive order. Each row contains full `name`,
  stripped `relative_path`, `bytes`, `selected`; extracted rows also have SHA256.
  Directory headers are validated but omitted. No receipt schema is imposed.

Memory is proportional to archive metadata. The caller sets resource bounds and
owns the original archive, which is never removed or rewritten. Use
`paths.local_path` separately if filesystem locality is required. These APIs
require trusted, stable parents and do not claim concurrent-attacker isolation.

This capability is additive: `archive.validate_capture_archive` retains its
capture-manifest semantics, and no metric, signal, runtime header or historical
capture policy changes. Migrating consumers retain their schema/identity rules;
compare staged bytes and receipt metadata under frozen fixtures, and declare
stricter rejection of malformed/hidden concatenated archives explicitly.
