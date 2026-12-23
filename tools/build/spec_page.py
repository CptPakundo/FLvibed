"""The Feature Tour (docs\\data\\spec\\index.html), made from its hand-written page and the options' own data.

The page is docs\\data\\spec\\tour.html: its words, its layout and which picture stands where (the maintainer, 24 Dec 2026: the tour to
the front page's standard; the rules for its words: CONTRIBUTING.md "Documents"). This tool fills in what must not be typed by hand:
the version (core\\version.h), the logo, and the list of options (docs\\data\\UI_SPEC.json, core\\game\\choices\\rows.h), and
writes index.html beside the pictures. .github\\workflows\\pages.yml puts the folder online with a release. No network, no third-party package.

Usage (the repository's Python: research\\tools\\ocr\\.venv\\Scripts\\python.exe -I):
    tools\\build\\spec_page.py           write docs\\data\\spec\\index.html
    tools\\build\\spec_page.py --check   exit 1 if a picture is missing, too big or shown nowhere, or index.html is not what the sources give
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SPEC = ROOT / "docs" / "data" / "spec"
IMG_CAP, SET_CAP = 300 * 1024, 25 * 1024 * 1024
PAGES = {"general": "General", "performance": "Performance", "audio": "Audio", "hud": "HUD"}


def read(p):
    return p.read_text(encoding="utf-8")


def word(s):
    """an option's word as a sentence has it: ALWAYS -> Always; HUD, 4x and the like stay"""
    return s[:1] + s[1:].lower() if s.isupper() and (len(s) > 3 or s in ("ON", "OFF")) else s


def own_options():
    """FLvibed's rows, from the data the game's options page is made of"""
    out = []
    for tab in json.loads(read(ROOT / "docs/data/UI_SPEC.json"))["tabs"]:
        for r in (r for sec in tab["sections"] for r in sec["rows"]):
            kind, default = r["kind"], r.get("def")
            if kind == "button":
                vals, default = "", ""
            elif kind == "toggle":
                vals, default = "On or off", "on" if default in (True, "ENABLED", "1", 1) else "off"
            elif kind == "slider":
                unit = r.get("unit") or ""
                vals, default = f"{r['min']:g} to {r['max']:g}{unit}", f"{default}{unit}"
            elif kind == "key":
                vals, default = "A key", str(default)
            else:
                vals, default = " / ".join(word(o) for o in r["options"]), word(str(default or ""))
                if r["id"] == "hud_house":   # the rest of its choices come from the installed game
                    vals += " / one of the looks in your game"
            out.append({"tab": word(tab["label"]), "name": r["label"], "help": r.get("help", ""), "vals": vals, "def": default,
                        "hde": 0, "restart": int(r.get("needs") == "restart")})
    return out


def hde_options():
    """HD Edition's installer choices (the grammar: the head of rows.h)"""
    out, page, row = [], "", None
    for line in read(ROOT / "core/game/choices/rows.h").splitlines():
        f = [x.strip() for x in line.split("|")]
        head = f[0].split()
        if len(f) < 2 or not head:
            continue
        if head[0] == "page" and len(head) == 2:
            page = head[1]
        elif head[0] == "choice" and len(f) >= 5:
            row = {"tab": PAGES.get(page, page.title()), "name": f[1], "help": f[4], "vals": [], "def": "", "hde": 1,
                   "restart": int(f[2].startswith("start")), "key": f[3]}
            out.append(row)
        elif head[0] == "value" and row:
            row["vals"].append(f[1])
            if " ".join(head[1:]) == row["key"]:
                row["def"] = f[1]
    for r in out:
        v, key = r["vals"], r.pop("key")
        r["vals"] = "On or off" if not v else " / ".join(v) if len(v) <= 8 else f"{v[0]} to {v[-1]}"
        if not v and key in ("on", "off"):
            r["def"] = key
    return out


def page():
    logo = re.sub(r"<\?xml.*?\?>|<!--.*?-->", "", read(ROOT / "docs/data/images/logo/logo-dark.svg"), flags=re.S).strip()
    version = re.search(r'#define FLV_VERSION "([^"]+)"', read(ROOT / "core/version.h")).group(1)
    options = json.dumps(own_options() + hde_options(), ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
    t = read(SPEC / "tour.html")
    for mark, text in (("logo", logo), ("version", version), ("options", options)):
        if f"<!--{mark}-->" not in t:
            raise SystemExit(f"spec_page: tour.html has no <!--{mark}-->")
        t = t.replace(f"<!--{mark}-->", text)
    return t


def pictures():
    """what tour.html shows: src="x.webp", a look ('Name','file') and a pair ('Name','file' + _cl and _h2)"""
    t = read(SPEC / "tour.html")
    out = set(re.findall(r'src="(\w+\.webp)"', t)) | {f"{a}.webp" for a in re.findall(r"'([fh]_\w+)'", t)}
    return out | {f"{a}_{s}.webp" for a in re.findall(r"'(x_\w+)'", t) for s in ("cl", "h2")}


def check():
    shown, bad = pictures(), []
    there = {f.name: f.stat().st_size for f in SPEC.glob("*") if f.name not in ("tour.html", "index.html")}
    bad += [f"shown, missing: {f}" for f in sorted(shown - set(there))]
    bad += [f"shown nowhere: {f}" for f in sorted(set(there) - shown)]
    bad += [f"over 300 KB: {f}" for f, n in there.items() if n > IMG_CAP]
    if sum(there.values()) > SET_CAP:
        bad.append("the pictures are over 25 MB together")
    if not (SPEC / "index.html").is_file() or read(SPEC / "index.html") != page():
        bad.append("index.html is not what tour.html and the options give: run tools\\build\\spec_page.py")
    print("\n".join(bad) if bad else f"spec_page: fine ({len(there)} pictures, {sum(there.values()) / 1048576:.1f} MB)")
    return 1 if bad else 0


if __name__ == "__main__":
    if "--check" not in sys.argv[1:]:
        (SPEC / "index.html").write_text(page(), encoding="utf-8", newline="\n")
    sys.exit(check())
