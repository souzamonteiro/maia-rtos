"""Summarize one Tab5 Studio recording and its playback from camera status."""
import argparse
import re
import sys

RECORD_FPS = 15
PREVIEW_FPS = 29


def counters(lines, label, required, optional=()):
    rows = [s for s in lines if s.startswith(label + " ")]
    if len(rows) != 1:
        raise ValueError(f"expected one {label} line, found {len(rows)}")
    fields = {}
    for key, value in re.findall(r"\b(\w+)=(\S+)", rows[0]):
        if key in required or key in optional:
            if key in fields or not value.isdecimal():
                raise ValueError(f"invalid {label} field {key}")
            fields[key] = int(value)
    if required - fields.keys():
        raise ValueError(f"incomplete {label} counters")
    return fields


def report(text):
    lines = [s.strip() for s in text.splitlines()]
    common = {"n", "ms", "src_us"}
    rec = counters(lines, "Record", common)
    play = counters(lines, "Play", common)
    csi = counters(lines, "CSI", {"done", "rearm", "dropped", "fault"}, {"short", "ahead"})
    n, ms, period = rec["n"], rec["ms"], rec["src_us"]
    if n < 2 or not ms or not period or not play["ms"]:
        raise ValueError("need at least two frames and positive timings")
    if csi["fault"] or csi["done"] != csi["rearm"] + 1 or csi["done"] != n + csi["dropped"]:
        raise ValueError("CSI fault or inconsistent capture counts")
    if play["n"] != n or play["src_us"] != period:
        raise ValueError("playback frame count or source period differs from recording")

    result = {}
    if "short" in csi:
        if csi["short"] > csi["dropped"] or 2 * csi["short"] >= csi["done"]:
            raise ValueError("inconsistent isolated CSI discards")
        result["incomplete_frames"] = csi["short"]
    if "ahead" in csi:
        rows = csi["ahead"]
        if rows % 8 or rows > 360 * (n - 1):
            raise ValueError("invalid number of rows packed during storage")
        result["rows_prepared_per_transition"] = rows / (n - 1)
    if any(s.startswith("IRQ ") for s in lines):
        preview = counters(lines, "IRQ", {"views", "ms", "fault"})
        if preview["fault"] or not preview["ms"] or not preview["views"]:
            raise ValueError("invalid preview session")
        result["preview_fps"] = preview["views"] * 1000 / preview["ms"]
        result["preview_reference_fps"] = PREVIEW_FPS

    # The first frame is scheduled immediately. Finishing the last display
    # and closing the file add time beyond its scheduled start.
    result.update(
        saved_frames=n,
        recording_ms=ms,
        saved_fps=n * 1000 / ms,
        avi_fps=1_000_000 / period,
        playback_ms=play["ms"],
        playback_minus_last_deadline_ms=play["ms"] - (n - 1) * period / 1000,
        target_fps=RECORD_FPS,
        # Compare before formatting. Allow the nearest whole microsecond
        # in AVI metadata (15 fps rounds to 66667 us).
        clip_average_meets_target=(n * 1000 >= RECORD_FPS * ms and
                                   period <= round(1_000_000 / RECORD_FPS)),
    )
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=argparse.FileType("r"), nargs="?", default=sys.stdin)
    args = parser.parse_args()
    try:
        result = report(args.log.read())
    except ValueError as exc:
        parser.error(str(exc))
    for key, value in result.items():
        print(f"{key}={value:.3f}" if isinstance(value, float) else f"{key}={value}")
    return 0 if result["clip_average_meets_target"] else 1


if __name__ == "__main__":
    sys.exit(main())
