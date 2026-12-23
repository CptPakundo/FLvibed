"""The card's two resolves (audit 341_ "C6d"): is every pixel where a bench picture misses the game's frame one of the two
ways the card resolves an 8x4 block of the 8x multisampled back buffer?

Under dxwrapper's supersampling the test machine's NVIDIA card downsamples each 8x4-pixel block of the back
buffer in one of two ways: the gamma-correct mean of the pixel's samples (the lighter value) or their plain mean (the darker
one). Which block gets which changes from frame to frame with identical calls on one device, in the bench and in the game
(docs\\game\\rendering.md "The card's two resolves"). So a picture of the bench and a frame of the game with the same samples
still differ where their blocks were resolved differently, and no pixel rule on one picture can pass them.

Given the game's frame and a set of bench pictures of the same calls (flbench classic replay with FLBENCH_REPEAT /
FLBENCH_REPEAT_DUMP, best with FLBENCH_CHUNK=1 sets among them: more calls, more blocks in the other state), per pixel:
  equal      some picture gives the game's value (every channel within the tolerance)
  bracket    no picture does, but the game's value lies between the plain mean and the gamma-correct mean the pixel can have.
             Either the bench held the gamma-correct state and the game the plain one: at most the lightest bench value g, at
             least the plain mean of the two-colour mix that has g as its gamma-correct mean (the colours: the darkest and
             lightest of the bench's values in the 5x5 round the pixel; a pixel of more colours lies above it), and no pixel
             of its 8x4 block lighter than its g. Or the other way round: at least the darkest bench value, at most the
             gamma-correct mean of the mix that has it as its plain mean, no pixel of the block darker. One block, one
             resolve: a shifted or wrong draw moves pixels both ways
  left       neither: not the card's resolve - a real difference
usage: resolve_states.py <game bmp> <bench bmp or glob> ... [--tol 2] [--list] [--mask <png>]
Prints the counts; --list names the left pixels by block. --mask: only the mask's white pixels are judged (the pixels the
element check judged, classic_compare.py --write-cmp: the rule's second reference holds to the same pixels as its first; a
miss outside them is another draw's, replayed from the game's calls - audit 326_ "PROOFS 4"); the blocks are still read whole.
Exit 0: nothing left; 4: pixels left; 1: an error."""
import glob
import os
import sys

import numpy as np
from PIL import Image


def rgb(p):
    if not os.path.exists(p):  # (the frame's .png / .bmp twin: the bench writes PNG, older runs wrote BMP)
        stem, ext = os.path.splitext(p)
        twin = stem + {".bmp": ".png", ".png": ".bmp"}.get(ext.lower(), ext)
        p = twin if os.path.exists(twin) else p
    return np.array(Image.open(p).convert("RGB"), dtype=np.float32)


def dec(c):
    c = c / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def enc(v):
    return 255.0 * np.where(v <= 0.0031308, v * 12.92, 1.055 * np.maximum(v, 1e-12) ** (1 / 2.4) - 0.055)


def in_block(mask):
    """a pixel's 8x4 block (the card's unit, from the picture's origin) holds a pixel of the mask"""
    h, w = mask.shape
    out = np.zeros((h, w), bool)
    hh, ww = h - h % 4, w - w % 8
    blocks = mask[:hh, :ww].reshape(hh // 4, 4, ww // 8, 8).any(3).any(1)
    out[:hh, :ww] = np.repeat(np.repeat(blocks, 4, 0), 8, 1)
    out[hh:], out[:, ww:] = mask[hh:], mask[:, ww:]
    return out


def spread5(a, fn):
    """fn (min or max) over the 5x5 round each pixel, per channel"""
    h, w = a.shape[:2]
    pad = np.pad(a, ((2, 2), (2, 2), (0, 0)), mode="edge")
    out = a.copy()
    for dy in range(5):
        for dx in range(5):
            out = fn(out, pad[dy:dy + h, dx:dx + w])
    return out


def judge(game, pictures, tol=2.0):
    """pictures: an iterable of arrays like game (read one at a time: a 4K set does not fit at once)
    -> (first picture's misses, equal mask, bracket mask, left mask)"""
    first = g = lo = None
    equal = np.zeros(game.shape[:2], bool)
    for p in pictures:
        if p.shape != game.shape:
            raise ValueError("a bench picture's size differs from the game's frame")
        near = np.abs(p - game).max(2) <= tol
        if first is None:
            first, g, lo = ~near, p.copy(), p.copy()
        equal |= near
        g = np.maximum(g, p)
        lo = np.minimum(lo, p)
    c0, c1 = spread5(lo, np.minimum), spread5(g, np.maximum)
    span = np.maximum(dec(c1) - dec(c0), 1e-9)
    # the bench's lightest value as the gamma-correct state: the plain mean of the two-colour mix that has it
    plain = c0 + np.clip((dec(g) - dec(c0)) / span, 0.0, 1.0) * (c1 - c0)
    # the bench's darkest value as the plain state: the gamma-correct mean of the two-colour mix that has it
    gamma = enc(dec(c0) + np.clip((lo - c0) / np.maximum(c1 - c0, 1e-9), 0.0, 1.0) * (dec(c1) - dec(c0)))
    lighter, darker = (game > g + tol).any(2), (game < lo - tol).any(2)
    as_plain = ((game <= g + tol) & (game >= plain - tol)).all(2) & ~in_block(lighter)
    as_gamma = ((game >= lo - tol) & (game <= gamma + tol)).all(2) & ~in_block(darker)
    bracket = ~equal & (as_plain | as_gamma)
    return first, equal, bracket, ~equal & ~bracket


def main(argv):
    tol, names, listing, mask_path = 2.0, [], False, ""
    i = 1
    while i < len(argv):
        if argv[i] == "--tol":
            tol = float(argv[i + 1])
            i += 2
        elif argv[i] == "--mask":
            mask_path = argv[i + 1]
            i += 2
        elif argv[i] == "--list":
            listing = True
            i += 1
        else:
            names.append(argv[i])
            i += 1
    if len(names) < 2:
        print(__doc__)
        return 1
    game = rgb(names[0])
    files = [p for n in names[1:] for p in (sorted(glob.glob(n)) or [n])]
    try:
        first, equal, bracket, left = judge(game, (rgb(p) for p in files), tol)
    except (OSError, ValueError) as e:
        print(e)
        return 1
    where = ""
    if mask_path:
        try:
            m = np.array(Image.open(mask_path).convert("L")) > 127
        except OSError as e:
            print(e)
            return 1
        if m.shape != game.shape[:2]:
            print("the mask's size differs from the game's frame")
            return 1
        first, equal, bracket, left = first & m, equal | ~m, bracket & m, left & m
        where = f" (the {int(m.sum())} px the element check judged)"
    print(f"{len(files)} bench pictures; the first misses the game at {int(first.sum())} px (over {tol:g}){where}; "
          f"no picture equal at {int((~equal).sum())}: by the two resolves {int(bracket.sum())}, left {int(left.sum())}")
    if listing:
        seen = {}
        for y, x in zip(*np.nonzero(left)):
            seen.setdefault((int(y) // 4 * 4, int(x) // 8 * 8), []).append((int(x), int(y)))
        for (by, bx), px in sorted(seen.items()):
            x, y = px[0]
            print(f"  block x{bx} y{by}: {len(px)} px, first ({x},{y}) game {tuple(int(v) for v in game[y, x])}")
    return 4 if left.any() else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
