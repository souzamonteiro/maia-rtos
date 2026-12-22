"""Compare row spacing and color responses in CRC-checked native frames."""
import argparse
import json
from pathlib import Path
import zlib

import numpy as np

from camframe import DEFAULT_HEIGHT, DEFAULT_WIDTH


def read_checked(path):
    data = path.read_bytes()
    if len(data) != DEFAULT_WIDTH * DEFAULT_HEIGHT * 2:
        raise ValueError(f"Unexpected frame size for {path}")
    crc = f"{zlib.crc32(data):08x}"
    if path.with_suffix(".crc").read_text().strip().lower() != crc:
        raise ValueError(f"CRC mismatch for {path}")
    return np.frombuffer(data, dtype="<u2"), crc


def channels(words):
    return np.stack((words >> 11, (words >> 5) & 63, words & 31)).astype(
        np.float32) / np.array([31, 63, 31], dtype=np.float32)[:, None]


def row_spacing(rgb, width, radius=8):
    """Compare the same source positions for every candidate pixel lag."""
    n = rgb.shape[1] - width - radius
    if radius < 1 or width <= radius or n <= 0:
        raise ValueError("Invalid row search range")
    errors = {}
    for lag in range(width - radius, width + radius + 1):
        diff = rgb[:, :n] - rgb[:, lag:lag+n]
        errors[2 * lag] = float(np.abs(diff).mean(dtype=np.float64))
    best, second = sorted(errors, key=errors.get)[:2]
    return dict(best_bytes=best if errors[best] < errors[second] else None,
                best_mae=errors[best], next_mae=errors[second])


def analyze(path):
    words, crc = read_checked(path)
    rgb = channels(words)
    swaps = channels(words.byteswap())
    # Position of the largest mean adjacent-pixel jump modulo the nominal row.
    jumps = np.abs(np.diff(rgb, axis=1))[:, : -DEFAULT_WIDTH + 1]
    edges = jumps.reshape(3, -1, DEFAULT_WIDTH).mean(axis=(0, 1), dtype=np.float64)
    return dict(crc=crc, spacing=row_spacing(rgb, DEFAULT_WIDTH),
                edge_after_pixel=int(edges.argmax()) if np.sum(edges == edges.max()) == 1 else None,
                rgb=rgb.mean(axis=1, dtype=np.float64).tolist(),
                swapped_rgb=swaps.mean(axis=1, dtype=np.float64).tolist(),
                high_bit_pixels=int(np.count_nonzero(words >> 15)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path, nargs="+")
    print(json.dumps([dict(file=p.name, **analyze(p)) for p in parser.parse_args().frames],
                     indent=2))
