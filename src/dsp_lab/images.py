"""Exact, build-time factoring of opaque RGBA animation frames.

Pillow and NumPy are imported only when an image operation is called. Install
the ``images`` extra for those operations; importing this module needs neither.
No files are read or written. Control mappings and export formats belong to the
caller. See ``docs/api/images.md`` for the pixel and ownership contract.
"""
from dataclasses import dataclass
import hashlib
import struct
from typing import Any, Iterable, Optional, Tuple


@dataclass(frozen=True)
class FramePlacement:
    """One asset placement, active on inclusive zero-based ``first..last``.

    ``asset_id`` indexes ``FrameLayers.assets``. ``x`` and ``y`` are integer
    pixel offsets from the base's upper-left corner. These frozen records are
    produced by ``factor_opaque_frames``; there are no control/SDK semantics.
    """

    asset_id: int
    x: int
    y: int
    first: int
    last: int


@dataclass(frozen=True)
class FrameLayers:
    """Owned, detached images and frozen records for an opaque frame sequence.

    ``base`` is a Pillow RGBA image; ``assets`` is a tuple of RGBA patch images.
    ``placements`` contains inclusive frame ranges; ``frame_count`` is positive.
    ``output_pixels`` counts base pixels plus each unique asset's bounding-box
    area, including transparent holes. Images remain mutable Pillow objects:
    treat them as read-only to retain exact reconstruction. Inputs are never
    borrowed. The caller owns this result and must ``close()`` it, or use it as
    a context manager. Separately reconstructed images are owned by the caller.
    """

    base: Any
    assets: Tuple[Any, ...]
    placements: Tuple[FramePlacement, ...]
    frame_count: int
    output_pixels: int

    def close(self) -> None:
        """Close the detached base and all unique patch images; safe to repeat.

        Input images and independently reconstructed frames are unaffected.
        Image operations after closing follow Pillow's closed-image errors.
        """
        self.base.close()
        for image in self.assets:
            image.close()

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_value, traceback):
        self.close()


def _image_modules():
    import numpy as np
    from PIL import Image
    return np, Image


def _opaque_pixels(image, name, size, np, Image):
    if not isinstance(image, Image.Image):
        raise TypeError(f'{name} must be a Pillow Image.Image')
    if image.mode != 'RGBA':
        raise ValueError(f'{name} must have mode RGBA (8-bit channels)')
    if image.width < 1 or image.height < 1:
        raise ValueError(f'{name} must have positive width and height')
    if size is not None and image.size != size:
        raise ValueError(f'{name} size {image.size} does not match {size}')
    pixels = np.asarray(image)
    if not np.all(pixels[:, :, 3] == 255):
        raise ValueError(f'{name} must be opaque: every alpha must be 255')
    return pixels


