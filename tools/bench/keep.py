"""Keep: an edit tried on the design bench written back into the source, as a hand edit would write it (audit 321_ section 6,
unit B6; the window's Keep button and `flbench keep` run this).

A layout number (`<preset>.<context>.<element>.<key>`, the names `flbench layout-names` lists, core\\ui_meta.h kNums_<preset>)
is written into docs\\data\\UI_SPEC.json at the one token the generator reads it from, nothing else of the file touched (its
bytes, its line ends, its order stay); then tools\\research\\ui_meta.py regenerates core\\ui_meta.h, as after a hand edit. A code
constant (`tune.<name>`, FLV_TUNE: core\\ui\\tune.h) is written into its source at its line: the literal inside its
FLV_TUNE_F(...) and nothing else.

Where a name lives, as the generator walks the spec (tools\\research\\ui_meta.py gen_hud2): hud2_presets.presets[id = preset]
.contexts[context].elements[] - the first element of that id holding that key, the one the code's Num() finds first;
context "reticle": the preset's "reticle" / "cruise_row" object (a list's i-th number is key_i); context "bundle":
hud2_presets.bundles.<existing|new>.<key>, the preset's column.

A number is written the way a person types it: an integer stays an integer when the new value is whole, else the
shortest decimal that reads back as the same double (Python's repr: 0.12, not 0.12000000000000001); a literal with an f
suffix keeps it.

Usage (research\\tools\\ocr\\.venv\\Scripts\\python.exe -I):
    keep.py [--root <FLvibed folder>] [--dry] [--json] [--record <folder>] <name>=<value> ...
        --dry     only the diff (what would change), nothing written
        --record  also write the diff and the names into <folder>\\keep_<time>.txt (the window's record; never a commit)
Exit 0 kept (or, --dry, would keep); 1 an argument or a name that is not there; 2 the generator failed (the spec is
written back as it was).
"""
import datetime
import difflib
import importlib.util
import json
import os
import re
import subprocess
import sys


# ---- a JSON text read with every value's place (start, end), so one token can be replaced and nothing else moves
class Node:
    __slots__ = ("kind", "start", "end", "value", "items")

    def __init__(self, kind, start, end, value=None, items=None):
        self.kind, self.start, self.end, self.value, self.items = kind, start, end, value, items

    def get(self, key):
        if self.kind == "object":
            for k, v in self.items:
                if k == key:
                    return v
        return None


_NUM = re.compile(r"-?(?:0|[1-9]\d*)(?:\.\d+)?(?:[eE][+-]?\d+)?")
_WS = " \t\r\n"


def parse(text):
    pos = [0]

    def ws():
        while pos[0] < len(text) and text[pos[0]] in _WS:
            pos[0] += 1

    def string():
        start = pos[0]
        out = json.decoder.scanstring(text, start + 1)
        pos[0] = out[1]
        return out[0], start

    def value():
        ws()
        c = text[pos[0]]
        start = pos[0]
        if c == "{":
            pos[0] += 1
            items = []
            ws()
            if text[pos[0]] == "}":
                pos[0] += 1
                return Node("object", start, pos[0], items=items)
            while True:
                ws()
                k, _ = string()
                ws()
                if text[pos[0]] != ":":
                    raise ValueError("':' expected at %d" % pos[0])
                pos[0] += 1
                items.append((k, value()))
                ws()
                if text[pos[0]] == ",":
                    pos[0] += 1
                    continue
                if text[pos[0]] == "}":
                    pos[0] += 1
                    return Node("object", start, pos[0], items=items)
                raise ValueError("',' or '}' expected at %d" % pos[0])
        if c == "[":
            pos[0] += 1
            items = []
            ws()
            if text[pos[0]] == "]":
                pos[0] += 1
                return Node("array", start, pos[0], items=items)
            while True:
                items.append(value())
                ws()
                if text[pos[0]] == ",":
                    pos[0] += 1
                    continue
                if text[pos[0]] == "]":
                    pos[0] += 1
                    return Node("array", start, pos[0], items=items)
                raise ValueError("',' or ']' expected at %d" % pos[0])
        if c == '"':
            s, _ = string()
            return Node("string", start, pos[0], value=s)
        for word, v in (("true", True), ("false", False), ("null", None)):
            if text.startswith(word, start):
                pos[0] += len(word)
                return Node("literal", start, pos[0], value=v)
        m = _NUM.match(text, start)
        if not m:
            raise ValueError("a value expected at %d" % start)
        pos[0] = m.end()
        return Node("number", start, pos[0], value=json.loads(m.group(0)))

    root = value()
    ws()
    if pos[0] != len(text):
        raise ValueError("text after the document at %d" % pos[0])
    return root


