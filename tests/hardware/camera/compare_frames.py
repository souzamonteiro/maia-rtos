#!/usr/bin/env python3
"""Compare raw RGB565 captures: A x A, B x B controls and A x B.

A is the reference (golden) firmware, B is MaiaRTOS. Within-group pairs use
consecutive captures; the cross-group comparison pairs A[i] with B[i]. The
controls give the sensor's natural variation; A x B is only meaningful
relative to them. The report never declares a driver correct.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import camframe  # noqa: E402

_SCALARS = ("mae", "rmse", "ssim", "tail_mae")


def _pairs(xs, ys=None):
    if ys is None:
        return list(zip(xs, xs[1:]))
    return list(zip(xs, ys))


def _summary(results: list[dict]) -> dict:
    if not results:
        return {"pairs": 0}
    out = {"pairs": len(results)}
    for key in _SCALARS:
        vals = np.array([r[key] for r in results], dtype=float)
        out[key] = {"mean": float(vals.mean()), "max": float(vals.max()),
                    "min": float(vals.min())}
    psnr = [r["psnr_db"] for r in results if r["psnr_db"] is not None]
    out["psnr_db_min"] = min(psnr) if psnr else None
    rows = np.array([r["row_mae"] for r in results]).mean(axis=0)
    cols = np.array([r["column_mae"] for r in results]).mean(axis=0)
    out["worst_rows"] = [int(i) for i in np.argsort(rows)[::-1][:8]]
    out["worst_columns"] = [int(i) for i in np.argsort(cols)[::-1][:8]]
    out["last_row_mae"] = float(rows[-1])
    out["histogram_distance_max"] = max(
        max(r["histogram_distance"].values()) for r in results)
    return out


def run(a_paths, b_paths, width, height, byteorder, tail_pixels,
        diff_dir=None) -> dict:
    a = [camframe.load_rgb565(p, width, height, byteorder) for p in a_paths]
    b = [camframe.load_rgb565(p, width, height, byteorder) for p in b_paths]
    groups = {"AxA": _pairs(a), "BxB": _pairs(b), "AxB": _pairs(a, b)}
    report = {"width": width, "height": height, "byteorder": byteorder,
              "a_files": [str(p) for p in a_paths],
              "b_files": [str(p) for p in b_paths], "groups": {}}
    for name, pairs in groups.items():
        report["groups"][name] = _summary(
            [camframe.compare(x, y, tail_pixels) for x, y in pairs])
    controls = [report["groups"][g]["mae"]["max"]
                for g in ("AxA", "BxB") if report["groups"][g]["pairs"]]
    cross = report["groups"]["AxB"]
    if controls and cross["pairs"]:
        bound = max(controls)
        report["control_mae_bound"] = bound
        report["axb_mae_exceeds_controls"] = cross["mae"]["mean"] > bound
    else:
        report["control_mae_bound"] = None
        report["axb_mae_exceeds_controls"] = None
    if diff_dir is not None and a and b:
        Path(diff_dir).mkdir(parents=True, exist_ok=True)
        stack = np.stack([camframe.diff_map(x, y) for x, y in zip(a, b)])
        camframe.write_pgm(Path(diff_dir) / "axb_mean_diff.pgm",
                           stack.mean(axis=0).astype(np.uint8))
    return report


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--a", nargs="+", required=True, type=Path,
                    help="reference firmware raw RGB565 frames")
    ap.add_argument("--b", nargs="+", required=True, type=Path,
                    help="MaiaRTOS raw RGB565 frames")
    ap.add_argument("--width", type=int, default=camframe.DEFAULT_WIDTH)
    ap.add_argument("--height", type=int, default=camframe.DEFAULT_HEIGHT)
    ap.add_argument("--byteorder", choices=("little", "big"), default="little")
    ap.add_argument("--tail-pixels", type=int, default=4)
    ap.add_argument("--diff-dir", type=Path)
    ap.add_argument("--out", type=Path, help="JSON report path (default stdout)")
    args = ap.parse_args(argv)
    try:
        report = run(args.a, args.b, args.width, args.height, args.byteorder,
                     args.tail_pixels, args.diff_dir)
    except (OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    text = json.dumps(report, indent=2)
    if args.out:
        args.out.write_text(text + "\n")
    else:
        print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
