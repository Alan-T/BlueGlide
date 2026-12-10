from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

# Coordinates describe the face. The visible tip also includes the pale rim.
TIP = (8, 5)
BASE = 48 / 0.80
SCALE = 12
OUTLINE = [
    (8.48, 5.55), (35.7, 22.9),
    (37.5, 24.15, 35.45, 24.7), (23.15, 27.58),
    (21.75, 27.91, 20.75, 28.87), (14.27, 35.05),
    (12.86, 36.36, 12.49, 34.44), (8.16, 6.03),
    (8.04, 5.36, 8.48, 5.55),
]


def sample_outline():
    pts = [OUTLINE[0]]
    for node in OUTLINE[1:]:
        if len(node) == 2:
            pts.append(node)
        else:
            a = np.array(pts[-1])
            c, b = np.array(node[:2]), np.array(node[2:])
            for t in np.linspace(0, 1, 15)[1:]:
                pts.append(tuple((1-t)**2 * a + 2*(1-t)*t*c + t*t*b))
    return pts


def tinted(mask, color, opacity=1):
    layer = Image.new('RGBA', mask.size, color)
    layer.putalpha(mask.point(lambda x: round(x * opacity)))
    return layer


def make_frame(n, hot, light):
    # Give small cursors a readable light rim and align their tip to the pixel grid.
    dx, dy = ((k + 0.50) * BASE/n - p for k,p in zip(hot,TIP))
    points = [(round((x+dx)*SCALE), round((y+dy)*SCALE)) for x,y in sample_outline()]
    side = round(BASE*SCALE)
    shape = Image.new('L', (side, side))
    ImageDraw.Draw(shape).polygon(points, fill=255)
    rim_width = max(0.94, 0.90*BASE/n)
    rim = shape.copy()
    ImageDraw.Draw(rim).line(points+[points[0]], 255, width=round(2*rim_width*SCALE), joint='curve')

    yy,xx = np.mgrid[:side,:side] / SCALE
    # The blue light follows the lower edge; keep the click target visually clean.
    glow = Image.new('L',shape.size)
    glow.paste(rim,(round(1.1*SCALE),round(1.25*SCALE)))
    result = tinted(glow.filter(ImageFilter.GaussianBlur(2.8*SCALE)),(55,155,252),0.52)
    shadow = Image.new('L',shape.size)
    shadow.paste(shape,(round(0.2*SCALE),round(0.85*SCALE)))
    result.alpha_composite(tinted(shadow.filter(ImageFilter.GaussianBlur(0.85*SCALE)),(8,23,44),0.30))

    def gradient(mask, stops, pos):
        rgba = np.empty((side,side,4),dtype=np.uint8)
        for ch in range(3):
            rgba[:,:,ch] = np.interp(pos, [s[0] for s in stops], [s[1][ch] for s in stops])
        rgba[:,:,3] = np.asarray(mask)
        return Image.fromarray(rgba)

    along = (yy - dy + 0.23*(xx-dx)-7.3) / 36
    ice = [(0,(255,255,255)),(.54,(244,251,255)),(1,(185,225,255))]
    ink = [(0,(15,24,40)),(.45,(28,45,68)),(.74,(37,63,93)),(1,(65,107,148))]
    result.alpha_composite(gradient(rim, ink if light else ice, along))
    result.alpha_composite(gradient(shape, ice if light else ink, along))
    return result.resize((n,n), Image.Resampling.LANCZOS)
