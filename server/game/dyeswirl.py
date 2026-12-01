"""Dye Assistant swatch colours, as the official client draws them.

Official sources (game files):
- the swatch is the client shader Hidden/Inutan/URP/UI/GenNoiseSwirl (data.unity3d resources, SwirlMaterial): the base
  picture _MainTex = resources.assets textures "1".."4" (94 x 428; pictureId picks one, copied to dye_pictures.bin),
  bent by 16 swirls _SwirlParams[16] = the 64 numbers of OutfitColorantSelectRsp.param (x, y = centre, z = strength
  and direction, w = radius), each turning a point by _RotateCoef * |z| * e^(-d/R) * (1 - d/R), R = _RadiusCoef * w,
  then sampled (bilinear); 4 x 4 sub-samples of 1/4 texel averaged.
- the 5 colour boxes are read where the slider's 5 long ruler ticks point: u = 1/6 .. 5/6, v = uvy (0 = bottom).
Fitted from official captures (the C# sets these two, not in any asset): _RotateCoef 5, _RadiusCoef 0.5 - 19 captured
random dyes + one in-game screenshot, every result within a few steps of a computed box (docs/TEST_ISSUES.md 104).
"""
import math
import os
import struct
import zlib

ROTATE_COEF = 5.0
RADIUS_COEF = 0.5
TICKS = (1 / 6, 2 / 6, 3 / 6, 4 / 6, 5 / 6)
_PICS = {}


def _pics():
    if not _PICS:
        raw = zlib.decompress(open(os.path.join(os.path.dirname(__file__), 'dye_pictures.bin'), 'rb').read())
        i = 0
        while i < len(raw):
            pid, w, h = struct.unpack_from('<BHH', raw, i)
            i += 5
            _PICS[pid] = (w, h, raw[i:i + w * h * 3])
            i += w * h * 3
    return _PICS


def _texel(pic, xx, yy):
    w, h, px = pic
    xx %= w
    yy %= h
    k = (yy * w + xx) * 3
    return px[k], px[k + 1], px[k + 2]


def _sample(pic, u, v):
    """Bilinear, repeat; uv (0,0) = bottom-left as Unity."""
    w, h, _ = pic
    x = u * w - 0.5
    y = (1 - v) * h - 0.5
    x0, y0 = math.floor(x), math.floor(y)
    fx, fy = x - x0, y - y0
    out = [0.0, 0.0, 0.0]
    for dx, dy, wt in ((0, 0, (1 - fx) * (1 - fy)), (1, 0, fx * (1 - fy)), (0, 1, (1 - fx) * fy), (1, 1, fx * fy)):
        c = _texel(pic, x0 + dx, y0 + dy)
        for j in range(3):
            out[j] += c[j] * wt
    return out


def colour_at(picture_id, params, u, v):
    pic = _pics().get(int(picture_id)) or _pics()[1]
    w, h, _ = pic
    sw = [params[i:i + 4] for i in range(0, 64, 4)]
    acc = [0.0, 0.0, 0.0]
    for ox in (-0.5, -0.25, 0.0, 0.25):
        for oy in (-0.5, -0.25, 0.0, 0.25):
            px, py = u + ox / w, v + oy / h
            for cx, cy, z, r in sw:
                qx, qy = px - cx, py - cy
                d = math.hypot(qx, qy)
                rr = RADIUS_COEF * r
                ang = 0.0
                if rr > 0:
                    amp = ROTATE_COEF * abs(z) * math.exp(-d / rr)
                    ang = math.copysign(1, z) * (amp - min(rr, d) / rr * amp) if z else 0.0
                s, c = math.sin(ang), math.cos(ang)
                px, py = c * qx - s * qy + cx, s * qx + c * qy + cy
            col = _sample(pic, px, py)
            for j in range(3):
                acc[j] += col[j]
    return tuple(max(0, min(255, int(round(a / 16)))) for a in acc)


def five_colours(picture_id, params, uvy):
    """The 5 colour boxes of the Dye Assistant for this pattern and slider value."""
    return [colour_at(picture_id, params, u, float(uvy or 0)) for u in TICKS]
