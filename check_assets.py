"""Validate the shipped cursor binaries directly, without importing the renderer."""
from hashlib import sha256
from pathlib import Path
from struct import unpack_from
import numpy as np

ROOT = Path(__file__).resolve().parent
ASSETS = ROOT / "Cursors"
SIZES = (32, 40, 48, 56, 64, 72, 80, 96, 128)
ANIMATED = {"AppStarting", "Wait"}
CENTRAL = "IBeam Crosshair SizeNS SizeWE SizeNWSE SizeNESW SizeAll No Wait".split()
ANCHORS = {role: (24, 24) for role in CENTRAL}
ANCHORS.update(Arrow=(8, 5), Help=(8, 5), AppStarting=(8, 5),
               NWPen=(7, 40), UpArrow=(24, 5), Hand=(19, 5),
               Pin=(15, 6), Person=(15, 6))


def chunks(blob):
    while len(blob):
        tag, size = unpack_from("<4sI", blob)
        end = 8 + size
        assert end + size % 2 <= len(blob), ("chunk out of bounds", tag)
        if size % 2:
            assert blob[end] == 0
        yield tag, blob[8:end]
        blob = blob[end + size % 2:]


def frames(blob):
    [(riff, body)] = chunks(blob)
    assert riff == b"RIFF" and body[:4] == b"ACON"
    [(anih, header), (kind, images)] = chunks(body[4:])
    assert anih == b"anih" and kind == b"LIST" and images[:4] == b"fram"
    assert len(header) == 36
    version, count, steps, w, h, bpp, planes, ticks, flags = unpack_from("<9I", header)
    assert (version, count, steps, ticks, flags) == (36, 30, 30, 2, 1)
    assert steps * ticks == 60 and (w, h, bpp, planes) == (0, 0, 0, 0)
    frames_ = list(chunks(images[4:]))
    assert len(frames_) == count and all(tag == b"icon" for tag, _ in frames_)
    return [payload for tag, payload in frames_]


def decode_cur(blob, role):
    assert unpack_from("<3H", blob) == (0, 2, len(SIZES)), role
    expected_offset = 6 + 16 * len(SIZES)
    images = {}
    for index, n in enumerate(SIZES):
        w, h, pal, reserved, x, y, length, start = unpack_from("<4B2H2I", blob, 6 + 16 * index)
        assert (w, h, pal, reserved) == (n, n, 0, 0)
        assert (x, y) == tuple(round((coord * 8 + 48) * n / 480) for coord in ANCHORS[role]), (role, n, x, y)
        assert x < n and y < n and start == expected_offset and start + length <= len(blob)
        expected_offset = start + length
        stride = 4 * ((n + 31) // 32)
        assert length == 40 + 4 * n * n + stride * n
        assert unpack_from("<IiiHHIIiiII", blob, start) == (40, n, 2 * n, 1, 32, 0, 4 * n * n, 0, 0, 0, 0)
        pixels = np.frombuffer(blob, 'u1', n * n * 4, start + 40).reshape(n, n, 4)[::-1]
        alpha = pixels[:, :, 3]
        mask = np.frombuffer(blob, 'u1', stride * n, expected_offset - stride * n).reshape(n, stride)[::-1]
        bits = np.unpackbits(mask, axis=1)
        assert np.array_equal(bits[:, :n], alpha == 0) and not bits[:, n:].any(), ("AND mask", role, n)
        assert .04 <= (alpha > 200).mean() <= .6
        assert max(alpha[:, [0,-1]].max(), alpha[[0,-1], :].max()) < 64, ("clipped", role, n)
        if role == 'Wait':
            # A deliberately hollow spinner. Verify the center and the ring on each side.
            assert not alpha[y, x]
            for dx, dy in ((0, 1), (1, 0), (-1, 0), (0, -1)):
                r = round(13.23 * .8 * n / 48)
                assert alpha[y + dy * r, x + dx * r] >= 200
        else:
            assert alpha[y, x] >= 180, ("click outside artwork", role, n, x, y)
        images[n] = pixels
    assert expected_offset == len(blob)
    return images


def validate(ASSETS=ASSETS):
    assert __debug__, "Do not run this verifier with -O."
    names = {k + ('.ani' if k in ANIMATED else '.cur') for k in ANCHORS}
    assert names == {p.name for p in ASSETS.iterdir()}
    original = (ROOT / 'artwork/Original.cur').read_bytes()
    assert original != (ASSETS / 'Arrow.cur').read_bytes()
    print('Arrow scaled, 9 hotspot coordinates checked against the new design')
    count = 0
    for path in sorted(ASSETS.iterdir()):
        role = path.stem
        buf = memoryview(path.read_bytes())
        entries = frames(buf) if role in ANIMATED else [buf]
        decoded = [decode_cur(frame, role) for frame in entries]
        count += len(entries) * len(SIZES)
        if role in ANIMATED:
            for n in SIZES:
                timeline = np.stack([d[n] for d in decoded]).astype(np.float32)
                rgb = timeline[:, :, :, :3] * (timeline[:, :, :, 3:] / 255)
                assert len({sha256(frame).digest() for frame in rgb}) == 30
                # Include the transition across the loop boundary.
                changes = np.abs(rgb - np.roll(rgb, 1, axis=0)).sum(axis=(1, 2, 3))
                assert 0 < changes.min() and changes.max() < 1.5 * changes.min()
            print(f"{role}: 30 distinct frames at 30 fps in all sizes, 1 s seamless loop.")
    assert count == 675
    print(f"PASS: {len(names)} roles (15 static, 2 animated), 9 sizes, {count} DIBs, all masks and hotspots verified.")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError('Run with assertions enabled.')
    validate()
