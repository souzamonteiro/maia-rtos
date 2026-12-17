"""Shared RGB565 frame loading and comparison metrics for the camera suite.

Frames are raw, unrotated camera buffers as written by the DMA: row-major,
RGB565, little-endian by default, 1280x720 for the current SC2356/ISP path.
Comparisons must happen on these buffers, before LCD rotation or display.
"""

from __future__ import annotations

from pathlib import Path

import numpy as np

DEFAULT_WIDTH = 1280
DEFAULT_HEIGHT = 720
_SSIM_BLOCK = 8
_SSIM_C1 = (0.01 * 255.0) ** 2
_SSIM_C2 = (0.03 * 255.0) ** 2


def load_rgb565(path: str | Path, width: int = DEFAULT_WIDTH,
                height: int = DEFAULT_HEIGHT,
                byteorder: str = "little") -> np.ndarray:
    """Return a (height, width) uint16 array; reject any size mismatch."""
    if byteorder not in ("little", "big"):
        raise ValueError(f"byteorder must be little or big, got {byteorder!r}")
    raw = Path(path).read_bytes()
    expected = width * height * 2
    if len(raw) != expected:
        raise ValueError(
            f"{path}: {len(raw)} bytes, expected {expected} for "
            f"{width}x{height} RGB565")
    dtype = "<u2" if byteorder == "little" else ">u2"
    return np.frombuffer(raw, dtype=dtype).reshape(height, width)


def to_rgb888(pixels: np.ndarray) -> np.ndarray:
    """Expand RGB565 to float RGB in 0..255, shape (..., 3)."""
    p = pixels.astype(np.uint32)
    r = ((p >> 11) & 0x1F) * (255.0 / 31.0)
    g = ((p >> 5) & 0x3F) * (255.0 / 63.0)
    b = (p & 0x1F) * (255.0 / 31.0)
    return np.stack([r, g, b], axis=-1)


def luminance(rgb: np.ndarray) -> np.ndarray:
    return rgb[..., 0] * 0.299 + rgb[..., 1] * 0.587 + rgb[..., 2] * 0.114


def ssim(a_rgb: np.ndarray, b_rgb: np.ndarray) -> float:
    """Mean SSIM on luminance over non-overlapping 8x8 uniform windows."""
    ya, yb = luminance(a_rgb), luminance(b_rgb)
    h = ya.shape[0] - ya.shape[0] % _SSIM_BLOCK
    w = ya.shape[1] - ya.shape[1] % _SSIM_BLOCK
    shape = (h // _SSIM_BLOCK, _SSIM_BLOCK, w // _SSIM_BLOCK, _SSIM_BLOCK)
    xa = ya[:h, :w].reshape(shape)
    xb = yb[:h, :w].reshape(shape)
    ma, mb = xa.mean(axis=(1, 3)), xb.mean(axis=(1, 3))
    va = xa.var(axis=(1, 3))
    vb = xb.var(axis=(1, 3))
    cov = (xa * xb).mean(axis=(1, 3)) - ma * mb
    num = (2 * ma * mb + _SSIM_C1) * (2 * cov + _SSIM_C2)
    den = (ma * ma + mb * mb + _SSIM_C1) * (va + vb + _SSIM_C2)
    return float((num / den).mean())


def compare(a: np.ndarray, b: np.ndarray, tail_pixels: int = 4,
            hist_bins: int = 32) -> dict:
    """Compare two RGB565 frames of equal shape; values on the 0..255 scale."""
    if a.shape != b.shape:
        raise ValueError(f"shape mismatch {a.shape} vs {b.shape}")
    ar, br = to_rgb888(a), to_rgb888(b)
    diff = np.abs(ar - br)
    mse = float((diff ** 2).mean())
    flat_a = ar.reshape(-1, 3)
    flat_b = br.reshape(-1, 3)
    tail = np.abs(flat_a[-tail_pixels:] - flat_b[-tail_pixels:])
    hist = {}
    for i, name in enumerate("rgb"):
        ha, _ = np.histogram(flat_a[:, i], bins=hist_bins, range=(0, 256))
        hb, _ = np.histogram(flat_b[:, i], bins=hist_bins, range=(0, 256))
        hist[name] = float(np.abs(ha - hb).sum() / (2.0 * flat_a.shape[0]))
    per_pixel = diff.mean(axis=-1)
    return {
        "mae": float(diff.mean()),
        "rmse": mse ** 0.5,
        "psnr_db": None if mse == 0 else float(10 * np.log10(255.0 ** 2 / mse)),
        "ssim": ssim(ar, br),
        "histogram_distance": hist,
        "row_mae": per_pixel.mean(axis=1).tolist(),
        "column_mae": per_pixel.mean(axis=0).tolist(),
        "tail_pixels": tail_pixels,
        "tail_mae": float(tail.mean()),
        "raw_exact_pixels": int((a == b).sum()),
    }


def diff_map(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    """Per-pixel mean absolute RGB difference as uint8 (0..255)."""
    d = np.abs(to_rgb888(a) - to_rgb888(b)).mean(axis=-1)
    return np.clip(np.rint(d), 0, 255).astype(np.uint8)


def write_pgm(path: str | Path, image: np.ndarray) -> None:
    """Write an 8-bit grayscale image as binary PGM (no external deps)."""
    h, w = image.shape
    Path(path).write_bytes(f"P5\n{w} {h}\n255\n".encode() + image.tobytes())
