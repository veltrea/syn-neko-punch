#!/usr/bin/env python3
"""Draw Neko Punch's screen pictures into ../assets/.

  bg.png         1280 x 628 page background (title, shelf, keyboard frame)
  white_key.png  76 x 208 per frame, 2 frames: off, lit
  black_key.png  44 x 125 per frame, 2 frames: off, lit
  cat.png        216 x 310 per frame, 28 frames: none, sit, punch left, punch right, then a
                 head-first dive to the right rising at heights 0..5, falling at heights 0..5,
                 then the same two to the left

The cat is an original drawing. Layout numbers are shared with layout() below, which also
prints the "pictures" list for ui.json (python3 make_art.py --ui).
"""
import json
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(HERE, "..", "assets")

W, H = 1280, 628
KEY_X0, KEY_Y = 70, 410          # left edge and top of the keyboard
WHITE_W, WHITE_H = 76, 208
BLACK_W, BLACK_H = 44, 125
CAT_W, POSE_H = 216, 240         # one pose; 216 keeps the frames on the page at the end keys
DIVE_W, DIVE_SCALE = 264, 0.85   # the dive is drawn wider, then shrunk to fit CAT_W
CAT_FOOT_POSE = 220              # y inside a drawn pose that is the top of the keys
JUMP_STEP, JUMP_LEVELS = 14, 6   # heights 0..5 above the keys, 14 px apart
DIVE_TILT = 12                   # degrees the diving cat tilts nose-up while rising, nose-down falling
CAT_H = POSE_H + JUMP_STEP * (JUMP_LEVELS - 1)    # frame height in cat.png
CAT_FOOT = CAT_FOOT_POSE + JUMP_STEP * (JUMP_LEVELS - 1)
CAT_Y = KEY_Y - CAT_FOOT         # frame top on the page
N_KEYS = 25
S = 4                            # supersampling for smooth edges

BG = (34, 30, 46)
PANEL = (22, 20, 30)
FUR = (240, 160, 72)
FUR_DARK = (205, 120, 45)
CREAM = (252, 232, 200)
INK = (40, 28, 26)
PINK = (240, 140, 150)
LIT = (255, 196, 70)

FONT = "/System/Library/Fonts/Supplemental/Arial Rounded Bold.ttf"

WHITE_STEPS = (0, 2, 4, 5, 7, 9, 11)


def key_geometry(k):
    """(is_black, x, center) of key k (0 = the leftmost C)."""
    octave, step = divmod(k, 12)
    if step in WHITE_STEPS:
        wi = octave * 7 + WHITE_STEPS.index(step)
        x = KEY_X0 + wi * WHITE_W
        return False, x, x + WHITE_W // 2
    left = octave * 7 + WHITE_STEPS.index(step - 1)     # the white key to its left
    c = KEY_X0 + (left + 1) * WHITE_W
    return True, c - BLACK_W // 2, c


def font(px):
    try:
        return ImageFont.truetype(FONT, px)
    except OSError:
        return ImageFont.load_default()