def load_ui_meta(root):
    path = os.path.join(root, "tools", "research", "ui_meta.py")
    spec = importlib.util.spec_from_file_location("ui_meta_for_keep", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def find_layout(doc, name, preset_ids):
    """The number token of a layout name, or (None, reason)."""
    parts = name.split(".")
    if len(parts) < 4:
        return None, "%s: not <preset>.<context>.<element>.<key>" % name
    pid, ctx, elem, key = parts[0], parts[1], ".".join(parts[2:-1]), parts[-1]  # (an element's id may hold a dot: ring.cruise)
    hp = doc.get("hud2_presets")
    presets = hp.get("presets") if hp else None
    if not presets or presets.kind != "array":
        return None, "the spec has no hud2_presets.presets"
    p = next((x for x in presets.items if x.kind == "object" and x.get("id") and x.get("id").value == pid), None)
    if p is None:
        return None, "%s: no preset %s" % (name, pid)
    if ctx == "bundle":
        if pid not in preset_ids:
            return None, "%s: %s has no bundle column" % (name, pid)
        part = hp.get("bundles").get(elem) if hp.get("bundles") else None
        col = part.get(key) if part else None
        bi = preset_ids.index(pid)
        if col is None or col.kind != "array" or bi >= len(col.items) or col.items[bi].kind != "number":
            return None, "%s: no number in hud2_presets.bundles.%s.%s[%d]" % (name, elem, key, bi)
        return col.items[bi], None
    if ctx == "reticle":
        obj = p.get(elem)
        if obj is None or obj.kind != "object":
            return None, "%s: %s has no %s" % (name, pid, elem)
        v = obj.get(key)
        if v is None:
            m = re.match(r"^(.*)_(\d+)$", key)
            lst = obj.get(m.group(1)) if m else None
            if lst is not None and lst.kind == "array" and int(m.group(2)) < len(lst.items):
                v = lst.items[int(m.group(2))]
        if v is None or v.kind != "number":
            return None, "%s: no number %s in %s's %s" % (name, key, pid, elem)
        return v, None
    contexts = p.get("contexts")
    c = contexts.get(ctx) if contexts else None
    els = c.get("elements") if c else None
    if els is None or els.kind != "array":
        return None, "%s: %s has no context %s with elements" % (name, pid, ctx)
    for e in els.items:
        if e.kind == "object" and e.get("id") and e.get("id").value == elem:
            v = e.get(key)
            if v is not None and v.kind == "number":
                return v, None  # (the first element of that id holding the key: the one Num() returns)
    return None, "%s: no element %s with the number %s in %s.%s" % (name, elem, key, pid, ctx)


def typed(old_token, value_text):
    """The new token as a person types it (see the header)."""
    try:
        v = float(value_text)
    except ValueError:
        return None
    if v != v or v in (float("inf"), float("-inf")):
        return None
    suffix = "f" if old_token.endswith("f") else ""
    core = old_token[:-1] if suffix else old_token
    if re.fullmatch(r"-?\d+", core) and v == int(v):
        return str(int(v)) + suffix
    s = repr(v)
    if "e" in s or "E" in s:
        s = format(v, ".17g")
    if suffix and "." not in s and "e" not in s:
        s += ".0"
    return s + suffix


def unified(path_rel, old, new):
    return "".join(difflib.unified_diff(old.splitlines(True), new.splitlines(True), "a/" + path_rel, "b/" + path_rel, n=2))


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    dry = as_json = False
    record = None
    pairs = []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--root" and i + 1 < len(argv):
            root, i = argv[i + 1], i + 2
            continue
        if a == "--record" and i + 1 < len(argv):
            record, i = argv[i + 1], i + 2
            continue
        if a == "--dry":
            dry = True
        elif a == "--json":
            as_json = True
        elif "=" in a and not a.startswith("-"):
            pairs.append(tuple(a.split("=", 1)))
        else:
            print(__doc__)
            return 1
        i += 1
    out = {"ok": False, "kept": not dry, "changes": [], "diff": "", "error": ""}

    def done(code, error=""):
        out["ok"], out["error"] = code == 0, error
        if as_json:
            print(json.dumps(out, indent=1))
        else:
            for c in out["changes"]:
                print("%s %s: %s -> %s (%s line %d)" % ("keep" if not dry else "would keep", c["name"], c["was"], c["now"], c["file"], c["line"]))
            if out["diff"]:
                print(out["diff"], end="")
            if error:
                print("keep: " + error)
        return code

    if not pairs:
        return done(1, "nothing to keep (name=value ...)")
    spec_path = os.path.join(root, "docs", "data", "UI_SPEC.json")
    spec_bytes = open(spec_path, "rb").read()
    spec_text = spec_bytes.decode("utf-8")
    edits = {}  # file -> [(start, end, new)]
    texts = {"docs/data/UI_SPEC.json": spec_text}
    ui_meta = load_ui_meta(root)
    doc = None
    for name, value in pairs:
        if name.startswith("tune."):
            # a code constant: "tune.<name>@<file>:<line>" as the bench names it (flbench tune-names)
            m = re.match(r"^tune\.([A-Za-z_][\w:]*)@([^:]+):(\d+)$", name)
            if not m:
                return done(1, "%s: a constant is tune.<name>@<file>:<line> (flbench tune-names)" % name)
            cname, rel, line = m.group(1), m.group(2).replace("\\", "/"), int(m.group(3))
            path = os.path.join(root, rel)
            if rel not in texts:
                if not os.path.isfile(path):
                    return done(1, "%s: no file %s" % (name, rel))
                texts[rel] = open(path, "rb").read().decode("utf-8")
            t = texts[rel]
            starts = [0] + [k + 1 for k, ch in enumerate(t) if ch == "\n"]
            if line < 1 or line > len(starts):
                return done(1, "%s: %s has no line %d" % (name, rel, line))
            ls, le = starts[line - 1], (starts[line] if line < len(starts) else len(t))
            short = cname.split("::")[-1]
            mm = re.search(r"FLV_TUNE_F\(\s*" + re.escape(short) + r"\s*,\s*([-+0-9.eE]+f?)\s*\)", t[ls:le])
            if not mm:
                return done(1, "%s: no FLV_TUNE_F(%s, <number>) on %s line %d" % (name, short, rel, line))
            old = mm.group(1)
            new = typed(old, value)
            if new is None:
                return done(1, "%s=%s: not a finite number" % (name, value))
            edits.setdefault(rel, []).append((ls + mm.start(1), ls + mm.end(1), new))
            out["changes"].append({"name": name, "was": old, "now": new, "file": rel, "line": line})
            continue
        if doc is None:
            doc = parse(spec_text)
        node, why = find_layout(doc, name, list(ui_meta.HUD2_PRESET_IDS))
        if node is None:
            return done(1, why)
        old = spec_text[node.start:node.end]
        new = typed(old, value)
        if new is None:
            return done(1, "%s=%s: not a finite number" % (name, value))
        edits.setdefault("docs/data/UI_SPEC.json", []).append((node.start, node.end, new))
        out["changes"].append({"name": name, "was": old, "now": new, "file": "docs/data/UI_SPEC.json",
                               "line": spec_text.count("\n", 0, node.start) + 1})
    new_texts = {}
    for rel, es in edits.items():
        t = texts[rel]
        es.sort()
        for k in range(1, len(es)):
            if es[k][0] < es[k - 1][1]:
                return done(1, "two changes of one number in %s" % rel)
        for s, e, n in reversed(es):
            t = t[:s] + n + t[e:]
        new_texts[rel] = t
    diff = ""
    for rel in sorted(new_texts):
        diff += unified(rel, texts[rel], new_texts[rel])
    if "docs/data/UI_SPEC.json" in new_texts:
        meta_path = os.path.join(root, "core", "ui_meta.h")
        old_meta = open(meta_path, encoding="utf-8").read().replace("\r\n", "\n") if os.path.exists(meta_path) else ""
        try:
            new_meta = ui_meta.gen(json.loads(new_texts["docs/data/UI_SPEC.json"]))
        except SystemExit as e:
            return done(2, "the generator refused the new spec: %s" % e)
        diff += unified("core/ui_meta.h", old_meta, new_meta)
    out["diff"] = diff
    if dry:
        return done(0)
    # write: the sources' bytes with only the tokens changed (a file's own line ends kept: the text was read as bytes)
    for rel, t in new_texts.items():
        with open(os.path.join(root, rel), "wb") as f:
            f.write(t.encode("utf-8"))
    if "docs/data/UI_SPEC.json" in new_texts:
        r = subprocess.run([sys.executable, "-I", os.path.join(root, "tools", "research", "ui_meta.py")], cwd=root, capture_output=True, text=True)
        if r.returncode != 0:
            with open(spec_path, "wb") as f:
                f.write(spec_bytes)
            return done(2, "tools\\research\\ui_meta.py failed (the spec is put back): %s" % (r.stdout + r.stderr).strip())
    if record:
        os.makedirs(record, exist_ok=True)
        stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
        with open(os.path.join(record, "keep_%s.txt" % stamp), "w", encoding="utf-8", newline="\n") as f:
            f.write("# kept by the design bench (tools\\bench\\keep.py): written into the working tree, not committed\n")
            for c in out["changes"]:
                f.write("%s %s -> %s (%s line %d)\n" % (c["name"], c["was"], c["now"], c["file"], c["line"]))
            f.write(diff)
    return done(0)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
