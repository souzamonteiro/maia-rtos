#!/usr/bin/env python3
"""Check whether the final DMA pixels track the scene (UQ-031 evidence).

Input: raw RGB565 frames captured while a monitor shows different full-screen
stimuli, given as LABEL=PATH (e.g. red=r0.rgb565 blue=b0.rgb565 red=r1.rgb565).
For each frame the last N pixels (the final DMA bytes) are compared with the
preceding M pixels of the last row. Between consecutive stimuli the tail's
colour change must follow the neighbours' change; a tail that stays constant
or equals a known fill pattern while the neighbours change is flagged.

A positive result is evidence that the final block carries scene data. It
does not explain the DMA counter or prove safe channel reuse.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import camframe  # noqa: E402


def _parse_item(item: str) -> tuple[str, Path]:
    label, sep, path = item.partition("=")
    if not sep or not label or not path:
        raise ValueError(f"expected LABEL=PATH, got {item!r}")
    return label, Path(path)


def frame_stats(pixels: np.ndarray, tail: int, neighbours: int,
                fill: int | None) -> dict:
    flat = pixels.reshape(-1)
    last_row = pixels[-1]
    if tail < 1 or neighbours < 1 or tail + neighbours > last_row.shape[0]:
        raise ValueError("tail/neighbour pixel counts out of range")
    t = camframe.to_rgb888(flat[-tail:])
    n = camframe.to_rgb888(last_row[-(tail + neighbours):-tail])
    return {
        "tail_raw_hex": [f"{int(v):04X}" for v in flat[-tail:]],
        "tail_mean_rgb": t.mean(axis=0).tolist(),
        "neighbour_mean_rgb": n.mean(axis=0).tolist(),
        "neighbour_std_rgb": n.std(axis=0).tolist(),
        "tail_to_neighbour_distance": float(
            np.linalg.norm(t.mean(axis=0) - n.mean(axis=0))),
        "tail_equals_fill": fill is not None and bool(
            (flat[-tail:] == fill).all()),
    }


def analyze(items, width, height, byteorder, tail, neighbours,
            min_change, fill=None) -> dict:
    frames = []
    for label, path in items:
        px = camframe.load_rgb565(path, width, height, byteorder)
        stats = frame_stats(px, tail, neighbours, fill)
        stats.update(label=label, path=str(path))
        frames.append(stats)
    transitions = []
    for prev, cur in zip(frames, frames[1:]):
        if prev["label"] == cur["label"]:
            continue
        dn = np.subtract(cur["neighbour_mean_rgb"], prev["neighbour_mean_rgb"])
        dt = np.subtract(cur["tail_mean_rgb"], prev["tail_mean_rgb"])
        n_norm, t_norm = float(np.linalg.norm(dn)), float(np.linalg.norm(dt))
        cos = None if n_norm == 0 or t_norm == 0 else float(
            dn @ dt / (n_norm * t_norm))
        stimulus_changed = n_norm >= min_change
        tracks = (stimulus_changed and cos is not None and cos >= 0.8 and
                  0.5 * n_norm <= t_norm <= 2.0 * n_norm)
        transitions.append({
            "from": prev["label"], "to": cur["label"],
            "neighbour_change": n_norm, "tail_change": t_norm,
            "cosine": cos, "stimulus_changed": stimulus_changed,
            "tail_tracks": bool(tracks),
        })
    effective = [t for t in transitions if t["stimulus_changed"]]
    if any(f["tail_equals_fill"] for f in frames):
        verdict = "TAIL_NOT_TRACKING"
    elif not effective:
        verdict = "INCONCLUSIVE"
    elif all(t["tail_tracks"] for t in effective):
        verdict = "TAIL_TRACKS_SCENE"
    else:
        verdict = "TAIL_NOT_TRACKING"
    return {"tail_pixels": tail, "neighbour_pixels": neighbours,
            "min_change": min_change, "frames": frames,
            "transitions": transitions, "verdict": verdict}


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("frames", nargs="+", help="LABEL=PATH, in capture order")
    ap.add_argument("--width", type=int, default=camframe.DEFAULT_WIDTH)
    ap.add_argument("--height", type=int, default=camframe.DEFAULT_HEIGHT)
    ap.add_argument("--byteorder", choices=("little", "big"), default="little")
    ap.add_argument("--tail-pixels", type=int, default=4)
    ap.add_argument("--neighbour-pixels", type=int, default=64)
    ap.add_argument("--min-change", type=float, default=20.0,
                    help="minimum neighbour RGB change (0..255 scale) for a\n"
                         "transition to count as a stimulus change")
    ap.add_argument("--fill", type=lambda s: int(s, 16),
                    help="pre-capture fill RGB565 value in hex, e.g. F81F")
    ap.add_argument("--out", type=Path)
    args = ap.parse_args(argv)
    try:
        items = [_parse_item(x) for x in args.frames]
        report = analyze(items, args.width, args.height, args.byteorder,
                         args.tail_pixels, args.neighbour_pixels,
                         args.min_change, args.fill)
    except (OSError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    text = json.dumps(report, indent=2)
    if args.out:
        args.out.write_text(text + "\n")
    else:
        print(text)
    return 0 if report["verdict"] == "TAIL_TRACKS_SCENE" else 1


if __name__ == "__main__":
    sys.exit(main())
