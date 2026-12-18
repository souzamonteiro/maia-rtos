#!/usr/bin/env python3
"""Decodes the native JPEG encoder fixtures with independent decoders."""
import math
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    print("SKIP: Pillow not available")
    sys.exit(77)


def load_rgb565(path, width, height):
    data = path.read_bytes()
    assert len(data) == width * height * 2, (path, len(data))
    pixels = []
    for i in range(0, len(data), 2):
        v = data[i] | (data[i + 1] << 8)
        r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
        pixels.append(((r << 3) | (r >> 2), (g << 2) | (g >> 4),
                       (b << 3) | (b >> 2)))
    return pixels


def psnr(a, b):
    mse = sum((x - y) ** 2 for x, y in zip(a, b)) / len(a)
    return float("inf") if mse == 0 else 10 * math.log10(255 * 255 / mse)


def luma(rgb):
    return [0.299 * r + 0.587 * g + 0.114 * b for r, g, b in rgb]


def main():
    tool = sys.argv[1]
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        subprocess.run([tool, tmp], check=True)
        cases = {
            "bars_q85": (1280, 720, 30.0, "rgb"),
            "red_q85": (64, 48, 40.0, "rgb"),
            "green_q85": (64, 48, 40.0, "rgb"),
            "blue_q85": (64, 48, 40.0, "rgb"),
            "awb_q85": (64, 48, 38.0, "rgb"),
            "noise_q100": (37, 23, 38.0, "luma"),
            "noise_q10": (37, 23, 0.0, "luma"),
        }
        djpeg = shutil.which("djpeg")
        for name, (width, height, minimum, metric) in cases.items():
            jpg = out / f"{name}.jpg"
            if djpeg:
                result = subprocess.run([djpeg, "-outfile", "/dev/null", jpg],
                                        capture_output=True, text=True)
                assert result.returncode == 0 and not result.stderr, (
                    name, result.stderr)
            with Image.open(jpg) as image:
                assert image.format == "JPEG" and image.size == (width, height)
                decoded = list(image.convert("RGB").getdata())
            source = load_rgb565(out / f"{name}.rgb565", width, height)
            if metric == "rgb":
                flat_s = [c for p in source for c in p]
                flat_d = [c for p in decoded for c in p]
                score = psnr(flat_s, flat_d)
            else:
                score = psnr(luma(source), luma(decoded))
            print(f"{name}: {metric} PSNR {score:.2f} dB (min {minimum})")
            assert score >= minimum, name
        return 0


if __name__ == "__main__":
    sys.exit(main())
