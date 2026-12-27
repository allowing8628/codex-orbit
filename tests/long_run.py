from pathlib import Path

import cv2 as cv
import numpy as np

db = Path(__file__).resolve().parents[1] / "build"


def polar(name):
    im = cv.imread(str(db / (name + ".bmp")), 0).astype(np.float32)
    return cv.warpPolar(
        im, (404, 3600), (720, 450), 404, cv.WARP_POLAR_LINEAR | cv.INTER_LINEAR
    )


def shift(a, b):
    d = []
    for r, R in [(66, 155), (165, 260), (265, 350)]:
        c = np.fft.ifft(
            np.fft.fft(b[:, r:R], axis=0) * np.conj(np.fft.fft(a[:, r:R], axis=0)),
            axis=0,
        ).real.mean(1)
        p = int(c.argmax())
        l = c[p - 1]
        m = c[(p + 1) % len(c)]
        s = (p + 1800) % 3600 - 1800 + 0.5 * (l - m) / (l + m - 2 * c[p])
        d.append(round(float(s) / 10, 4))
    assert max(d) < 0, d
    return d


for sec in [0, 3600, 21600, 86400]:
    print(
        sec,
        "simulated s, 6 s travel",
        shift(polar(f"sample-{sec}"), polar(f"sample-{sec + 6}")),
    )
for scene in [1, 2]:
    a = polar(f"join-{scene}-0")
    for i in range(1, 5):
        b = polar(f"join-{scene}-{i}")
        print("join", scene, i, shift(a, b))
        a = b
