"""Host regression for tests/hardware/camera (synthetic RGB565 frames)."""

import importlib.util
import json
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

try:
    import numpy as np
except ImportError:
    print("SKIP: NumPy unavailable")
    sys.exit(77)

ROOT = Path(__file__).resolve().parents[2]
SUITE = ROOT / "tests/hardware/camera"
sys.path.insert(0, str(SUITE))
import camframe  # noqa: E402
import check_layout  # noqa: E402

W, H = 64, 16
RED, BLUE, FILL = 0xF800, 0x001F, 0xF81F


def frame(value, tail=None):
    px = np.full((H, W), value, dtype="<u2")
    if tail is not None:
        px.reshape(-1)[-4:] = tail
    return px


def write(d, name, px):
    p = Path(d) / name
    p.write_bytes(px.astype("<u2").tobytes())
    return p


def tail(*items, fill=None):
    spec = importlib.util.spec_from_file_location("tail", SUITE / "analyze_dma_tail.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m.analyze(items, W, H, "little", 4, 32, 20.0, fill)["verdict"]


with tempfile.TemporaryDirectory() as d:
    # The spacing search must detect padding, and refuse a tie on flat data.
    for pitch in (W, W+2):
        stripes = np.tile(np.arange(pitch, dtype="<u2"), H)
        assert check_layout.row_spacing(check_layout.channels(stripes), W)["best_bytes"] == pitch*2
    assert check_layout.row_spacing(np.zeros((3, W*H)), W)["best_bytes"] is None
    ramp = np.tile((np.arange(1280, dtype="<u2") // 40) << 11, (720, 1))
    ramp_path = write(d, "ramp.rgb565", ramp)
    crc_path = ramp_path.with_suffix(".crc")
    crc_path.write_text(f"{zlib.crc32(ramp_path.read_bytes()):08x}\n")
    layout = check_layout.analyze(ramp_path)
    assert layout["spacing"]["best_bytes"] == 2560
    assert layout["edge_after_pixel"] == 1279
    assert layout["high_bit_pixels"] > 0
    crc_path.write_text("bad")
    try:
        check_layout.read_checked(ramp_path)
        raise AssertionError("corrupt sidecar accepted")
    except ValueError:
        pass
    r0, b0, r1 = write(d, "r0", frame(RED)), write(d, "b0", frame(BLUE)), write(d, "r1", frame(RED))
    assert tail(("red", r0), ("blue", b0), ("red", r1), fill=FILL) == "TAIL_TRACKS_SCENE"
    stuck = write(d, "stuck", frame(BLUE, tail=RED))
    assert tail(("red", r0), ("blue", stuck)) == "TAIL_NOT_TRACKING"
    filled = write(d, "fill", frame(RED, tail=FILL))
    assert tail(("red", filled), ("blue", b0), fill=FILL) == "TAIL_NOT_TRACKING"
    assert tail(("red", r0), ("red", r1)) == "INCONCLUSIVE"

    big = frame(RED).byteswap()
    assert (camframe.load_rgb565(write(d, "be", big), W, H, "big") == RED).all()
    short = Path(d) / "short"
    short.write_bytes(b"\0" * (W * H * 2 - 2))
    try:
        camframe.load_rgb565(short, W, H)
        raise AssertionError("short frame accepted")
    except ValueError:
        pass

    same = camframe.compare(frame(RED), frame(RED))
    assert same["mae"] == 0 and same["psnr_db"] is None and abs(same["ssim"] - 1) < 1e-9
    shifted = frame(RED)
    shifted[5] = BLUE
    c = camframe.compare(frame(RED), shifted)
    assert int(np.argmax(c["row_mae"])) == 5 and c["tail_mae"] == 0
    assert np.argmax(camframe.diff_map(frame(RED), shifted).sum(axis=1)) == 5

    noisy = []
    rng = np.random.default_rng(1)
    for i in range(3):
        n = frame(0x8410) ^ rng.integers(0, 2, (H, W)).astype("<u2")
        noisy.append(write(d, f"a{i}", n))
    bad = [write(d, f"b{i}", frame(BLUE)) for i in range(3)]
    out = Path(d) / "report.json"
    cmd = [sys.executable, str(SUITE / "compare_frames.py"), "--width", str(W),
           "--height", str(H), "--a", *map(str, noisy), "--b", *map(str, bad),
           "--diff-dir", str(Path(d) / "diff"), "--out", str(out)]
    subprocess.run(cmd, check=True)
    rep = json.loads(out.read_text())
    assert rep["groups"]["AxA"]["pairs"] == 2 and rep["groups"]["AxB"]["pairs"] == 3
    assert rep["axb_mae_exceeds_controls"] is True
    assert (Path(d) / "diff/axb_mean_diff.pgm").read_bytes().startswith(b"P5\n64 16\n255\n")
    cmd[cmd.index("--b") + 1:cmd.index("--diff-dir")] = list(map(str, noisy))
    subprocess.run(cmd, check=True)
    assert json.loads(out.read_text())["axb_mae_exceeds_controls"] is False
    bad_size = subprocess.run(cmd[:cmd.index("--a")] + ["--a", str(short), "--b", str(r0)],
                              capture_output=True)
    assert bad_size.returncode == 2

print("camera validation suite: tail tracking/stuck/fill/inconclusive, size, metrics, controls PASS")
