# Exact image-frame reuse

`dsp_lab.images` factors build-time animation frames into a detached base plus
shared transparent patch bitmaps and inclusive frame ranges. It preserves the
dimensions, frame count and every original RGBA byte. It performs no encoding,
compression, quantization or resizing. Export formats, native image registration,
frame selection and control mappings remain with the consumer.

Install the optional dependencies with `python -m pip install '.[images]'` from
a source checkout, or select `[images]` on your pinned DSP Lab requirement.
Importing `dsp_lab.images` itself uses only the standard library; Pillow and
NumPy load when factoring is called.

## API and pixel semantics

```python
factor_opaque_frames(frames, *, max_output_pixels: int, base=None) -> FrameLayers
reconstruct_frame(layers: FrameLayers, index: int) -> PIL.Image.Image
```

`frames` is an iterable containing at least one Pillow `Image.Image`. Every
frame must have mode `RGBA`, positive equal dimensions, and alpha 255 at every
pixel. Channels are the original unsigned 8-bit integer values, including any
antialiased edge colors that have already been blended into the opaque art.
There is no color-profile interpretation, gamma conversion, normalization or
approximate comparison. An explicit `base` must satisfy the same contract and
dimensions; otherwise the first frame is the base.

For each pixel, consecutive equal colors differing from that pixel in the base
form a run. Pixels with the same inclusive `(first, last)` range are grouped
into one minimal bounding box. Group pixels keep their original RGBA bytes;
all holes are exactly `(0, 0, 0, 0)`. A pixel changing between two non-base colors
ends one run and starts the next. Returning to the base ends a run without
emitting a base-colored patch. Disjoint runs remain separate placements.

Identical patch bitmaps are shared globally even when ranges and positions
differ. Equality includes dimensions, support, colors and transparent holes;
hash matches are checked against actual pixels. Assets and placements have a
deterministic order: runs ending earlier first, then runs starting earlier.

The frozen result records contain:

| Record | Fields |
| --- | --- |
| `FramePlacement` | `asset_id`: zero-based asset index; `x`, `y`: integer upper-left pixel offsets; `first`, `last`: inclusive zero-based frame indices |
| `FrameLayers` | `base`: detached Pillow RGBA; `assets`: tuple of detached Pillow RGBA patches; `placements`: tuple of `FramePlacement`; `frame_count`: input count; `output_pixels`: base area plus unique asset areas |

To reconstruct frame `i`, copy the base and source-over every placement whose
`first <= i <= last`. At any pixel in a frame, at most one active patch has
alpha 255. Transparent holes leave the base unchanged; opaque patch pixels
replace it. Consequently source-over integer alpha rounding cannot change a
channel, and `reconstruct_frame` returns the exact input bytes for every frame.
The output is straight-alpha RGBA; a consumer must preserve these pixel and
composition semantics in its renderer.

## Budgets, allocations, ownership and errors

`max_output_pixels` is a **required positive Python `int`**, excluding `bool`.
It bounds `width * height` for the detached base plus the sum of each unique
asset's bounding-box area, including transparent holes. Each stored pixel uses
four channel bytes before Python/Pillow overhead. Placement reuse adds no
bitmap pixels. A unique asset exceeding the remaining budget is rejected
before its transparent bitmap is allocated. The base itself must fit.

The budget prevents unrelated frames from silently producing a quadratic sum
of large bounding boxes. It is an output-pixel limit, not a process-memory
limit. Inputs remain live, temporary pixel/index/mask arrays are proportional
to one frame's area, and frame references plus emitted metadata also occupy
memory. Factoring never creates a complete frame-sequence pixel stack. Bound
input dimensions and frame count separately when processing untrusted or very
large inputs. No particular reduction ratio is promised for arbitrary art.

Input images are read but never modified or closed, and must remain unchanged
by other threads during the call. Output images own detached storage. Although
the records are frozen, Pillow images are mutable: keep result images read-only
to preserve reconstruction. Call `FrameLayers.close()` when finished, or use
the result as a context manager. This closes its base and unique assets and is
safe to repeat. Every separately reconstructed frame belongs to the caller and
must also be closed. Closing the result never closes input or reconstructed
images. After closing, Pillow's normal closed-image errors apply.

Invalid image/budget/index types raise `TypeError`. Empty inputs, non-RGBA,
nonopaque, zero-size or mismatched images, and an exceeded output budget raise
`ValueError`. Reconstruction requires an unmodified result and a Python `int`
index; `bool` is rejected, and out-of-range indices raise `IndexError`. Missing
dependencies raise `ImportError`; allocation failures raise `MemoryError`.
On failure, newly created output images are closed before the error propagates.
There is no file I/O, hidden cache, global image ownership or cleanup of caller
files. Saving/exporting a returned image is an explicit consumer operation.

## Runnable example

```python
from contextlib import ExitStack
from PIL import Image
from dsp_lab.images import factor_opaque_frames, reconstruct_frame

with ExitStack() as owned:
    base = owned.enter_context(Image.new('RGBA', (12, 5), (20, 24, 30, 255)))
    frames = []
    for count in range(8):
        frame = owned.enter_context(base.copy())
        for x in range(count):
            frame.putpixel((2 + x, 2), (200, 90, 25, 255))
        frames.append(frame)
    with factor_opaque_frames(frames, base=base, max_output_pixels=100) as layers:
        assert layers.output_pixels == 12 * 5 + 7
        assert len(layers.assets) == 1  # One 1x1 bitmap at seven placements.
        for index, source in enumerate(frames):
            with reconstruct_frame(layers, index) as restored:
                assert restored.tobytes() == source.tobytes()
```

Run `python examples/image_frames.py` for a 64-frame synthetic example requiring
no external art or output directory. Tests reconstruct every frame, including
non-square shapes, transparent holes, multiple colors, disjoint intervals,
deduplication, base endpoints, ownership and budget/error paths.