def factor_opaque_frames(frames: Iterable[Any], *, max_output_pixels: int,
                         base: Optional[Any] = None) -> FrameLayers:
    """Factor equal-size opaque Pillow RGBA frames into exact reusable patches.

    ``frames`` must contain at least one positive-size, 8-bit RGBA Pillow image;
    all alpha bytes must be 255. ``base`` is an optional image with the same
    contract and dimensions, defaulting to the first frame. Inputs are read but
    never changed or closed. Output images are detached, owned by the returned
    ``FrameLayers``, and require ``close()`` or context-manager cleanup.

    Each pixel's consecutive run of the same non-base RGBA value contributes
    to the group for inclusive frame indices ``(first, last)``. Every group
    becomes one minimal bounding-box patch with original colors/alpha 255 at
    its pixels and (0, 0, 0, 0) everywhere else. Identical patch bitmaps are
    deduplicated globally, independent of placement/range. Source-over active
    patches onto a fresh base copy reproduces every input byte, with no resize,
    quantization, color-space conversion, alpha approximation or file I/O.

    ``max_output_pixels`` is a required positive Python int (bool rejected).
    It bounds the base area plus unique patch bounding-box areas, including
    transparent holes. A new unique patch is rejected before its bitmap is
    allocated if it would exceed this budget; duplicate placements cost no
    additional output pixels. It is not a total-memory or input-size limit:
    working arrays are O(width * height), plus O(frame_count) input references
    and emitted placement records. There is no full sequence pixel stack.
    The caller must independently bound input dimensions/frame count if needed.

    Raises TypeError for invalid image/budget types, ValueError for empty frames,
    non-RGBA/nonopaque/mismatched images or an exceeded pixel budget. Dependency
    ImportError and allocation MemoryError propagate. On any failure newly
    created output images are closed; caller input ownership is unchanged.
    """
    if type(max_output_pixels) is not int:
        raise TypeError('max_output_pixels must be a positive Python int')
    if max_output_pixels < 1:
        raise ValueError('max_output_pixels must be positive')
    np, Image = _image_modules()
    if isinstance(frames, Image.Image):
        raise TypeError('frames must be an iterable of Pillow images')
    source = tuple(frames)
    if not source:
        raise ValueError('frames must contain at least one image')
    base_source = source[0] if base is None else base
    base_pixels = _opaque_pixels(base_source, 'base', None, np, Image)
    width, height = base_source.size
    output_pixels = width * height
    if output_pixels > max_output_pixels:
        raise ValueError('base exceeds max_output_pixels')
    for index, image in enumerate(source):
        _opaque_pixels(image, f'frames[{index}]', (width, height), np, Image)

    # Keep only current/previous/base pixels, not an F * H * W sequence stack.
    previous = np.asarray(source[0])
    starts = np.full((height, width), -1, dtype=np.int64)
    starts[np.any(previous != base_pixels, axis=2)] = 0
    assets = []
    placements = []
    asset_counts = []
    lookup = {}
    detached_base = None
    try:
        detached_base = base_source.copy()
        for stop in range(1, len(source) + 1):
            current = np.asarray(source[stop]) if stop < len(source) else base_pixels
            changed = np.any(previous != current, axis=2)
            ys, xs = np.nonzero(changed & (starts >= 0))
            firsts = starts[ys, xs]
            order = np.argsort(firsts, kind='stable')
            ys, xs, firsts = ys[order], xs[order], firsts[order]
            boundaries = np.flatnonzero(np.diff(firsts)) + 1
            for indices in np.split(np.arange(len(firsts)), boundaries):
                if len(indices) == 0:
                    continue
                group_y, group_x = ys[indices], xs[indices]
                x, y = int(group_x.min()), int(group_y.min())
                patch_width = int(group_x.max()) - x + 1
                patch_height = int(group_y.max()) - y + 1
                local_x, local_y = group_x - x, group_y - y
                colors = previous[group_y, group_x]
                # Canonical sparse pixels let us deduplicate BEFORE allocating
                # a possibly huge transparent bounding box. Hash collisions are
                # checked against actual asset pixels and support cardinality.
                positions = (local_y.astype(np.uint64) * patch_width
                             + local_x.astype(np.uint64)).astype('<u8', copy=False)
                digest = hashlib.sha256(struct.pack('<QQ', patch_width, patch_height))
                digest.update(positions.tobytes())
                digest.update(colors.tobytes())
                key = digest.digest()
                asset_id = None
                for candidate in lookup.get(key, ()):
                    image = assets[candidate]
                    if (image.size == (patch_width, patch_height)
                            and asset_counts[candidate] == len(indices)
                            and np.array_equal(np.asarray(image)[local_y, local_x], colors)):
                        asset_id = candidate
                        break
                if asset_id is None:
                    area = patch_width * patch_height
                    if output_pixels + area > max_output_pixels:
                        raise ValueError('unique patch exceeds max_output_pixels')
                    pixels = np.zeros((patch_height, patch_width, 4), dtype=np.uint8)
                    pixels[local_y, local_x] = colors
                    # frombytes owns its storage; no mutable NumPy buffer is
                    # shared with output images or retained across iterations.
                    image = Image.frombytes('RGBA', (patch_width, patch_height), pixels.tobytes())
                    asset_id = len(assets)
                    assets.append(image)
                    asset_counts.append(len(indices))
                    lookup.setdefault(key, []).append(asset_id)
                    output_pixels += area
                placements.append(FramePlacement(asset_id, x, y, int(firsts[indices[0]]), stop - 1))
            starts[changed] = -1
            starts[changed & np.any(current != base_pixels, axis=2)] = stop
            previous = current
        return FrameLayers(detached_base, tuple(assets), tuple(placements),
                           len(source), output_pixels)
    except BaseException:
        if detached_base is not None:
            detached_base.close()
        for image in assets:
            image.close()
        raise


def reconstruct_frame(layers: FrameLayers, index: int) -> Any:
    """Return an owned Pillow RGBA reconstruction at zero-based ``index``.

    ``layers`` must be an unmodified, open result of ``factor_opaque_frames``.
    Active inclusive-range patches are composited source-over onto a detached
    base copy. Patch alpha is only 0 or 255, so each output channel is exactly
    the base byte or original patch byte; integer alpha rounding is irrelevant.
    No files are accessed. The caller must close the returned image.

    Raises TypeError for non-FrameLayers input or a non-Python-int/bool index,
    IndexError for an index outside ``0..frame_count-1``, and Pillow's ValueError
    for closed images. Failed composition closes its new result before raising.
    """
    if not isinstance(layers, FrameLayers):
        raise TypeError('layers must be a FrameLayers result')
    if type(index) is not int:
        raise TypeError('index must be a Python int')
    if not 0 <= index < layers.frame_count:
        raise IndexError('frame index outside 0..frame_count-1')
    result = layers.base.copy()
    try:
        for placement in layers.placements:
            if placement.first <= index <= placement.last:
                result.alpha_composite(layers.assets[placement.asset_id],
                                       (placement.x, placement.y))
        return result
    except BaseException:
        result.close()
        raise
