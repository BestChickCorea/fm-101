#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Contact sheets of the simulator's screens: tools/sheet.py DIR OUT.png COLS NAME..."""
import os, sys
from PIL import Image, ImageDraw
d, out, cols, names = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4:]
W = Image.new("RGB", (cols * 364, ((len(names) + cols - 1) // cols) * 380), (120, 120, 120)); g = ImageDraw.Draw(W)
for i, n in enumerate(names):
    f = f"{d}/{n}.png"
    if os.path.exists(f):
        W.paste(Image.open(f).convert("RGB").resize((360, 360), 0), (i % cols * 364, i // cols * 380 + 18))
    g.text((i % cols * 364 + 4, i // cols * 380 + 3), n, fill="white")
W.save(out)
