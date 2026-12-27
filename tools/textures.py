from pathlib import Path

import cv2 as cv
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]
out = root / "build" / "textures"
dl = root / "input"
out.mkdir(parents=True, exist_ok=True)
rng = np.random.default_rng(98214)


def sat(a):
    return np.clip(a, 0, 1)


def smooth(a):
    v = sat(a)
    return v * v * (3 - 2 * v)


def save(name, a):
    im = Image.fromarray((sat(a) * 255 + 0.5).astype("uint8"))
    im.save(out / (name + ".png"), compress_level=3)


def noise(n, k, m=None):
    m = m or n
    return cv.resize(
        rng.standard_normal((k, max(2, int(k * m / n))), dtype=np.float32),
        (m, n),
        interpolation=cv.INTER_CUBIC,
    )


def fb(n, k, steps=6, decay=0.68, m=None):
    return sum(noise(n, k * 2**i, m) * (decay**i) for i in range(steps))


def blur(a, s):
    return cv.GaussianBlur(a, (0, 0), s)


def swirl():
    n = 1792
    y, x = (np.indices((n, n), np.float32) - n / 2) / (n * 0.5)
    r = np.hypot(x, y)
    t = np.arctan2(y, x)
    br = fb(n, 14, 7, 0.82)
    warp = 0.15 * fb(n, 9, 6, 0.52)
    m = 3.65 * np.log(1 + 6.3 * r) + 1.65 * r
    ang = (
        t
        - m
        + 0.37
        + 0.14 * np.sin(17 * r + 2 * np.cos(t))
        + 0.055 * np.sin(32 * r - t)
        + warp
    )
    s = 2 * ang + 0.31 * np.sin(t + r * 8)
    env = smooth((0.971 - r) * 5.0) * (0.94 - 0.46 * r)

    def arm(ph, width):
        return np.exp((np.cos(ph) - 1) / width)

    stripe = (
        arm(s, 0.133)
        + 0.52 * arm(s - 1.72 - 0.62 * np.sin(r * 7 + t), 0.105)
        + 0.23 * arm(2 * s + 0.55, 0.51)
    )
    lane = arm(s + 0.48 + 0.16 * warp, 0.042) + 0.48 * arm(s - 1.1, 0.061)
    dust = fb(n, 27, 6, 0.73)
    grain = fb(n, 76, 5, 0.85)
    ragged = np.exp(0.3 * br + 0.14 * dust)
    density = (
        env * (0.064 + 0.64 * stripe + 0.16 * arm(s, 0.64)) * (1 - 0.86 * lane) * ragged
    )
    clumps = env * stripe * sat((dust + grain * 0.42 + 0.2) * 0.5) ** 2
    warm = (
        env
        * stripe
        * sat((br + 0.9 * dust - 1.38) * 0.7)
        * (0.51 + 0.45 * np.sin(7 * t + r * 17)) ** 2
    )
    heart = np.exp(-r * 9.6) * np.maximum(0.22, 1 - 0.32 * lane)
    cold = blur(density, 2.1) * 0.69 + blur(density, 8) * 0.29 + 0.25 * clumps
    rgb = cold[:, :, None] * np.array([0.43, 0.63, 1.0], np.float32) + (
        0.5 * warm + 0.18 * clumps
    )[:, :, None] * np.array([1.0, 0.29, 0.38], np.float32)
    rgb += (heart * 1.8 + np.exp(-r * r * 465) * 1.7 + np.exp(-r * 68) * 5)[
        :, :, None
    ] * np.array([1, 0.78, 0.565], np.float32)
    stars = np.zeros_like(r)
    pdf = np.maximum(0, density + 0.06 * env + heart * 2).ravel().astype("float64")
    count = 121000
    loc = rng.choice(len(pdf), count, p=pdf / pdf.sum())
    np.add.at(stars.ravel(), loc, rng.uniform(0.3, 2.7, count))
    stars = blur(stars, 0.52) + blur(stars, 2.65) * 0.63
    rgb += (stars * (0.48 + 0.5 * env))[:, :, None] * np.array(
        [0.93, 0.951, 1], np.float32
    )
    rgb += 0.52 * (0.75 * clumps * sat(grain * 0.5))[:, :, None]
    rgb += np.exp(-r * 18)[:, :, None] * np.array([1.22, 1.31, 1.55], np.float32)
    save("astra", 1 - np.exp(-rgb * 1.35))


def eruptions():
    n = 1024

    def wrapnoise(k):
        v = rng.standard_normal((k, k), dtype=np.float32)
        y, x = np.indices((n, n), np.float32)
        return cv.remap(
            v, x * k / n, y * k / n, cv.INTER_CUBIC, borderMode=cv.BORDER_WRAP
        )

    def octave(k, steps=0.73):
        return sat(
            0.5 + sum(wrapnoise(k * 2**i) * (0.195 * steps**i) for i in range(6))
        )

    w = octave(8)
    f = octave(26, 0.8)
    v = octave(13, 0.66)
    fine = wrapnoise(105) * 0.56 + wrapnoise(218) * 0.31 + wrapnoise(612) * 0.18
    granule = sat(0.43 + fine * 0.45 + 0.17 * np.cos(7 * fine))
    save("plasma", np.dstack([w, f, v, granule]))


def surface():
    def img(name):
        return (
            np.asarray(
                Image.open(dl / name)
                .convert("RGB")
                .resize((2048, 1024), Image.Resampling.LANCZOS),
                np.float32,
            )
            / 255
        )

    lunar = img("lroc_color_2k.jpg")
    lm = lunar.mean(2)
    val = lm + 1.25 * (lm - blur(lm, 4))
    dx = cv.Sobel(val, -1, 1, 0)
    dy = cv.Sobel(val, -1, 0, 1)
    save("luna", np.dstack([lm, 0.5 + dx * 0.195, 0.5 + dy * 0.195, val]))
    day = img("2k_earth_daymap.jpg")
    night = img("BlackMarble_2016_01deg.jpg")
    light = sat(night[:, :, 0] * 1.6 - night[:, :, 2] * 1.23 - 0.035)
    save("terra", np.dstack([day, light]))
    cloud = img("8k_earth_clouds.jpg").mean(2)
    save("clouds", np.dstack([cloud, cloud, cloud]))


if __name__ == "__main__":
    swirl()
    eruptions()
    surface()
