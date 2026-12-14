"""Render the silent, vertical 12-second edition from the terminal's character pairs."""

import subprocess as sp
from pathlib import Path

import cv2 as cv
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
font = str(ROOT / "film" / "CascadiaMono.ttf")
cv.setNumThreads(3)
W, H, F = 216, 192, 720


# Rasterize every printable glyph once, then look up the foreground intensity.
def atlas(w, h, fs):
    f = ImageFont.truetype(font, fs)
    f.set_variation_by_axes([700])
    sheet = np.zeros((128, h, w), np.float32)
    for i in range(33, 127):
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((w * 0.5, h * 0.5), chr(i), 255, font=f, anchor="mm")
        sheet[i] = np.asarray(im) / 255.0
    ink = 15 + np.arange(32, dtype=np.float32) * 240 / 31
    ink[0] = 0
    return np.uint8(
        np.clip(
            (sheet[:, None, :, :] ** 0.79) * ink[None, :, None, None] * 1.12, 0, 255
        )
    )


def render(buf, sheet, W, H):
    h, w = sheet.shape[2:]
    glyph = np.frombuffer(buf, np.uint8).reshape(H, W, 2)
    img = (
        sheet[glyph[:, :, 0], glyph[:, :, 1]]
        .transpose(0, 2, 1, 3)
        .reshape(H * h, W * w)
    )
    field = cv.resize(img, (270, 480), interpolation=cv.INTER_AREA)
    inner = cv.GaussianBlur(field, (0, 0), 1.05)
    outer = cv.GaussianBlur(
        cv.resize(field, (135, 240), interpolation=cv.INTER_AREA), (0, 0), 3.2
    )
    shine = cv.addWeighted(inner, 0.38, cv.resize(outer, (270, 480)), 0.43, 0, 0)
    return cv.addWeighted(img, 1.04, cv.resize(shine, (1080, 1920)), 1.0, 0)


sheet = atlas(5, 10, 9)


