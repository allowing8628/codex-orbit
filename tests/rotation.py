from pathlib import Path

import cv2 as cv
import numpy as np

folder = Path(__file__).resolve().parents[1] / "build"


def polar(name):
    g = cv.imread(str(folder / (name + ".bmp")), 0).astype("float32")
    v = cv.warpPolar(
        g, (404, 3600), (720, 450), 404, cv.WARP_POLAR_LINEAR | cv.INTER_LINEAR
    )
    return v


frames = [polar(i) for i in ["Astra", "orbit-1", "orbit-2", "orbit-3"]]
for t in range(3):
    for r, R in [(64, 160), (160, 255), (255, 370)]:
        # Increasing polar row is clockwise on a screen. Measure the matching shift.
        a = frames[t][:, r:R]
        b = frames[t + 1][:, r:R]
        corr = np.fft.ifft(
            np.fft.fft(b, axis=0) * np.conj(np.fft.fft(a, axis=0)), axis=0
        ).real.mean(1)
        angle = ((int(corr.argmax()) + 1800) % 3600 - 1800) / 10
        print("t=%ds radius=%d..%d px, shift=%+.2f degrees" % (t * 6, r, R, angle))
        assert abs(angle + np.degrees(0.024 * 6)) < 0.9
for i in ["Astra", "Sol", "Luna", "Terra"]:
    im = cv.imread(str(folder / (i + ".bmp")))
    lit = cv.imread(str(folder / (i + "-spot.bmp")))
    diff = cv.absdiff(im, lit)
    print(
        i,
        "mouse changes",
        np.count_nonzero(diff.max(2) > 7),
        "pixels; max intensity change",
        diff.max(),
    )
    assert np.count_nonzero(diff.max(2) > 7) > 100
series = [polar("enter-" + str(j)) for j in range(13)]
for i, (a, b) in enumerate(zip(series, series[1:])):
    angles = []
    for r, R in [(68, 155), (160, 255), (255, 340)]:
        cor = np.fft.ifft(
            np.fft.fft(b[:, r:R], axis=0) * np.conj(np.fft.fft(a[:, r:R], axis=0)),
            axis=0,
        ).real.mean(1)
        p = int(cor.argmax())
        frac = (
            0.5
            * (cor[p - 1] - cor[(p + 1) % 3600])
            / (cor[p - 1] + cor[(p + 1) % 3600] - 2 * cor[p])
        )
        angles.append(((p + 1800) % 3600 - 1800 + frac) / 10)
    print("Enter %.2fs" % (1 + i * 0.05), np.round(angles, 4))
    assert max(angles) < 0.005
