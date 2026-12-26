"""Gathers the rendered pieces into art/images, which is built into the plugin. Usage: pack.py rendered_folder. The knobs and switches are Plucked Sound's."""
import sys, os
from PIL import Image
import numpy as np
src = sys.argv[1]; dst = os.path.join(os.path.dirname(os.path.abspath(__file__)), "images"); os.makedirs(dst, exist_ok=True)
load = lambda n: Image.open(os.path.join(src, n + ".png")).convert("RGBA")
for n in ("window", "alu", "brass"): i = load(n); b = Image.new("RGBA", i.size, (0, 0, 0, 255) if n == "window" else i.getpixel((i.width // 2, 40))); b.alpha_composite(i); b.convert("RGB").save(os.path.join(dst, n + ".jpg"), quality=91)
load("pen").save(os.path.join(dst, "pen.png"))
for n in ("lever", "plug"):                        # a soft, round end to the shadow
    a = np.asarray(load(n)).astype(float); h, w = a.shape[:2]; y, x = np.mgrid[:h, :w]; a[..., 3] *= np.clip((.98 - np.hypot((x + .5) / w * 2 - 1, (y + .5) / h * 2 - 1)) / .4, 0, 1); Image.fromarray(a.round().astype("uint8"), "RGBA").save(os.path.join(dst, n + ".png"))