# Sample the foreground at eighth-pixel offsets for smooth particle drift.
def smooth(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


def stamps():
    table = []
    for side, sz in [(5, 9), (6, 11), (7, 12)]:
        chars = atlas(side, 2 * side, sz)
        for ch in ".'+*":
            raw = chars[ord(ch), 31]
            yy, xx = np.where(raw > 5)
            im = np.zeros((18, 18), np.float32)
            top, left = 8 - round(yy.mean()), 8 - round(xx.mean())
            im[yy + top, xx + left] = raw[yy, xx]
            im = (
                im
                + 0.63 * cv.GaussianBlur(im, (0, 0), 1.35)
                + 0.52 * cv.GaussianBlur(im, (0, 0), 3.2)
            )
            for j in range(8):
                for i in range(8):
                    table.append(
                        cv.warpAffine(
                            im, np.float32([[1, 0, i / 8], [0, 1, j / 8]]), (18, 18)
                        )
                    )
    return np.array(table)


sprites = stamps()
rng = np.random.default_rng(17328)
count = 695
rx, ry, depth, phase, spd, turb, mag, shift, shine, drift, shape, dc = rng.random(
    (12, count)
)
z = depth**1.55
vx = (2 + 14 * z) * (drift * 1.8 - 0.68)
vy = (4 + 22 * z) * (0.63 + 0.69 * spd)
phi = 2 * np.pi * phase
bank = (z > 0.39).astype(int) + (z > 0.86).astype(int)
kind = np.digitize(shape + 0.15 * (depth - 0.5), [0.41, 0.61, 0.90])
lum = (0.40 + 0.44 * mag + 0.24 * z) * np.where(kind < 2, 1.08, 1.0)
index = ((bank * 4 + kind) * 64).astype(int)
yy, xx = np.indices((18, 18), dtype=int)
offset = (yy * 1120 + xx).reshape(1, -1)


def field(t, frame):
    x = (
        rx * 1100
        + vx * t
        + (5 + 14 * z) * np.sin(phi + t * (0.42 + 0.35 * dc))
        + 8 * np.sin(t * 0.55 + ry * 6)
    ) % 1100 - 10
    y = (
        ry * 1940 - vy * t + (3 + 7 * z) * np.cos(0.6 * phi + t * (0.44 + 0.41 * turb))
    ) % 1940 - 10
    alpha = lum * (
        0.75
        + 0.206 * np.cos(6.28 * shine + t * (0.61 + 0.41 * shift))
        + 0.035 * np.sin(2.52 * t + phi)
    )
    alpha *= 0.48 + 0.52 * smooth((np.abs(y - 951) - 159) / 390)
    alpha *= 1 - 0.42 * np.exp(-(((x - 525) / 370) ** 2) - ((y - 932) / 435) ** 2)
    grid = frame.reshape(H, W, 2)[:, :, 1]
    blocked = cv.GaussianBlur(cv.dilate(grid, np.ones((3, 3), np.uint8)), (7, 7), 1.5)
    mask = blocked[
        np.clip((y / 10).astype(int), 0, H - 1), np.clip((x / 5).astype(int), 0, W - 1)
    ]
    alpha *= 1 - smooth((mask.astype(float) - 1) / 15.0)
    x8 = np.rint(x * 8).astype(int)
    y8 = np.rint(y * 8).astype(int)
    pos = ((y8 // 8 + 12) * 1120 + x8 // 8 + 12)[:, None] + offset
    sel = index + (y8 % 8) * 8 + (x8 % 8)
    sprite = sprites[sel].reshape(count, -1)
    a = np.zeros(1120 * 1960, dtype=np.uint8)
    np.maximum.at(
        a, pos, np.clip(sprite * alpha.astype("f")[:, None], 0, 255).astype(np.uint8)
    )
    return a.reshape(1960, 1120)[20:-20, 20:-20]


# Set the signature at 6x, then filter back down to the final output size.
def stamp(size, track, weight, mode):
    sf = 6
    font = ImageFont.truetype(str(ROOT / "film" / "CascadiaMono.ttf"), size * sf)
    font.set_variation_by_axes([weight])
    layer = Image.new("L", (sf * 370, sf * 92))
    d = ImageDraw.Draw(layer)
    pen = 35
    for ch in "tlix.code":
        adv = font.getlength(ch) / sf
        if ch == ".":
            pen -= adv * 0.12
        d.text(
            (round(pen * sf), 60 * sf),
            ch,
            font=font,
            anchor="ls",
            fill=226 if ch == "." else 255,
        )
        if ch == "i" and mode:
            box = font.getbbox("i", anchor="ls")
            x0 = int(pen * sf)
            r = np.asarray(layer)[
                int(60 * sf + box[1]) - 3 : int(sf * 60 - 0.55 * size * sf),
                x0 : x0 + int(adv * sf),
            ]
            y, x = np.where(r > 80)
            cx = pen + 0.5 * (x.max() + x.min()) / sf
            cy = 60 + (box[1] + (y.max() + y.min()) * 0.5 - 3) / sf
            d.rectangle(
                [
                    x0,
                    60 * sf + box[1] - sf,
                    x0 + int(adv * sf),
                    round(sf * (60 - 0.55 * size)),
                ],
                fill=0,
            )
            cy -= 0.046 * size
            points = []
            for a in np.arange(0, 2 * np.pi, 0.02):
                points.append(
                    (
                        round((cx + 0.138 * size * np.cos(a) ** 3) * sf),
                        round((cy + 0.18 * size * np.sin(a) ** 3) * sf),
                    )
                )
            d.polygon(points, fill=255)
        pen += adv + track
        if ch == ".":
            pen -= adv * 0.12
    box = layer.getbbox()
    layer = layer.crop(box)
    H, W = np.array(layer).shape
    tex = cv.resize(
        np.asarray(layer), (round(W / sf), round(H / sf)), interpolation=cv.INTER_AREA
    )
    return np.pad(tex, ((30, 30), (35, 35))).astype("f") / 255.0


class Brand:
    def __init__(self, pos, size=35, track=2.0, weight=500, alpha=0.68, mode=1):
        a = stamp(size, track, weight, mode)
        h, w = a.shape
        x, y = pos
        self.reg = np.s_[y - h // 2 : y - h // 2 + h, x - w // 2 : x - w // 2 + w]
        g = cv.GaussianBlur(a, (0, 0), 2.3)
        b = cv.GaussianBlur(a, (0, 0), 7.0)
        self.mark = np.clip(alpha * 255 * (a + 0.22 * g + 0.25 * b), 0, 237)
        self.clear = 1.0 - 0.94 * cv.GaussianBlur(
            cv.dilate(a, np.ones((15, 11), np.uint8)), (0, 0), 4.8
        )

    def apply(self, frame, fade=1.0):
        patch = frame[self.reg]
        frame[self.reg] = np.clip(
            np.round(patch * self.clear + fade * self.mark), 0, 255
        ).astype("u1")
        return frame


# Integrate the light paths once. The disk moves through this fixed lens.
S = N = 540
crit = float(np.sqrt(27.0))


def rays():
    # Angle along the ray, in a plane through the camera and the center of the hole.
    n = 4096
    h = np.pi / 650
    u = np.zeros(n)
    v = 1 / np.linspace(0.20, 33.0, n)
    alive = np.ones(n, bool)
    table = np.zeros((1320, n), dtype="f")
    for k in range(1320):
        table[k] = u
        v += h * 0.5 * u * (3 * u - 1)
        u += v * h
        v += h * 0.5 * u * (3 * u - 1)
        alive &= (u <= 0.5) & (u >= 0)
        v[~alive] = u[~alive] = 0
    return table


lut = rays()


def sstep(lo, hi, x):
    return smooth((x - lo) / (hi - lo))


def gauss(x):
    return np.exp(-x * x)


def sblur(a, k):
    return cv.GaussianBlur(a, (0, 0), k)


def atex():
    f = ImageFont.truetype(font, 7)
    f.set_variation_by_axes([570])
    chars = np.zeros((128, 8, 4), np.float32)
    for i in range(33, 127):
        g = Image.new("L", (4, 8), 0)
        ImageDraw.Draw(g).text((2, 4), chr(i), 255, font=f, anchor="mm")
        chars[i] = (np.asarray(g) / 255.0) ** 0.82
    return chars


textmask = atex()


class Hole:
    def __init__(self, cx, cy, radius, angle, elev, gain=1.0):
        self.cx, self.cy, self.radius, self.gain = cx, cy, radius, gain
        Y, X = np.indices((N, S), dtype="f")
        X = X * 2 + 1 - cx
        Y = Y * 2 + 1 - cy
        c, s = np.cos(np.deg2rad(angle)), np.sin(np.deg2rad(angle))
        x, y = (X * c + Y * s).astype("f"), (-X * s + Y * c).astype("f")
        d = np.maximum(0.1, np.hypot(x, y))
        b = (d * crit / radius).astype("f")
        kx, ky = x / d, y / d
        inc = float(np.deg2rad(elev))
        sin_i, cos_i = float(np.sin(inc)), float(np.cos(inc))
        u0 = np.arctan2(sin_i, cos_i * ky).astype("f")
        self.layers = []
        for j in [0, 1]:
            psi = u0 + j * float(np.pi)
            uu = cv.remap(
                lut,
                (b - 0.2) * float((lut.shape[1] - 1) / 32.8),
                psi * float(650 / np.pi),
                cv.INTER_LINEAR,
            )
            dist = 1 / np.maximum(uu, 1e-6)
            valid = (dist >= 5.45) & (dist <= 29.0) & (b >= 1.0)
            ids = np.flatnonzero(valid)
            r = dist[valid]
            p = psi[valid]
            a = np.arctan2(np.cos(p) / cos_i, np.sin(p) * kx[valid])
            u = r - 5.45
            emission = sstep(0, 0.72, u) * (6.4 / r) ** 1.82 * sstep(29, 18, r)
            doppler = np.clip(b[valid] * kx[valid] * cos_i / (r**1.5), -0.57, 0.57)
            beam = (1 + doppler) ** (-1.49)
            near = sstep(0.05, 0.76, np.cos(p))
            hot = (
                1
                + 0.34 * gauss((r - 7.55) / 0.24)
                + 0.47 * gauss((r - 10.76) / 0.18)
                + 0.25 * gauss((r - 9.01) / 0.092)
            )
            lum = (
                emission
                * hot
                * beam
                * (0.65 if j else 1.0)
                * (0.79 + 1.3 * near)
                * (6.4 / r) ** (0.63 - 0.72 * near)
            )
            vel = 0.224 * (8 / r) ** 1.46
            self.layers.append((ids, r, a, lum, vel))
        self.d = d
        dr = d - radius
        a = np.arctan2(y, x)
        self.pulse = gauss(dr / 2.8) * (0.98 - 0.12 * kx + 0.12 * ky)
        self.haze = gauss(dr / 11) * (0.107 - 0.022 * kx)
        self.angle = a
        self.fade = sstep(1048, 900, Y + cy)
        self.ramp = np.array(list(b" .':;-~+/rxzSXA8BM#@"), dtype="u1")
        self.ramp2 = np.array(list(b" .',;=~+\\ltfxXk8WM#@"), dtype="u1")
        self.occ = cv.resize(sstep(radius * 0.998, radius * 1.20, d), (1080, 1080))
        self.wedge = np.sin(2 * cv.resize(a, (270, 135))) > 0
        gen = np.random.default_rng(305)
        self.noise = [
            gen.normal(size=(h, w)).astype("f")
            for h, w in [(24, 66), (63, 154), (126, 422)]
        ]

    def texture(self, r, a, t):
        q = np.log(r)
        turns = a * (0.5 / np.pi) + 0.053 * q + 0.0015 * t
        p = q * 3.45 + 0.017 * np.sin(4 * a - 2 * q) + 0.035 * np.cos(2 * a + 4 * q)

        def noise(g, stretch):
            h, w = g.shape

            def rect(s):
                return np.pad(s, (0, (-len(s)) % 256)).reshape(-1, 256)

            return cv.remap(
                g,
                rect(p * stretch * w * 0.147),
                rect(turns * h),
                cv.INTER_LINEAR,
                borderMode=cv.BORDER_WRAP,
            ).ravel()[: len(p)]

        n1 = noise(self.noise[0], 1.0)
        n2 = noise(self.noise[1], 1.24)
        n3 = noise(self.noise[2], 1.0)
        streams = np.cos(p * 32.0 + 1.95 * n1 + np.sin(3 * a))
        fray = np.cos(p * 84.0 - 1.4 * n1 + n2 * 1.2)
        cloud = np.clip(
            0.94 + 0.26 * n1 + 0.24 * n2 + 0.14 * n3 + 0.16 * np.sin(3 * a + 2 * q),
            0.19,
            1.82,
        )
        return (0.87 + 0.33 * streams + 0.19 * fray) * cloud

    def shade(self, t):
        light = np.zeros((N, S), dtype="f")
        for ids, r, a, lum, vel in self.layers[::-1]:
            flux = lum * self.texture(r, a + vel * t, t)
            light.flat[ids] = 0.34 * light.flat[ids] + flux
        light += (self.pulse + self.haze) * (
            0.93 + 0.09 * np.sin(self.angle * 4 + t * 0.84)
        )
        light *= self.fade * self.gain
        return light

    def image(self, t):
        e = self.shade(t)
        l = cv.resize(e, (270, 135), interpolation=cv.INTER_AREA)
        energy = np.minimum(1.0, l**0.85)
        ci = np.minimum(np.int32(energy * 20 + 0.45), 19)
        letters = np.where(self.wedge, self.ramp[ci], self.ramp2[ci])
        shade = np.minimum(1.0, (1.23 * energy) ** 0.58)
        ascii = (
            (textmask[letters] * shade[:, :, None, None])
            .transpose(0, 2, 1, 3)
            .reshape(1080, 1080)
        )
        broad = cv.resize(e, (135, 135), interpolation=cv.INTER_AREA)
        halo = (
            sblur(e, 2.85) * 0.174
            + sblur(e, 1.03) * 0.116
            + cv.resize(sblur(broad, 4.3) * 0.14 + sblur(broad, 10) * 0.155, (S, N))
        )
        return np.clip(
            255 * (ascii * 0.85 + cv.resize(halo, (1080, 1080))), 0, 255
        ).astype("u1")

    def compose(self, n, frames):
        t = n / 60.0
        d = frames[n]
        actor = render(d, sheet, W, H)
        stars = field(t, d)
        disk = self.image(t)
        stars[:1080] = np.uint8(stars[:1080] * self.occ)
        small = d.reshape(H, W, 2)[:108, :, 1]
        mask = sblur(small.astype("f"), 1.46)
        loss = 1.0 - cv.resize(sstep(7.5, 17, mask), (1080, 1080))
        stars[:1080] = np.maximum(stars[:1080], np.uint8(disk * loss))
        return np.maximum(actor, stars)


def main():
    source = ROOT / "build" / "portrait.bin"
    if not source.exists() or source.stat().st_size != F * W * H * 2:
        raise SystemExit(
            "Run film/Build.bat first to prepare the 720 character frames."
        )
    frames = np.memmap(source, mode="r", dtype=np.uint8, shape=(F, 2 * W * H))
    lens = Hole(335, 563, 140, -17, 6.6, 0.70)
    mark = Brand((287, 903), 25, 1.15, 500, 0.60)
    dest = ROOT / "build" / "Seraph.mp4"
    args = [
        "ffmpeg",
        "-y",
        "-nostdin",
        "-loglevel",
        "error",
        "-f",
        "rawvideo",
        "-pix_fmt",
        "gray",
        "-s:v",
        "1080x1920",
        "-r",
        "60",
        "-i",
        "pipe:0",
        "-an",
        "-vf",
        "scale=in_range=full:out_range=tv:out_color_matrix=bt709,format=yuv420p",
        "-colorspace",
        "bt709",
        "-color_primaries",
        "bt709",
        "-color_trc",
        "bt709",
        "-c:v",
        "libx264",
        "-preset",
        "fast",
        "-crf",
        "13",
        "-threads",
        "8",
        "-g",
        "120",
        "-movflags",
        "faststart",
        "-map_metadata",
        "-1",
        str(dest),
    ]
    with sp.Popen(args, stdin=sp.PIPE) as encoder:
        a = b = lens.compose(0, frames)
        for n in range(F):
            c = lens.compose(min(n + 1, F - 1), frames)
            # A short, symmetric shutter smooths high-contrast glyph edges.
            mid = cv.addWeighted(a, 0.5, c, 0.5, 0)
            light = smooth((F - n) / 58.0)
            image = cv.addWeighted(mid, 0.31 * light, b, 0.69 * light, 0)
            mark.apply(image, light)
            encoder.stdin.write(image.tobytes())
            a, b = b, c
    if encoder.returncode:
        raise SystemExit(f"FFmpeg exited with code {encoder.returncode}")
    print(dest)


if __name__ == "__main__":
    main()