# ----------------------------------------------------------------------------- background
def make_bg():
    im = Image.new("RGB", (W * S, H * S), BG)
    d = ImageDraw.Draw(im)
    # Soft dots like a wallpaper
    for y in range(150, 400, 36):
        for x in range(20 + (y // 36 % 2) * 18, W, 36):
            d.ellipse([(x - 2) * S, (y - 2) * S, (x + 2) * S, (y + 2) * S], fill=(46, 41, 62))
    # Title
    f = font(34 * S)
    text = "NEKO PUNCH"
    tw = d.textlength(text, font=f)
    d.text(((W * S - tw) / 2, 140 * S), text, font=f, fill=(255, 210, 120))
    # Keyboard frame and the shelf the cat sits on
    d.rounded_rectangle([(KEY_X0 - 20) * S, (KEY_Y - 14) * S, (KEY_X0 + 15 * WHITE_W + 20) * S, (H + 20) * S],
                        radius=16 * S, fill=PANEL)
    d.rectangle([(KEY_X0 - 20) * S, (KEY_Y - 14) * S, (KEY_X0 + 15 * WHITE_W + 20) * S, (KEY_Y - 4) * S],
                fill=(120, 60, 50))
    im = im.resize((W, H), Image.LANCZOS)
    im.save(os.path.join(ASSETS, "bg.png"))


# ----------------------------------------------------------------------------- keys
def make_keys():
    def strip(w, h, colours, radius, shade):
        im = Image.new("RGBA", (w * S, h * 2 * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        for f, col in enumerate(colours):
            top = f * h * S
            d.rounded_rectangle([1 * S, top, (w - 1) * S, top + (h - 1) * S], radius=radius * S, fill=col,
                                outline=(20, 18, 24), width=2 * S)
            d.rectangle([3 * S, top + (h - 10) * S, (w - 3) * S, top + (h - 4) * S], fill=shade[f])
        return im.resize((w, h * 2), Image.LANCZOS)

    strip(WHITE_W, WHITE_H, [(244, 242, 236), LIT], 6, [(214, 212, 206), (230, 170, 50)]).save(
        os.path.join(ASSETS, "white_key.png"))
    strip(BLACK_W, BLACK_H, [(30, 28, 34), (235, 150, 40)], 5, [(60, 58, 66), (200, 120, 30)]).save(
        os.path.join(ASSETS, "black_key.png"))


# ----------------------------------------------------------------------------- cat
def ell(d, cx, cy, rx, ry, **kw):
    d.ellipse([(cx - rx) * S, (cy - ry) * S, (cx + rx) * S, (cy + ry) * S], **kw)


def poly(d, pts, **kw):
    d.polygon([(x * S, y * S) for x, y in pts], **kw)


def line(d, pts, width, **kw):
    d.line([(x * S, y * S) for x, y in pts], width=width * S, **kw)


def paw(d, x, y):
    ell(d, x, y, 13, 10, fill=CREAM, outline=INK, width=2 * S)
    for dx in (-6, 0, 6):
        line(d, [(x + dx, y + 2), (x + dx, y + 7)], 1, fill=INK)


def arm(d, x0, y0, x1, y1):
    line(d, [(x0, y0), (x1, y1)], 18, fill=INK)
    line(d, [(x0, y0), (x1, y1)], 14, fill=FUR)


def draw_cat(pose):
    im = Image.new("RGBA", (CAT_W * S, POSE_H * S), (0, 0, 0, 0))
    if pose == "none":
        return im.resize((CAT_W, POSE_H), Image.LANCZOS)
    d = ImageDraw.Draw(im)
    cx = CAT_W // 2
    lean = 0 if pose == "sit" else 10          # the body drops a little when punching
    by = 160 + lean                            # body centre
    hy = 92 + lean                             # head centre
    # Tail
    tail = [(cx + 34, by + 40), (cx + 58, by + 20), (cx + 62, by - 10), (cx + 52, by - 30)]
    line(d, tail, 14, fill=INK, joint="curve")
    line(d, tail, 10, fill=FUR_DARK, joint="curve")
    # Body
    ell(d, cx, by, 44, 52, fill=FUR, outline=INK, width=3 * S)
    ell(d, cx, by + 10, 24, 34, fill=CREAM)
    # Arms and paws
    if pose == "sit":
        paw(d, cx - 18, CAT_FOOT_POSE - 8)
        paw(d, cx + 18, CAT_FOOT_POSE - 8)
    else:
        hit_left = pose == "punchL"
        sx = -1 if hit_left else 1
        # the hitting arm goes straight down onto the key
        arm(d, cx + sx * 26, by - 14, cx + sx * 8, CAT_FOOT_POSE + 4)
        paw(d, cx + sx * 8, CAT_FOOT_POSE + 6)
        # the other arm is pulled back up for the next one
        arm(d, cx - sx * 30, by - 10, cx - sx * 54, hy + 10)
        paw(d, cx - sx * 54, hy + 6)
        # impact marks
        for a in (-50, -20, 20, 50):
            r = math.radians(a + 90)
            px, py = cx + sx * 8, CAT_FOOT_POSE + 6
            line(d, [(px + 18 * math.cos(r) * 1.3, py - 4 - 14 * math.sin(r)),
                     (px + 28 * math.cos(r) * 1.3, py - 4 - 22 * math.sin(r))], 2, fill=(255, 230, 120))
    # Head
    poly(d, [(cx - 40, hy - 14), (cx - 34, hy - 58), (cx - 8, hy - 36)], fill=FUR, outline=INK, width=3 * S)
    poly(d, [(cx + 40, hy - 14), (cx + 34, hy - 58), (cx + 8, hy - 36)], fill=FUR, outline=INK, width=3 * S)
    poly(d, [(cx - 32, hy - 22), (cx - 30, hy - 46), (cx - 14, hy - 34)], fill=PINK)
    poly(d, [(cx + 32, hy - 22), (cx + 30, hy - 46), (cx + 14, hy - 34)], fill=PINK)
    ell(d, cx, hy, 46, 38, fill=FUR, outline=INK, width=3 * S)
    # stripes
    for dx in (-10, 0, 10):
        line(d, [(cx + dx, hy - 37), (cx + dx * 0.8, hy - 26)], 3, fill=FUR_DARK)
    ell(d, cx, hy + 14, 20, 13, fill=CREAM)
    # Face
    if pose == "sit":
        ell(d, cx - 17, hy - 2, 6, 8, fill=INK)
        ell(d, cx + 17, hy - 2, 6, 8, fill=INK)
        ell(d, cx - 15, hy - 5, 2, 2, fill=(255, 255, 255))
        ell(d, cx + 19, hy - 5, 2, 2, fill=(255, 255, 255))
    else:   # squeezed "> <" eyes: trying hard
        line(d, [(cx - 24, hy - 8), (cx - 13, hy - 2), (cx - 24, hy + 4)], 3, fill=INK, joint="curve")
        line(d, [(cx + 24, hy - 8), (cx + 13, hy - 2), (cx + 24, hy + 4)], 3, fill=INK, joint="curve")
    poly(d, [(cx - 5, hy + 7), (cx + 5, hy + 7), (cx, hy + 12)], fill=PINK)
    line(d, [(cx - 9, hy + 14), (cx - 4.5, hy + 19), (cx, hy + 14), (cx + 4.5, hy + 19), (cx + 9, hy + 14)], 2, fill=INK, joint="curve")
    if pose != "sit":
        ell(d, cx, hy + 22, 5, 4, fill=(150, 40, 50))     # open mouth: "nya!"
    for sy in (-1, 1):
        for dy in (0, 6):
            line(d, [(cx + sy * 22, hy + 12 + dy), (cx + sy * 50, hy + 8 + dy * 1.6)], 1, fill=INK)
    return im.resize((CAT_W, POSE_H), Image.LANCZOS)


def head(d, cx, hy, eyes, mouth):
    """Ears, head and face. eyes: 'happy' (^ ^) or 'wide'; mouth: 'open' or 'o'."""
    poly(d, [(cx - 40, hy - 14), (cx - 34, hy - 58), (cx - 8, hy - 36)], fill=FUR, outline=INK, width=3 * S)
    poly(d, [(cx + 40, hy - 14), (cx + 34, hy - 58), (cx + 8, hy - 36)], fill=FUR, outline=INK, width=3 * S)
    poly(d, [(cx - 32, hy - 22), (cx - 30, hy - 46), (cx - 14, hy - 34)], fill=PINK)
    poly(d, [(cx + 32, hy - 22), (cx + 30, hy - 46), (cx + 14, hy - 34)], fill=PINK)
    ell(d, cx, hy, 46, 38, fill=FUR, outline=INK, width=3 * S)
    for dx in (-10, 0, 10):
        line(d, [(cx + dx, hy - 37), (cx + dx * 0.8, hy - 26)], 3, fill=FUR_DARK)
    ell(d, cx, hy + 14, 20, 13, fill=CREAM)
    if eyes == "happy":
        for sx in (-1, 1):
            line(d, [(cx + sx * 24, hy), (cx + sx * 17, hy - 8), (cx + sx * 10, hy)], 3, fill=INK, joint="curve")
    else:
        for sx in (-1, 1):
            ell(d, cx + sx * 17, hy - 3, 8, 10, fill=INK)
            ell(d, cx + sx * 17 + 3, hy - 7, 3, 3, fill=(255, 255, 255))
    poly(d, [(cx - 5, hy + 7), (cx + 5, hy + 7), (cx, hy + 12)], fill=PINK)
    if mouth == "open":
        ell(d, cx, hy + 20, 7, 6, fill=(150, 40, 50), outline=INK, width=2 * S)
    else:
        ell(d, cx, hy + 20, 4, 5, fill=(150, 40, 50), outline=INK, width=2 * S)
    for sy in (-1, 1):
        for dy in (0, 6):
            line(d, [(cx + sy * 22, hy + 12 + dy), (cx + sy * 50, hy + 8 + dy * 1.6)], 1, fill=INK)


def draw_dive(d):
    """A cat flying head first to the right, both front paws stretched out in front."""
    cx = DIVE_W // 2
    by = 168                       # body centre height
    hx, hy = cx + 50, by - 12      # head centre
    # Tail streams out behind
    tail = [(cx - 56, by - 4), (cx - 84, by - 18), (cx - 100, by - 40), (cx - 112, by - 44)]
    line(d, tail, 14, fill=INK, joint="curve")
    line(d, tail, 10, fill=FUR_DARK, joint="curve")
    # Hind legs stretched back
    for (y0, y1) in ((by + 8, by + 22), (by + 18, by + 34)):
        arm(d, cx - 40, y0, cx - 86, y1)
        paw(d, cx - 90, y1 + 1)
    # Body, lying flat
    ell(d, cx - 8, by, 58, 30, fill=FUR, outline=INK, width=3 * S)
    ell(d, cx - 4, by + 12, 36, 14, fill=CREAM)
    for dx in (-30, -16, -2):
        line(d, [(cx + dx, by - 29), (cx + dx - 4, by - 18)], 3, fill=FUR_DARK)
    # Front legs reach forward past the head
    reach = [(by - 20, hy - 30), (by + 4, hy + 34)]
    for (y0, y1) in reach:
        arm(d, cx + 22, y0, cx + 104, y1)
    head(d, hx, hy, "wide", "open")
    for (_y0, y1) in reach:
        paw(d, cx + 106, y1)
    # Speed lines behind
    for i, y in enumerate((by - 34, by + 2, by + 36)):
        line(d, [(cx - 118 + i * 6, y), (cx - 100 + i * 6, y)], 2, fill=(255, 230, 120))


def dive_pose(direction, rising):
    """The dive drawing, tilted for rising or falling, facing 'R' or 'L'."""
    im = Image.new("RGBA", (DIVE_W * S, POSE_H * S), (0, 0, 0, 0))
    draw_dive(ImageDraw.Draw(im))
    im = im.resize((DIVE_W, POSE_H), Image.LANCZOS)
    im = im.rotate(DIVE_TILT if rising else -DIVE_TILT, resample=Image.BICUBIC, center=(DIVE_W // 2, 168))
    # shrink about the body centre, keeping the belly line where it was, and cut to CAT_W
    w, h = int(DIVE_W * DIVE_SCALE), int(POSE_H * DIVE_SCALE)
    small = im.resize((w, h), Image.LANCZOS)
    im = Image.new("RGBA", (CAT_W, POSE_H), (0, 0, 0, 0))
    im.alpha_composite(small, ((CAT_W - w) // 2, int(168 - 168 * DIVE_SCALE) + 8))
    if direction == "L":
        im = im.transpose(Image.FLIP_LEFT_RIGHT)
    return im


def frame_list():
    """(pose, height level) of every frame in cat.png, in the order of the Cat parameters' values."""
    out = [("none", 0), ("sit", 0), ("punchL", 0), ("punchR", 0)]
    for direction in ("R", "L"):
        out += [("dive%s_up" % direction, lv) for lv in range(JUMP_LEVELS)]
        out += [("dive%s_down" % direction, lv) for lv in range(JUMP_LEVELS)]
    return out


def make_cat():
    frames = frame_list()
    strip = Image.new("RGBA", (CAT_W, CAT_H * len(frames)), (0, 0, 0, 0))
    cache = {}
    top_on_ground = CAT_H - POSE_H
    for i, (pose, lv) in enumerate(frames):
        if pose not in cache:
            cache[pose] = dive_pose(pose[4], pose.endswith("up")) if pose.startswith("dive") else draw_cat(pose)
        strip.paste(cache[pose], (0, i * CAT_H + top_on_ground - lv * JUMP_STEP))
    strip.save(os.path.join(ASSETS, "cat.png"))


# ----------------------------------------------------------------------------- ui.json pictures
def pictures():
    out = []
    keys = [key_geometry(k) for k in range(N_KEYS)]
    for k, (black, x, _c) in enumerate(keys):          # white keys first, black keys drawn over them
        if not black:
            out.append({"image": "white_key.png", "param": "Key %02d" % (k + 1), "x": x, "y": KEY_Y})
    for k, (black, x, _c) in enumerate(keys):
        if black:
            out.append({"image": "black_key.png", "param": "Key %02d" % (k + 1), "x": x, "y": KEY_Y})
    for k, (_b, _x, c) in enumerate(keys):
        out.append({"image": "cat.png", "param": "Cat %02d" % (k + 1), "x": c - CAT_W // 2, "y": CAT_Y})
    return out


if __name__ == "__main__":
    os.makedirs(ASSETS, exist_ok=True)
    if "--ui" in sys.argv:
        print(json.dumps(pictures(), indent=2))
        sys.exit(0)
    make_bg()
    make_keys()
    make_cat()
    print("wrote", ", ".join(sorted(os.listdir(ASSETS))))
