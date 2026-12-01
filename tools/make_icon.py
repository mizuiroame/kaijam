"""KaiJam's icon (icon.jpg, 256x256) and About's picture (data/about_icon.png, 126x126,
rounded, without the seal), in the Kai apps' style: a metronome, in violet.

Usage: python tools/make_icon.py
Needs numpy and Pillow. Mizuiro's seal comes from data/brand_seal.png.
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
WORK = 1024  # Drawn this big (4 times the icon's grid of 256), then shrunk.
SIZE = 256
ABOUT, ABOUT_RADIUS = 126, 21
SEAL_H, SEAL_OPACITY, SEAL_EDGE = 46, 0.42, 10
LIGHT = np.array((206, 190, 255)) / 255
DEEP = np.array((112, 84, 226)) / 255
DARK = np.array((12, 13, 19)) / 255


def shape(points: list[tuple[float, float]], grow: float) -> np.ndarray:
    """A polygon on the 256 grid with its corners rounded by grow, as coverage."""
    img = Image.new("L", (WORK, WORK), 0)
    draw = ImageDraw.Draw(img)
    scaled = [(x * 4, y * 4) for x, y in points]
    draw.polygon(scaled, fill=255)
    draw.line(scaled + scaled[:2], fill=255, width=round(grow * 8), joint="curve")
    for x, y in scaled:
        r = grow * 4
        draw.ellipse((x - r, y - r, x + r, y + r), fill=255)
    return np.asarray(img, dtype=np.float64) / 255


def line(a: tuple[float, float], b: tuple[float, float], radius: float) -> np.ndarray:
    return shape([a, b, a], radius)


def metronome() -> np.ndarray:
    body = shape([(104, 44), (152, 44), (188, 208), (68, 208)], 9)
    window = shape([(114, 64), (142, 64), (162, 150), (94, 150)], 3)
    m = body * (1 - window)
    weight = [(157, 82), (176, 92), (168, 107), (149, 97)]
    gap = np.maximum(line((128, 158), (182, 56), 11), shape(weight, 10))
    arm = np.maximum(line((128, 158), (182, 56), 5), shape(weight, 4))
    return np.maximum(m * (1 - gap), arm)


def icon(sealed: bool) -> Image.Image:
    yy, xx = np.mgrid[0:WORK, 0:WORK].astype(np.float64)
    accent = (LIGHT + DEEP) / 2
    t = ((xx + yy) / (2 * WORK))[..., None]
    img = (DARK + (accent - DARK) * 0.2) * (1 - t) + DARK * t
    r = np.hypot(xx - WORK / 2, yy - WORK / 2) / (WORK * 0.6)
    img = img + (accent - img) * (np.clip(1 - r, 0, 1) ** 2 * 0.25)[..., None]
    symbol = metronome()
    blurred = Image.fromarray((symbol * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(WORK * 0.035))
    img = img + (DEEP - img) * (np.asarray(blurred, dtype=np.float64) / 255 * 0.6)[..., None]
    tt = np.clip(((xx - WORK / 2) * 0.5 + (yy - WORK / 2)) / (WORK * 0.62) * 0.8 + 0.5, 0, 1)[..., None]
    img = img * (1 - symbol[..., None]) + (LIGHT * (1 - tt) + DEEP * tt) * symbol[..., None]
    data = (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)
    out = Image.fromarray(data).resize((SIZE, SIZE), Image.LANCZOS).convert("RGBA")
    if sealed:
        seal = Image.open(ROOT / "data" / "brand_seal.png").convert("RGBA")
        seal = seal.resize((round(seal.width * SEAL_H / seal.height), SEAL_H), Image.LANCZOS)
        seal.putalpha(seal.getchannel("A").point(lambda a: round(a * SEAL_OPACITY)))
        out.alpha_composite(seal, (SIZE - seal.width - SEAL_EDGE, SIZE - seal.height - SEAL_EDGE))
    return out


def main() -> None:
    icon(True).convert("RGB").save(ROOT / "icon.jpg", "JPEG", quality=97, subsampling=0)
    plain = icon(False).resize((ABOUT, ABOUT), Image.LANCZOS)
    mask = Image.new("L", (ABOUT * 4, ABOUT * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, ABOUT * 4 - 1, ABOUT * 4 - 1), ABOUT_RADIUS * 4, fill=255)
    plain.putalpha(mask.resize((ABOUT, ABOUT), Image.LANCZOS))
    plain.save(ROOT / "data" / "about_icon.png", optimize=True)


if __name__ == "__main__":
    main()
