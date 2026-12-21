#!/usr/bin/env python3
"""Reuse exact synthetic animation pixels; no image files are read or written."""
from contextlib import ExitStack
import json

from PIL import Image

from dsp_lab.images import factor_opaque_frames, reconstruct_frame


def main():
    with ExitStack() as owned:
        base = owned.enter_context(Image.new('RGBA', (129, 33), (22, 24, 30, 255)))
        frames = []
        for count in range(64):
            frame = owned.enter_context(base.copy())
            for x in range(count):
                for y, color in ((15, (92, 53, 34, 255)),
                                 (16, (221, 101, 28, 255)),
                                 (17, (75, 46, 33, 255))):
                    frame.putpixel((2 + x, y), color)
            frames.append(frame)
        with factor_opaque_frames(frames, base=base, max_output_pixels=5000) as layers:
            for index, source in enumerate(frames):
                with reconstruct_frame(layers, index) as restored:
                    assert restored.tobytes() == source.tobytes()
            print(json.dumps({'frames': layers.frame_count,
                              'unique_assets': len(layers.assets),
                              'placements': len(layers.placements),
                              'original_pixels': sum(frame.width * frame.height for frame in frames),
                              'output_pixels': layers.output_pixels,
                              'all_frames_exact': True}, sort_keys=True))


if __name__ == '__main__':
    main()
