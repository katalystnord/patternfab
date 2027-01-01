#!/usr/bin/env python3
"""Draws PatternFab's logo, packaging/patternfab.svg: a stamp lifted off the speckle it has printed.

packaging/patternfab-small.svg, for 48 pixels and less, has fewer and smaller speckles, or the
sheet they are on is not seen.

Its colors, and the gaps between flat faces, are those of GridForge and
MatterSense. The speckles are white on any ground. Needs numpy and shapely. Run
tools/make-icons.py afterward, which makes every other icon from it.
"""
import pathlib
import numpy as np
from shapely import affinity
from shapely.geometry import Polygon, box
from shapely.ops import unary_union

GAP, MARGIN = 8, 12
TOP, THICK, PRINT = 0.2, 0.5, -1.05        # heights: the stamp's top, its thickness, the print's place
TOP_FACE, LEFT_FACE, RIGHT_FACE, LIT, SHADED, SHEET = "#f9b748", "#e46b3f", "#c94149", "#9fc63d", "#5fb55c", "#3fa0dc"
SPECKLES = [(-.55, .62, .24), (.62, -.55, .24), (.58, .58, .3), (-.05, .78, .15), (.78, -.05, .15)]     # x, y, radius
FEWER = [(-.5, .62, .2), (.62, -.5, .2), (.6, .6, .24)]
HANDLE = [(.2, .5), (.27, .36), (.4, .23), (.58, .18), (.8, .18), (.92, .25)] \
    + [(1.25 + .42 * np.sin(a), .48 * np.cos(a)) for a in np.radians(np.arange(-50, 91, 10))]           # height, radius


def seen(x, y, z):
    return ((x - y) * 86.6, (x + y) * 50 - z * 100)


def disc(x, y, z, r):
    return Polygon([seen(x + r * np.cos(a), y + r * np.sin(a), z) for a in np.linspace(0, 2 * np.pi, 48)[:-1]])


def face(points, gap=GAP):
    return Polygon([seen(*p) for p in points]).buffer(-gap / 2, join_style=2, mitre_limit=6)


low = TOP - THICK
stamp = Polygon([seen(*p) for p in [(-1, -1, TOP), (1, -1, TOP), (1, -1, low), (1, 1, low), (-1, 1, low), (-1, 1, TOP)]])
clear = stamp.buffer(GAP, join_style=2)
sheet = Polygon([seen(x, y, PRINT) for x, y in [(-1, -1), (1, -1), (1, 1), (-1, 1)]]).difference(clear)
handle = unary_union([unary_union([disc(0, 0, a, r), disc(0, 0, b, s)]).convex_hull
                      for (a, r), (b, s) in zip(HANDLE, HANDLE[1:])])
x0, y0, x1, y1 = handle.bounds
lit = box(x0 - 9, y0 - 9, (x0 + x1) / 2 + 6, y1 + 9)

for name, where in (("patternfab.svg", SPECKLES), ("patternfab-small.svg", FEWER)):
    speckles = [disc(x, y, PRINT, r).difference(clear) for x, y, r in where]
    shapes = [(sheet, SHEET)] + [(s, "#ffffff") for s in speckles] + [
        (face([(-1, -1, TOP), (1, -1, TOP), (1, 1, TOP), (-1, 1, TOP)]).difference(handle.buffer(GAP)), TOP_FACE),
        (face([(-1, 1, TOP), (1, 1, TOP), (1, 1, low), (-1, 1, low)]), LEFT_FACE),
        (face([(1, -1, TOP), (1, 1, TOP), (1, 1, low), (1, -1, low)]), RIGHT_FACE),
        (handle.intersection(lit), LIT), (handle.difference(lit), SHADED)]

    bounds = np.array([s.bounds for s, _ in shapes])
    least, most = bounds[:, :2].min(0), bounds[:, 2:].max(0)
    k = (256 - 2 * MARGIN) / (most - least).max()
    shift = 128 - k * (least + most) / 2
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">',
           "  <!-- PatternFab: a stamp lifted off the speckle it has printed. tools/make-logo.py draws it. -->"]
    for shape, fill in shapes:
        shape = affinity.affine_transform(shape, [k, 0, 0, k, *shift]).simplify(0.04)
        path = ""
        for part in getattr(shape, "geoms", [shape]):
            for ring in [part.exterior, *part.interiors]:
                path += "M" + " L".join("%.1f %.1f" % p for p in list(ring.coords)[:-1]) + " Z"
        out.append(f'  <path fill-rule="evenodd" fill="{fill}" d="{path}"/>')
    target = pathlib.Path(__file__).resolve().parent.parent / "packaging" / name
    target.write_text("\n".join(out) + "\n</svg>\n")
    print("make-logo: wrote", target)
