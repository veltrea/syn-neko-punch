#!/usr/bin/env python3
"""Turn the lines printed by trace.cpp into the screen pictures, then into a GIF.

  python3 tools/demo/render.py <trace.txt> <fps> <out.gif> [<screenshot.png> <frame>]

Every frame is put together the way the MPC does it: assets/bg.png, then each picture of
ui.json at its x, y, showing the strip frame given by its parameter's value. The MPC also
draws the four knobs at the top; they come from the MPC's own kit, so they are not drawn
here, and the empty strip above the cats is cut off.
"""
import json
import os
import sys

from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
TOP = 104            # rows above this hold only the MPC's knobs
GIF_WIDTH = 800


def strip_frames(path, count):
    im = Image.open(path).convert("RGBA")
    h = im.height // count
    return [im.crop((0, i * h, im.width, (i + 1) * h)) for i in range(count)]


def main():
    trace, fps, out_gif = sys.argv[1], float(sys.argv[2]), sys.argv[3]
    shot, shot_frame = (sys.argv[4], int(sys.argv[5])) if len(sys.argv) > 5 else (None, -1)

    ui = json.load(open(os.path.join(ROOT, "ui.json")))
    page = ui["pages"][0]
    assets = os.path.join(ROOT, "assets")
    bg = Image.open(os.path.join(assets, page["background"])).convert("RGBA")
    strips = {
        "white_key.png": strip_frames(os.path.join(assets, "white_key.png"), 2),
        "black_key.png": strip_frames(os.path.join(assets, "black_key.png"), 2),
        "cat.png": strip_frames(os.path.join(assets, "cat.png"), 28),
    }

    frames = []
    for line in open(trace):
        v = [int(x) for x in line.split()]
        n, keys, cats = v[0], v[1:26], v[26:51]
        im = bg.copy()
        # Same order as ui.json: white keys, black keys, then the cats on top.
        for p in page["pictures"]:
            kind, num = p["param"].split()
            value = keys[int(num) - 1] if kind == "Key" else cats[int(num) - 1]
            pic = strips[p["image"]][value]
            im.alpha_composite(pic, (p["x"], p["y"]))
        if n == shot_frame and shot:
            im.convert("RGB").save(shot)
        crop = im.crop((0, TOP, im.width, im.height)).convert("RGB")
        h = round(crop.height * GIF_WIDTH / crop.width)
        frames.append(crop.resize((GIF_WIDTH, h), Image.LANCZOS))

    # One palette for all frames keeps the colours steady.
    pal = frames[len(frames) // 2].quantize(colors=128, method=Image.Quantize.MEDIANCUT)
    gif = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    gif[0].save(out_gif, save_all=True, append_images=gif[1:], duration=round(1000 / fps),
                loop=0, optimize=True, disposal=1)
    print(f"{len(frames)} frames -> {out_gif} ({os.path.getsize(out_gif) // 1024} KB)")


if __name__ == "__main__":
    main()
