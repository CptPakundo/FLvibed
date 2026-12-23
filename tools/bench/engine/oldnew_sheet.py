"""OLD beside NEW, one phone-readable sheet (the docked pages' pictures for the maintainer).

    python -I tools\\bench\\engine\\oldnew_sheet.py <spec.json>

The spec: {"out": "<png>", "title": "...", "width": 1800, "rows": [{"caption": "what changed", "tiles": [{"label": "OLD 1920x1080 ...",
"path": "<png>", "crop": [x0, y0, x1, y1]}, ...]}, ...]}. Each row's tiles stand side by side, scaled to share the sheet's width (never
letterboxed: a tile is its crop, scaled), each under its label in large letters; the row's caption under it. Paths are taken as given
(relative to the current folder). Exit 0 written; 1 a picture or the spec does not read. Nothing is judged here: the sheet only shows.
"""
import json
import sys

from PIL import Image, ImageDraw, ImageFont

FONT = "C:/Windows/Fonts/arialbd.ttf"


def font(px):
    try:
        return ImageFont.truetype(FONT, px)
    except OSError:
        return ImageFont.load_default()


def wrap(draw, text, f, width):
    lines, line = [], ""
    for word in text.split():
        probe = (line + " " + word).strip()
        if draw.textlength(probe, font=f) <= width or not line:
            line = probe
        else:
            lines.append(line)
            line = word
    if line:
        lines.append(line)
    return lines


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 1
    try:
        spec = json.load(open(argv[1], encoding="utf-8"))
        width = int(spec.get("width", 1800))
        gap, pad = 16, 24
        big, mid = font(int(spec.get("label_px", 40))), font(int(spec.get("caption_px", 34)))
        probe = ImageDraw.Draw(Image.new("RGB", (8, 8)))
        parts = []  # (kind, payload, height)
        title = wrap(probe, spec.get("title", ""), font(48), width - 2 * pad)
        parts.append(("text", (title, font(48), (255, 255, 255)), 60 * len(title) + pad))
        for row in spec["rows"]:
            tiles = []
            for t in row["tiles"]:
                im = Image.open(t["path"]).convert("RGB")
                if t.get("crop"):
                    im = im.crop(tuple(t["crop"]))
                tiles.append((t["label"], im))
            each = (width - 2 * pad - gap * (len(tiles) - 1)) // len(tiles)
            scaled, label_h = [], 0
            for label, im in tiles:
                s = each / im.width
                scaled.append((wrap(probe, label, big, each), im.resize((each, max(1, round(im.height * s))), Image.LANCZOS)))
                label_h = max(label_h, 48 * len(scaled[-1][0]))
            img_h = max(im.height for _, im in scaled)
            parts.append(("tiles", (scaled, each, label_h), label_h + img_h + gap))
            cap = wrap(probe, row.get("caption", ""), mid, width - 2 * pad)
            if cap:
                parts.append(("text", (cap, mid, (255, 214, 90)), 42 * len(cap) + gap))
        sheet = Image.new("RGB", (width, sum(h for _, _, h in parts) + pad), (18, 20, 28))
        d = ImageDraw.Draw(sheet)
        y = pad
        for kind, payload, h in parts:
            if kind == "text":
                lines, f, col = payload
                for i, ln in enumerate(lines):
                    d.text((pad, y + i * (h - gap) // max(1, len(lines))), ln, font=f, fill=col)
            else:
                scaled, each, label_h = payload
                for i, (lines, im) in enumerate(scaled):
                    x = pad + i * (each + gap)
                    for j, ln in enumerate(lines):
                        d.text((x, y + j * 48), ln, font=big, fill=(140, 220, 255) if ln.startswith("NEW") else (255, 255, 255))
                    sheet.paste(im, (x, y + label_h))
                    d.rectangle([x - 2, y + label_h - 2, x + im.width + 1, y + label_h + im.height + 1], outline=(90, 90, 110), width=2)
            y += h
        sheet.save(spec["out"])
        print("written", spec["out"], sheet.size)
        return 0
    except (OSError, KeyError, ValueError) as e:
        print("oldnew_sheet:", e)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
