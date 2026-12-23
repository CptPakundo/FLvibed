"""The module boundary check (the module split plan, private; docs\\ARCHITECTURE.md is the public view): a module includes only core and its own files; and the two interfaces' zones.

Reads every kind=file row of docs\\module_map.tsv (file -> owner module), then each listed source's #include lines, and
reports each include that crosses from one module into another. Every source has one owner: a file marked SPLIT or ?, a
source the map does not list, or a file under modules\\<name>\\ owned by another module is a failure of --enforce.

The zones (tools\\test\\hud_zones.tsv; docs\\ARCHITECTURE.md "The two interfaces"): every source of core\\ and modules\\ is HUD 2
only, shared by both interfaces, or classic only. The uses of HUD 2 from outside it are counted (HUD2_USES below) against a
baseline that may only fall; a classic-only file includes nothing of HUD 2.
The counter's known limits: it reads one line at a time and names, not meaning, so it does not see a namespace alias of views or of a hud2
namespace, a reference to a view held under another name (auto& h = views::hud; h.Flight(...)), a function pointer to an entry, a call split
across lines, a new wrapper in core\\ui\\views.h not named Hud* or Skin*, or a change that removes one use and adds another (the total stays).
A reviewer reads --list for those.

Usage (OCR venv python, -I):
    module_lint.py            report; exit 1 on a crossing out of a cut module (one with files under modules\\) or more uses of HUD 2
    module_lint.py --enforce  exit 1 on any crossing, an unowned file, a file outside its owner's folder, a source in no zone, or a count of
                              HUD 2's uses other than the baseline (drift_check runs this)
    module_lint.py --list     every crossing and every use of HUD 2, one per line, not only the counts
    module_lint.py --changed <path> ... | --staged | --range <a>..<b>
                              the classic checks the changed files need (paths, or git's staged index, or a commit range); exit 1 when a
                              changed source is in no zone
    module_lint.py --selftest the zone and counter rules on in-memory sources, and a new use refused on the real tree

The page framework's rules (audit 70b F1b; pages_report below): a view includes only the draw kits and a screen's model, a file name is
unique in its tree, a page calls the game only through its screen's table, and the borrowed uses of the game's windows may only fall.

HUD 2's game-free core (audit 71b B3c; bench_report below): the frame and its parts include no game header, hold no mutable static
beside the parts' binding, and read nothing of the host's live state that the frame hands in (BENCH_CORE); the report and --enforce
refuse each. Its limits: a declaration written as `static Foo x(1);` reads as a function, as does a static whose type holds a
parenthesis (`static decltype(x) g = 0;`), a variable template with nested <> is missed,
and a live read is not seen through a name not listed in BENCH_HIDDEN, a `using namespace` or namespace alias, a call split across lines,
or an allowed header's inline function that reads a global (promptfit::LaneLayout / LaneHold read deckmode; the core calls neither).
The unit build, which links the core with no game source, catches a call into the game; a reviewer reads the rest.

HUD 2's workers (mode tests I8; giveback_report below): every modules\\hud\\src file that calls CreateThread has its namespace's
Shutdown() in hud2_entry.cpp's GiveBack, the one list for Leave, Shutdown and Fault - or its Drop() there and its Shutdown() in
hud2entry::Shutdown (audit 312_: no join at a switch-off); the report and --enforce refuse a miss.

A player's settings (inplace_report below): no source of core\\ or modules\\ writes an ini file in place; single keys go through
core\\iniwrite.h, a whole file through core\\wholefile.h; the report and --enforce refuse one.

A button's sign (sign_report below): how high one stands is core\\game\\signsize.h's alone, everywhere; the report and --enforce refuse
another height.
"""
import collections
import csv
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAP = os.path.join(ROOT, "docs", "data", "module_map.tsv")
ZONES = os.path.join(ROOT, "tools", "test", "hud_zones.tsv")
INCLUDE = re.compile(r'\s*#\s*include\s+"([^"]+)"')
UNOWNED = {"SPLIT", "?"}
GUARDED_VIEWS = [("modules/hud/src/hud2_entry.cpp", "(?:hud|skin)"), ("modules/hud/src/extras/extras.cpp", "extras"),
                 ("modules/autopilot/src/autopilot_view.cpp", "autopilot")]
FOLDER = {"Autopilot": "autopilot", "Controller": "controller", "Display": "display", "HUD": "hud", "Movies": "movies", "NPC": "npc",
          "Speedrun": "speedrun", "Subtitles": "subtitles"}

# ---- the zones
SOURCE_EXT = (".cpp", ".h", ".inc")
ZONE_NAMES = ("hud2", "shared", "classic", "door")
# The uses of HUD 2 from outside the hud2 zone and the door, as counted by hud2_uses. The count may only fall: when it falls, lower this number to
# the new count in the same commit, so the next change cannot climb back to it unseen.
# 52 -> 53 by the lead's word (19 Dec 2026): the third person camera reads where the arch's crown stands from the HUD bus (modules\display\src\
# chasecam.cpp Crown; OW 2275 "better visible above the arch"), the published layout the subtitles read too: a new deliberate use.
HUD2_USES = 43
# The door's own uses (core\ui\hud_door.*, zone "door"): core reaches HUD 2 only through it. Counted apart, by the same rule: it may only fall.
# 16 -> 17 by the lead's word (13 Dec 2026): views::hud.WorldDone, the hull's world pass (core\ui\hud_door.cpp WorldDone; OW 1894
# "Yes, hull hides it"), a new deliberate door use, not a reroute.
# 17 -> 20 by the lead's word (20 Dec 2026): BindsOpen, BindsStand, BindsClose: the options page opens the bindings screen (OW 2347) through the
# door, as this check asks; new deliberate uses, not a reroute.
# 20 -> 21 by the lead's word (20 Dec 2026): views::hud.MenuHeld in PageOn: a menu HUD 2 draws counts as a page (the mouse wheel is its own).
HUD2_DOOR_USES = 21
# The classic checks a change to a HUD 2 file needs as well while HUD 2's entries still run under hud_style 0. Empty since audit R4c-1 (13 Nov 2026):
# the door enters and leaves HUD 2, and the classic HUD calls nothing of it (tests\game\hud_modules.ps1 -Row classic counts 0).
HUD2_STANDDOWN = []
# The checks the zone table names (its `checks` column): id -> what to run.
CHECKS = {
    "nn_pages": "tests\\game\\nn_pages.ps1: the NeuroNet pages walked, pad and keyboard-and-mouse",
    "pixels": "tests\\game\\pixels.ps1 -Classic and tests\\game\\pixels.ps1 (default), each against the old build (-Dll) by tests\\game\\pixels_compare.py",
    "hud_modules": "tests\\game\\hud_modules.ps1: the HUD module's rows (the classic look with the HUD module off)",
    "window_prompts": "tests\\game\\window_prompts.ps1: a window keeps its pad prompts",
    "ship_buy": "tests\\game\\ship_buy_pad.ps1 -Skins 0: the game's own dealer windows on the pad",
    "dealer_focus": "tests\\game\\dealer_focus.ps1: the equipment dealer's focus walk",
    "fault_giveback": "tests\\game\\fault_giveback.ps1: a fault gives the game back",
    "goal_panel": "tests\\game\\autopilot_modules.ps1: frames the goal panel",
    "page": "tests\\game\\page_modules.ps1 and tests\\game\\page_no_controller.ps1: the options page",
    "sweep_subtitles": "tools\\test\\harness\\flsweep.ps1 -Only display-subtitles: its classic half is pinned to hud_style 0",
    "sweep_modules": "tools\\test\\harness\\flsweep.ps1 -Only modules-matrix: every module set",
    "sweep_rooms": "tools\\test\\harness\\flsweep.ps1 -Only base-rooms: a room reached on the pad, a launch",
}
# What counts as a use of HUD 2 from a file outside the hud2 zone (comments and string literals left out; each match is one use):
#   view     a call through the HUD's or the skin's view: views::hud.<entry>(...), views::skin.<entry>(...), views::Hud<name>(...),
#            views::Skin<name>(...). A null test before the call is not a second use. The data shapes the views declare (HudContext, HudRect,
#            MapChip, PagePrompt, kPagePad*) are not uses: each travels with a call that is counted.
#   bus      a call of HUD 2's half of the HUD bus: ->ReadLayout(...), ->PublishLayout(...) (core\hud_bus.h HudLayout).
#   include  an #include of a hud2-zone file (one per line: the calls behind it are not counted again).
#   name     a qualified name in a namespace that only hud2-zone files of core declare (indicators::, roletext::...): core's headers reach
#            every module without an include (build.cmd's core_all.h), so the name is the use.
#   style    a read of the interface choice, hud_style or ui_style: .hudStyle / .uiStyle not written to (their rows in core\ui\hud_rows.h aside).
VIEW_TYPES = {"HudContext", "HudRect", "HudView", "SkinView"}
#   using    a using-declaration of a HUD or skin view name, `using namespace views`, or `using namespace` of a hud2 core namespace.
# #define bodies are scanned like code, so a macro that wraps a use counts once where it is defined.
USE_PATTERNS = [
    ("view", re.compile(r"\bviews\s*::\s*(?:hud|skin)\s*\.\s*(\w+)\s*\(")),
    ("view", re.compile(r"\bviews\s*::\s*((?:Hud|Skin)\w*)\s*\(")),
    ("bus", re.compile(r"(?:->|\.)\s*((?:Read|Publish)Layout)\s*\(")),
    ("style", re.compile(r"(?:->|\.)\s*(hudStyle|uiStyle)\b(?!\s*=(?!=))")),
    ("using", re.compile(r"\busing\s+views\s*::\s*((?:Hud|Skin)\w*|hud\b|skin\b)")),
    ("using", re.compile(r"\busing\s+namespace\s+(views)\b")),
]
STYLE_HOMES = {"core/ui/hud_rows.h"}
CLASSIC_NEVER = {"core/ui/hud2_kit.h"}  # HUD 2's look: a classic-only file includes neither it nor a hud2-zone file
NAMESPACE = re.compile(r"^\s*namespace\s+(\w+)", re.M)


def norm(path):
    return path.replace("\\", "/").strip()


def read_map():
    """{repository path: owner} from the kind=file rows."""
    with open(MAP, encoding="utf-8", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    return {norm(r["where"] or r["name"]): r["owner"].strip() for r in rows if r["kind"] == "file"}


def resolve(source, target, owners):
    """The repository path an include names, or None for core and system headers."""
    here = os.path.dirname(source)
    candidate = norm(os.path.normpath(os.path.join(here, target)))
    if candidate in owners:
        return candidate
    base = os.path.basename(target)
    same_folder = norm(os.path.join(here, base))
    if same_folder in owners:
        return same_folder
    matches = [p for p in owners if os.path.basename(p) == base]
    # a bare name shared by two modules (api.h, shm.h) stays inside the includer's own tree
    tree = source.split("/")[0]
    matches = [p for p in matches if p.startswith(tree + "/")] or matches
    return matches[0] if len(matches) == 1 else None


def stale_lines():
    """Rows whose `where` names a line past the end of its file: a move left the map behind (P2's audit found 23)."""
    with open(MAP, encoding="utf-8", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    lengths = {}
    stale = []
    for row in rows:
        match = re.match(r"(.+):(\d+)$", norm(row["where"] or ""))
        if not match:
            continue
        source, number = match.group(1), int(match.group(2))
        if source not in lengths:
            path = os.path.join(ROOT, source)
            if not os.path.exists(path):
                stale.append(f"{row['kind']} {row['name']}: {source} does not exist")
                lengths[source] = None
                continue
            with open(path, encoding="utf-8", errors="replace") as f:
                lengths[source] = sum(1 for _ in f)
        if lengths[source] is not None and number > lengths[source]:
            stale.append(f"{row['kind']} {row['name']}: {source}:{number} is past the end ({lengths[source]} lines)")
    return stale


def unguarded():
    """A fault stops one module only if every way into it is guarded (core\\game\\modslots.h Guard): an entry published bare in a view stops the whole entry."""
    found = []
    for path, view in GUARDED_VIEWS:
        text = open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read()
        entries = re.findall(r"\bv\.\w+ = ([^,;]+)", text)
        for body in re.findall(r"views::" + view + r"\s*=\s*\{([^}]+)\}", text):
            entries += [e.strip() for e in re.split(r",(?![^(]*\))", body)]
        if not entries:
            found.append(f"{path}: no entries read: this check no longer sees the view")
        found += [f"{path}: {e.strip()}" for e in entries if not e.strip().startswith("G(")]
    return found


# ---- the zones and the uses of HUD 2


def read_zones(path=ZONES):
    """The zone table's rows: [{path, zone, checks: [ids], why}], comment lines left out."""
    with open(path, encoding="utf-8", newline="") as f:
        lines = [line for line in f if line.strip() and not line.startswith("#")]
    rows = []
    for r in csv.DictReader(lines, delimiter="\t"):
        checks = [c for c in (r["checks"] or "").split() if c != "-"]
        rows.append({"path": norm(r["path"]), "zone": r["zone"].strip(), "checks": checks, "why": (r["why"] or "").strip()})
    return rows


def zone_row(path, rows):
    """The row whose path is the longest prefix of `path`, or None."""
    best = None
    for row in rows:
        if path.startswith(row["path"]) and (best is None or len(row["path"]) > len(best["path"])):
            best = row
    return best


def zone_problems(rows, sources):
    """What --enforce refuses in the table itself: an unknown zone or check, a row that matches no source, a source in no row."""
    found = []
    for row in rows:
        if row["zone"] not in ZONE_NAMES:
            found.append(f"{row['path']}: zone '{row['zone']}' is none of {', '.join(ZONE_NAMES)}")
        found += [f"{row['path']}: check '{c}' is not in CHECKS" for c in row["checks"] if c not in CHECKS]
        if not any(s.startswith(row["path"]) for s in sources):
            found.append(f"{row['path']}: the row matches no source (a moved or deleted file?)")
    found += [f"{s}: in no zone (add a row to tools\\test\\hud_zones.tsv)" for s in sources if zone_row(s, rows) is None]
    return found


def strip_code(text, keep_strings=False):
    """The text with comments and string and character literals blanked, newlines kept (so line numbers hold); keep_strings:
    only the comments blanked."""
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == "/" and text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif c == "/" and text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c == "R" and text.startswith('R"', i) and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_") or text[i - 1] in "LuU8"):
            m = re.match(r'R"([^(\s]{0,16})\(', text[i:])
            if not m:
                out.append(c)
                i += 1
                continue
            end = text.find(")" + m.group(1) + '"', i + m.end())
            j = n if end < 0 else end + len(m.group(1)) + 2
            out.append(text[i:j] if keep_strings else re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(text[i:j] if keep_strings else re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def resolve_source(source, target, sources):
    """The source an #include names: beside the includer, under core\\ (the include path), or the one file of that name in its tree."""
    here = os.path.dirname(source)
    for candidate in (norm(os.path.normpath(os.path.join(here, target))), "core/" + norm(target)):
        if candidate in sources:
            return candidate
    base = os.path.basename(target)
    matches = [p for p in sources if os.path.basename(p) == base]
    tree = source.split("/")[0] if source.startswith("core/") else "/".join(source.split("/")[:2])
    matches = [p for p in matches if p.startswith(tree + "/")] or matches
    return matches[0] if len(matches) == 1 else None


def hud2_names(texts, rows):
    """The namespaces only hud2-zone files of core declare."""
    zone = {p: (zone_row(p, rows) or {}).get("zone") for p in texts}
    inside, outside = set(), set()
    for path, text in texts.items():
        names = set(NAMESPACE.findall(strip_code(text)))
        (inside if zone[path] == "hud2" and path.startswith("core/") else outside).update(names)
    return sorted(inside - outside)


def hud2_uses(texts, rows, door=False):
    """Every use of HUD 2 from a file outside the hud2 zone and the door, as (path, line, kind, what), from {path: text}; with door, the door's
    own uses instead."""
    zone = {p: (zone_row(p, rows) or {}).get("zone") for p in texts}
    names = hud2_names(texts, rows)
    patterns = list(USE_PATTERNS)
    if names:
        patterns.append(("name", re.compile(r"(?<![\w:])(" + "|".join(names) + r")\s*::")))
        patterns.append(("using", re.compile(r"\busing\s+namespace\s+(" + "|".join(names) + r")\b")))
    sources = set(texts)
    uses = []
    for path in sorted(texts):
        if zone[path] == "hud2" or (zone[path] == "door") != door:
            continue
        text = texts[path]
        for number, line in enumerate(text.split("\n"), 1):
            match = INCLUDE.match(line)
            if match:
                target = resolve_source(path, match.group(1), sources)
                if target and zone.get(target) == "hud2":
                    uses.append((path, number, "include", target))
        for number, line in enumerate(strip_code(text).split("\n"), 1):  # (#include paths are strings: blanked, so only #define bodies match)
            for kind, pattern in patterns:
                for m in pattern.finditer(line):
                    if kind == "view" and m.group(1) in VIEW_TYPES:
                        continue
                    if kind == "style" and path in STYLE_HOMES:
                        continue
                    uses.append((path, number, kind, m.group(1)))
    return uses


def classic_includes(texts, rows):
    """A classic-only file's includes of HUD 2: a hud2-zone file or HUD 2's draw kit."""
    zone = {p: (zone_row(p, rows) or {}).get("zone") for p in texts}
    sources = set(texts)
    found = []
    for path in sorted(p for p in texts if zone[p] == "classic"):
        for number, line in enumerate(texts[path].split("\n"), 1):
            match = INCLUDE.match(line)
            target = resolve_source(path, match.group(1), sources) if match else None
            if target and (zone.get(target) == "hud2" or target in CLASSIC_NEVER):
                found.append(f"{path}:{number} includes {target}")
    return found


# ---- HUD 2's game-free core (audit 71b B3c; modules\hud\src\hud2_frame.h): the frame and its parts as functions of what they are given, so a
# program with no game (the design bench, the unit build) runs them. Three rules keep that true:
#   includes  a core file includes only core files and the game-free headers below; those headers include only each other and the core (so the
#             rule holds through every include, not only the first); no device or input header (<d3d8.h>, <dinput.h>, <xinput.h>) anywhere in it.
#   statics   no mutable static: no file-scope or namespace-scope variable that is not const / constexpr, no function-local or class static that
#             is not, no inline or extern variable that is not. Its state is the caller's (FrameState, PartsState). The one exception is the
#             parts' binding (BENCH_BOUND: pointers to the caller's host, settings and state, set by BindParts), named here; the list may only shrink.
#   hidden    no read of the host's live state that the frame hands in as a copy (FrameHost, PartsIn): the settings (uiopt::Get, hudrows::g), the
#             glyph family and look and confirm_button (glyphs::Current / LookFor / FaceColours / Menu, the kit's Glyph forms without a GlyphStyle),
#             hud_size's globals (deckmode::g_on and its margins, hudsize::g_*, textfit::g_floorH / MinSize, promptfit::Hud2Scale), the clocks.
# A declaration the statics rule cannot tell from a function (`static Foo x(1);`) is read as a function: write such a state as `= Foo(1)`.
BENCH_CORE = ["modules/hud/src/" + f for f in (
    "hud2_frame.h", "hud2_frame.cpp", "hud2_parts.cpp", "hud2_target.h", "hud2_target.cpp", "hud2_cue.h", "hud2_cue.cpp",
    "hud2_click_draw.cpp", "hud2_impl.h", "hud2_layout.h", "hud2_bars.h", "hud2_notice.h", "hud2_banner.h", "hud2_preset.h", "hud2_state_io.h",
    "hud2_simfill.h",  # (the debug states' fill: the game's `hud2 sim` and the bench's situations, tools\bench\situation.h)
    "navmap_scene.h", "navmap_scene.cpp", "navmap_layout.h", "chiplook.h", "chiplook.cpp", "holo_kit.h", "holo_fx.h",
    "reticle_view.h", "reticle_view.cpp", "reticle_geometry.h", "arch_dress.h", "arch_dress_read.h",
    "px4_model.h",  # (the facts PX4's first panels read: the old frame's records hold them)
    # (HUD2CORE: the new HUD 2 backend - its model, text, actions; nothing in the game calls it yet)
    "h2/h2_model.h", "h2/h2_text.h", "h2/h2_actions.h", "h2/h2_paint.h", "h2/h2_paint.cpp", "h2/h2_pictures.h",
    "h2/h2_wash.h",  # (the wash-out guard, out of h2_paint.h since hotcore 9 Dec: the bench program's device probe reads it alone)
    "h2/h2_elements.h", "h2/h2_elements.cpp", "h2/h2_frame.h", "h2/h2_frame.cpp", "h2/h2_kinds.h", "h2/h2_panels.cpp",
    "h2/h2_panels_kit.h", "h2/h2_panels_card.cpp", "h2/h2_panels_list.cpp", "h2/h2_panels_weapons.cpp", "h2/h2_panels_pad.cpp",  # (the panels, a file a panel, and what they share)
    "h2/h2_arch.cpp", "h2/h2_archrim.h", "h2/h2_archrim.cpp", "h2/h2_archsheet.h", "h2/h2_archnews.h", "h2/h2_archship.h", "h2/h2_archship.cpp", "h2/h2_comm.h", "h2/h2_comm.cpp", "h2/h2_headform.h", "h2/h2_house.h", "h2/h2_house.cpp", "h2/h2_standin.h", "h2/h2_standin.cpp",
    "h2/h2_buttons.h", "h2/h2_pattern.h", "h2/h2_barlook.h", "h2/h2_barlook.cpp", "h2/h2_shiphouse.h", "h2/h2_shiphouse_table.h", "h2/h2_middle.h", "h2/h2_middle.cpp",
    "h2/h2_lb.h", "h2/h2_lb.cpp", "h2/h2_edges.h", "h2/h2_edges.cpp", "h2/h2_edges_model.h", "h2/h2_threats.h", "h2/h2_wire.h", "h2/h2_wire.cpp", "h2/h2_arch12.h",
    "h2/h2_edges_kit.h", "h2/h2_edges_talk.cpp", "h2/h2_edges_goal.cpp", "h2/h2_edges_man.cpp",  # (the edges' spoken line, typing box, objective line, clock, maneuver row)
    "h2/h2_input.h",  # (the presses become actions: Frame::Press, PerformTarget, PerformManeuver)
    "h2/h2_light.h", "h2/h2_light.cpp", "h2/h2_life.h", "h2/h2_life.cpp",  # (the light map, the one mechanism for light that moves; its writer)
    "h2/h2_grow.h", "h2/h2_grow.cpp",  # (a panel grows, shrinks and moves as a transition: the one rule)
    "h2/h2_chat.h",  # (the side chat as a scrolling chat: which lines stand, their quiet, their history)
    "h2/h2_drawer.h",  # (where a panel's drawer has room beside the arch, its outline's steps)
    "h2/h2_allies.h", "h2/h2_wake.h",  # (the contact list's foot, and what wakes the list in calm)
    "h2/h2_newcomer.h",  # (a new hostile's flash, the list's and the sphere's)
    "h2/h2_hectic.h",  # (how hectic the flight is: the one number every moving light reads)
    "h2/h2_arch12.cpp", "h2/h2_hudlook.h", "h2/h2_hudlook.cpp", "h2/h2_situation.h",
    "h2/h2_edge.h", "h2/h2_edge.cpp", "h2/h2_stack.h", "h2/h2_stack.cpp", "h2/h2_travel.h", "h2/h2_travel.cpp", "h2/h2_marks.h", "h2/h2_marks.cpp","h2/h2_thin.h", "h2/h2_navline.h", "h2/h2_navline.cpp", "h2/h2_sense.h", "h2/h2_sense.cpp",
    "h2/h2_subs.h", "h2/h2_subs.cpp",  # (the subtitles in HUD 2's look: the element subs and its one drawer)
    "h2/h2_gauge.h", "h2/h2_gauge.cpp", "h2/h2_rules.h", "h2/h2_lookfile.h", "h2/h2_lookfile.cpp", "h2/h2_sphere.h", "h2/h2_sphere.cpp",
    "h2/h2_sight.h", "h2/h2_sight.cpp",
    "h2/h2_window.h", "h2/h2_winkit.h", "h2/h2_window.cpp", "h2/h2_winlay.h", "h2/h2_winparts.cpp", "h2/h2_winplace.cpp", "h2/h2_winsize.cpp", "h2/h2_keylist.cpp", "h2/h2_padpic.cpp", "h2/h2_padshapes.h", "h2/h2_winask.cpp", "h2/h2_winkeys.h", "h2/h2_winkeys.cpp", "h2/h2_groupedit.h", "h2/h2_groupedit.cpp", "h2/h2_wincol.cpp", "h2/h2_list.cpp", "h2/h2_card.cpp", "h2/h2_winlook.h", "h2/h2_winlook.cpp", "h2/h2_itemlook.h", "h2/h2_itemlook.cpp",  # (the items' pictures' look; the docked pages, menus and pop-ups)
    "h2/h2_spherefire.h", "h2/h2_spherefire.cpp", "h2/h2_threatmark.h", "h2/h2_threatmark.cpp",
    "h2/h2_shipwire.h", "h2/h2_shipwire.cpp", "h2/h2_shipcell.h", "h2/h2_shipcell.cpp",  # (live ships under their wire: the lines, the cells, the look)
    "h2/h2_damage.h", "h2/h2_damage.cpp",  # (how a part that takes damage looks: the weapons' rows, the pad's droppers)
    "h2/h2_buttonnames.h", "h2/h2_iconcell.h", "h2/h2_iconcell.cpp",  # (the buttons' names, one table; a button as its picture over its name)
    "h2/h2_plate.h", "h2/h2_plate.cpp",  # (the one plate's accents over today's plate: geometry from a box and a look, nothing of the game)
    "h2/h2_onebase.h",  # (the one base 1920x1080 every HUD and UI screen scales: s, the base's whole pixels, a box by its anchor)
    "h2/h2_typefaces.h", "h2/h2_typefaces.cpp")] + [  # (the shipped house typefaces' readers: the game's host, h2_housetype.cpp)
    "modules/hud/src/h2/h2_modelcell.h", "modules/hud/src/h2/h2_modelcell.cpp",  # (a model drawn small: the threat sphere's marks, `flbench models`)
    "modules/hud/src/h2/h2_shipcard.h", "modules/hud/src/h2/h2_shipcard.cpp",  # (... large, as a card's picture: a save's ship)
    "modules/hud/src/h2/h2_modelpics.h", "modules/hud/src/h2/h2_modelpics.cpp",  # (... from all round, and who keeps the pictures)
    "core/game/alefx.h",  # (the holographic parts and the effect files' reader: pure kits the core will draw with)
    "core/game/shipshape.h", "core/game/shipshape.cpp",  # (the threat sphere's ship outline from any install's bytes)
    "core/game/screens/reticle_model.h", "core/game/screens/reticle_rules.h",  # (the reticle's facts and their rules; reads: reticle_screen.cpp)
    "core/game/screens/threat_model.h", "core/game/screens/threat_rules.h",  # (the threat sphere's facts and their rules; reads: threat_screen.cpp)
    "core/game/screens/motif_trace.h", "core/game/screens/motif_trace.cpp",  # (a texture's pattern as shapes: the arch's motifs)
    "core/game/screens/reticle_look.h", "core/game/screens/reticle_look.cpp"]  # (the reticle's looks from any install's bytes)
BENCH_HOST_FREE = {"core/common.h", "core/fields.h", "core/hud_bus.h", "core/settings.h", "core/log.h", "core/str.h", "core/ui_meta.h", "core/ui/ease.h",
                   "core/iniwrite.h", "core/wholefile.h",  # (the settings' file, for settings.h; nothing of the game)
                   "core/ui/tune.h",  # (FLV_TUNE_F: a constexpr in the game, a live slot in the bench's core library; audit 337_)
                   "core/ui/linebreak.h",  # (a spoken line's rows and pages: pure)
                   "core/ui/padboxes.h",  # (the pad's two boxes: what stands in them, whose they are: pure)
                   "core/ui/lbmod.h", "core/game/apmode.h",  # (the pad's LB layer: its actions, one list, and the autopilot's words; its live views: BENCH_HIDDEN)
                   "core/ui/hudparts.h",  # (the flight HUD's parts, one table and a setting's text: pure)
                   "core/ui/options_rules.h",  # (the options page's rules, one for both HUDs: which row stays in hand; pure)
                   "core/ui/hud2_kit.h", "core/ui/glyphs.h", "core/ui/presets.h", "core/ui/hud_context.h", "core/ui/hud_rows.h", "core/ui/uiopt.h",
                   "core/game/flicons.h", "core/game/promptfit.h", "core/game/hudsize.h", "core/game/signsize.h", "core/game/deckmode.h", "core/game/textfit.h",
                   "core/game/hudwake.h", "core/game/promptshow.h", "core/game/render.h", "core/game/fontraster.h", "core/game/glyphset.h", "core/game/letters.h", "modules/hud/src/hud2.h",
                   # the plain readers (the nickname hash, ini text / BINI from bytes, the UTF container and TGA from bytes); their
                   # entries that open a file or read the running exe's path are refused in the bench core by BENCH_HIDDEN
                   "core/game/flhash.h", "core/game/meshdata.h", "core/game/ini.h", "core/game/utf.h", "core/game/itemicon.h",
                   # the surface range's rule (the one every range of the flight HUD reads; its reader is hudinfo's) and the range rate
                   "core/game/surfacerange.h", "core/game/rangerate.h"}
BENCH_BOUND = {("modules/hud/src/hud2_parts.cpp", n) for n in ("g_host", "g_in", "g_noState", "g_state")}
BENCH_ANGLE = re.compile(r'\s*#\s*include\s*<\s*(d3d\w*|dinput\w*|xinput\w*|ddraw)\.h\s*>', re.I)
BENCH_HIDDEN = re.compile(r"\b(uiopt\s*::\s*Get\s*\(|hudrows\s*::\s*g\b|glyphs\s*::\s*(?:Current|LookFor|FaceColours|Menu)\s*\("
                          r"|deckmode\s*::\s*(?:g_on|FlightSide|FlightTopBottom|SideW|EdgeH|LaneTopH|LaneBottomH)\b|hudsize\s*::\s*g_\w+"
                          r"|textfit\s*::\s*(?:g_floorH|MinSize)\b|promptfit\s*::\s*Hud2Scale\b|GetTickCount(?:64)?\b|timeGetTime\b"
                          r"|QueryPerformanceCounter\b|perf\s*::\s*Now\b|Glyph(?:Width)?\s*\(\s*(?!PartsGlyphs\s*\(|style\b)"
                          r"|lbmod\s*::\s*(?:view\b|drawn\b|ChordSetNow\b|HudDrew\w+|HudGoalBoxes\b)"
                          r"|ini\s*::\s*(?:Read|DataPath|DataFiles)\s*\(|utf\s*::\s*Leaves\s*\()")
# (every alternative sits inside the one group after the leading \b; bench_hidden reports the whole match, so a new
# alternative placed anywhere still prints file:line; the selftest plants one line of each kind)
DECL_SKIP = re.compile(r"^(using|typedef|template|friend|return|static_assert|namespace|case|default|goto|break|continue|if|for|while|do|switch|"
                       r"else|delete|throw|try|catch|public|private|protected)\b")


def bench_includes(texts):
    """The core's includes outside the core and the game-free headers, and the game-free headers' own."""
    sources = set(texts)
    allowed = set(BENCH_CORE) | BENCH_HOST_FREE
    found = []
    for path in sorted(p for p in allowed if p in texts):
        for number, line in enumerate(texts[path].split("\n"), 1):
            if BENCH_ANGLE.match(line):
                found.append(f"{path}:{number} includes a device or input header: {line.strip()}")
            match = INCLUDE.match(line)
            if not match:
                continue
            target = resolve_source(path, match.group(1), sources)
            if target not in allowed:
                found.append(f"{path}:{number} includes {target or match.group(1)}, not game-free (BENCH_HOST_FREE)")
    return found


def _top_level(s, ch):
    """The index of `ch` outside (), [], {} and <> in s, or -1."""
    depth = 0
    for i, c in enumerate(s):
        if c in "([{<":
            depth += 1
        elif c in ")]}>" and depth:
            depth -= 1
        elif c == ch and depth == 0 and not (ch == "=" and (s[i + 1:i + 2] == "=" or s[i - 1:i] in "!<>=")):
            return i
    return -1


def declared_variable(stmt):
    """(name, mutable) when a statement declares a variable, else None. `stmt` is stripped code; a struct body is '{...}'."""
    s = " ".join(stmt.split())
    s = re.sub(r"^template\s*<[^;{]*?>\s*", "", s)  # a variable template is a variable (its <> unnested: a nested one is missed)
    # labels before the declaration (public: static int s;  case 1: static int s;): the declaration after them is read
    s = re.sub(r"^(?:(?:public|private|protected|default)\s*:(?!:)\s*|case\b[^;]*?[^:]:(?!:)\s*)+", "", s)
    if not s or DECL_SKIP.match(s) or "operator" in s:
        return None
    if re.fullmatch(r"(?:struct|class|union|enum(?:\s+(?:class|struct))?)\s+\w+\s*;?", s):
        return None  # a forward declaration (struct Writer;) declares a type, no variable
    body = s.find("{...}")
    if body >= 0:  # (static) struct X { ... } name;
        after = s[body + 5:].strip()
        name = re.match(r"\*?\s*(\w+)", after)
        return (name.group(1), True) if name else None
    eq = _top_level(s, "=")
    left = (s[:eq] if eq >= 0 else s).strip()
    # a function pointer: void (*fn)() = ...; its "(*" inside no other parentheses (inside them it is a parameter, an array's
    # reference in a function's list: int Pick(const char* const (&names)[N]))
    pointer = next((m for m in re.finditer(r"\(\s*[*&]\s*(const\b\s*)?(\w+)", left)
                    if left.count("(", 0, m.start()) == left.count(")", 0, m.start())), None)
    if pointer:
        return pointer.group(2), not (pointer.group(1) or "constexpr" in left.split())
    if _top_level(left, "(") >= 0 or "(" in left:
        return None  # a function (or `Foo x(1)`: see the rule's note)
    name = re.search(r"(\w+)\s*(?:\[[^\]]*\]\s*)*$", left)
    words = re.findall(r"\w+|[*&]", left)
    if not name or len(words) < 2:
        return None if eq < 0 else (name.group(1), True) if name else None
    if "constexpr" in words:
        return name.group(1), False
    last_ptr = max((i for i, w in enumerate(words) if w in "*&"), default=-1)
    const = "const" in words[last_ptr + 1:] if last_ptr >= 0 else "const" in words
    if last_ptr >= 0 and words[last_ptr] == "&" and "const" in words[:last_ptr]:
        const = True  # a const reference
    return name.group(1), not const


def mutable_statics(text):
    """[(line, name)]: the mutable statics of a source (see the rules above)."""
    code = strip_code(text)
    code = re.sub(r"(?m)^[ \t]*#.*(?:\\\n.*)*$", lambda m: re.sub(r"[^\n]", " ", m.group(0)), code)  # preprocessor lines
    found = []
    stack = []  # "ns", "block", "init" (an initializer's braces: a lambda's body is checked as a block), or ("type", its header, its start)
    pending, start, tail = "", 0, False  # tail: after an initializer's braces, up to its ';' (the declaration was checked at its '{')

    def check(stmt, at):
        kinds = [k if isinstance(k, str) else "type" for k in stack]
        scope = "ns" if all(k == "ns" for k in kinds) else kinds[-1]
        if scope != "ns" and not re.search(r"\b(static|thread_local)\b", stmt):
            return  # (a member or a local without `static` is its owner's, not a static)
        got = declared_variable(stmt)
        if got and got[1]:
            found.append((code.count("\n", 0, at + len(stmt) - len(stmt.lstrip())) + 1, got[0]))

    def in_decltype(s):
        """Whether the end of `s` lies inside a decltype's own parentheses (an earlier, closed decltype does not count)."""
        at = s.rfind("decltype(")
        while at >= 0:
            depth = 0
            for ch in s[at + 8:]:
                depth += (ch == "(") - (ch == ")")
                if depth == 0:
                    break
            if depth > 0:
                return True
            at = s.rfind("decltype(", 0, at)
        return False

    for i, c in enumerate(code):
        if c == "{" and "decltype(" in pending and in_decltype(pending):
            stack.append("expr")  # a braced expression inside decltype(...): part of the statement (struct P<decltype(T{})> : ...)
            pending += c
        elif c == "}" and stack and stack[-1] == "expr":
            stack.pop()
            pending += c
        elif c == "{":
            if _top_level(pending, "=") >= 0 and not tail:
                check(pending, start)
                stack.append("init")
            elif re.search(r"\bnamespace\b[^()]*$|\bextern\s*$", pending):
                stack.append("ns")
            elif re.search(r"\b(struct|class|union|enum)\b", pending) and "(" not in pending:
                stack.append(("type", pending, start))
            elif not tail and declared_variable(pending):  # a brace initialiser: static int g_x{0};
                check(pending, start)
                stack.append("init")
            else:
                stack.append("block")
            pending, start = "", i + 1
        elif c == "}":
            kind = stack.pop() if stack else "block"
            if isinstance(kind, tuple):  # a type's body: a variable may follow it (static struct {...} g_x;)
                pending, start = kind[1] + " {...} ", kind[2]
            else:
                tail = tail or (kind == "init" and "init" not in stack)
                pending, start = "", i + 1
        elif c == ";":
            if not tail:
                check(pending, start)
            pending, start, tail = "", i + 1, False
        else:
            pending += c
    return found


def bench_statics(texts):
    """[(path, line, name)]: the core's mutable statics, the binding's included."""
    return [(p, n, name) for p in BENCH_CORE if p in texts for n, name in mutable_statics(texts[p])]


def bench_hidden(texts):
    """The core's reads of the host's live state."""
    found = []
    for path in BENCH_CORE:
        if path in texts:
            for number, line in enumerate(strip_code(texts[path]).split("\n"), 1):
                found += [f"{path}:{number} {m.group(0).strip()}" for m in BENCH_HIDDEN.finditer(line)]
    return found


def bench_report(listing, overlay=None):
    """The game-free core's lines of the report; returns (enforce failures, report failures)."""
    texts = read_texts(tracked_sources(), overlay)
    missing = [p for p in BENCH_CORE if p not in texts] + sorted(p for p in BENCH_HOST_FREE if p not in texts)
    includes = bench_includes(texts)
    statics = bench_statics(texts)
    unbound = [s for s in statics if (s[0], s[2]) not in BENCH_BOUND]
    gone = sorted(b for b in BENCH_BOUND if not any((s[0], s[2]) == b for s in statics))
    hidden = bench_hidden(texts)
    for path in missing:
        print(f"  BENCH CORE FILE MISSING: {path} (a moved file: update BENCH_CORE / BENCH_HOST_FREE in tools\\test\\module_lint.py)")
    for line in includes:
        print("  BENCH CORE INCLUDES THE GAME: " + line)
    for path, number, name in unbound:
        print(f"  BENCH CORE HOLDS A MUTABLE STATIC: {path}:{number} {name} (its state belongs in FrameState / PartsState)")
    for path, name in gone:
        print(f"  BENCH CORE'S BINDING SHRANK: {path} {name} is gone: take it out of BENCH_BOUND in tools\\test\\module_lint.py in this commit")
    for line in hidden:
        print("  BENCH CORE READS THE HOST'S LIVE STATE: " + line + " (hand it in: hud2_frame.h FrameHost, PartsIn)")
    if listing:
        for path, number, name in statics:
            print(f"  bound {path}:{number} {name}")
    print(f"module_lint: bench core: {len(BENCH_CORE)} files, {len(includes)} includes outside the game-free set, {len(unbound)} mutable statics "
          f"(the binding's {len(statics) - len(unbound)} of {len(BENCH_BOUND)} aside), {len(hidden)} live reads of the host")
    bad = bool(missing or includes or unbound or hidden)
    return bad or bool(gone), bad


# ---- HUD 2's new core is general (HUD2CORE, plan_050 unit 2; design.md section 4 "General")
# Its code holds no branch on the screen's size and no install's or mod's name: a size comes in scaled (H / 1080, the floor)
# and laid out by measured room, an install's difference comes in as data. Found: a comparison of a screen dimension (W, H,
# W_, H_, width, height, sw, sh, screenW, screenH, the aspect W / H) with a number, either way round, outside comments; an
# install's or a mod's name in its code or its strings. Its limits: blind to a value made from H first (`k = H * 2; if (k > 9)`)
# and to a name spelled otherwise; the model's Check (the given's range, the one place a screen is tested) is counted aside.
# A planted 6-line fixture must give its 6 findings on every run, so the rule cannot go blind unseen.
GENERAL_DIRS = ("modules/hud/src/h2/",)
GENERAL_ASIDE = {"modules/hud/src/h2/h2_model.h": 4}  # (path: findings allowed: Check's range, W and H each >= 1 and <= 16384)
GENERAL_COUNTED = ("modules/hud/src/reticle_view.cpp",)  # (the arch's solve, lifted as is: its 800-px branches counted, not refused)
_DIM = r"(?:\b(?:[A-Za-z_]\w*(?:\.|->))?(?:W_?|H_?|width|height|sw|sh|screenW|screenH)\b(?:\s*/\s*(?:[A-Za-z_]\w*(?:\.|->))?(?:W_?|H_?)\b)?)"
_NUM = r"(?:-?\b\d[\d.]*(?:[eE][-+]?\d+)?[fFuUlL]*\b)"
_CMP = r"(?:<=|>=|==|!=|<(?![<=])|>(?![>=]))"
GENERAL_SIZE = re.compile(rf"{_DIM}\s*{_CMP}\s*{_NUM}|{_NUM}\s*{_CMP}\s*{_DIM}")
GENERAL_NAMES = re.compile(r"\b(?:HD\s*Edition|HDE|Discovery|Crossfire|Freeport\s*9|Starport|STRATOSPHERE|FLMM|flathack|v11nightly|"
                           r"Vanilla|REM)\b")
GENERAL_FIXTURE = ("if (W > 1900) return;\n"
                   "if (H_ <= 800.5f) k = 2;\n"
                   "const float s = 1080 == g.H ? 1 : 2;\n"
                   "if (W / H > 1.7f) wide = true;\n"
                   "if (install == \"Freelancer HD Edition\") a = 1;\n"
                   "if (mod == L\"Crossfire\") b = 1;\n"
                   "const float b = H / 1080; // if (W > 1900): a comment\n"
                   "if (e.y1 > H_ && x < 3) c = 1;\n")


def general_findings(path, text):
    """[(path:line, what)]: the branches on a screen's size and the install or mod names in one source."""
    found = []
    code, named = strip_code(text).split("\n"), strip_code(text, keep_strings=True).split("\n")
    for number, line in enumerate(code, 1):
        found += [(f"{path}:{number}", "size " + m.group(0).strip()) for m in GENERAL_SIZE.finditer(line)]
    for number, line in enumerate(named, 1):
        found += [(f"{path}:{number}", "name " + m.group(0).strip()) for m in GENERAL_NAMES.finditer(line)]
    return found


def general_report(listing, overlay=None):
    """HUD 2's new core is general: its lines of the report; returns (enforce failures, report failures)."""
    texts = read_texts(tracked_sources(), overlay)
    planted = general_findings("fixture", GENERAL_FIXTURE)
    blind = len(planted) != 6 or sorted(int(p.split(":")[1]) for p, _ in planted) != [1, 2, 3, 4, 5, 6]
    found, aside = [], collections.Counter()
    files = sorted(p for p in texts if p.startswith(GENERAL_DIRS))
    for path in files:
        for at, what in general_findings(path, texts[path]):
            if path in GENERAL_ASIDE and aside[path] < GENERAL_ASIDE[path]:
                aside[path] += 1
            else:
                found.append((at, what))
    counted = [f for p in GENERAL_COUNTED if p in texts for f in general_findings(p, texts[p]) if f[1].startswith("size")]
    if blind:
        print(f"  GENERAL RULE BLIND: its planted fixture gave {len(planted)} findings, not its 6 (lines 1-6): {planted}")
    for at, what in found:
        print(f"  HUD 2 CORE NOT GENERAL: {at} {what} (a size scaled or measured, an install's difference as data)")
    if listing:
        for at, what in counted:
            print(f"  counted {at} {what}")
    print(f"module_lint: general: {len(files)} files of HUD 2's new core, {len(found)} branches on the screen's size or install names "
          f"({sum(aside.values())} aside), the planted fixture {len(planted)} of 6; counted outside it: "
          f"{', '.join(os.path.basename(p) for p in GENERAL_COUNTED)} {len(counted)} size branches")
    bad = bool(found or blind)
    return bad, bad


# ---- the page framework's rules (audit 70b F1b; docs\ARCHITECTURE.md "The page framework")
# A page is files: its view in modules\hud\src\pages\<family>\, its model, rules and actions in core\game\screens\, registered by
# pagelist.h. Three rules keep that true while the dealers' and NeuroNet's pages move out of basepage.cpp and nnpage.cpp:
#   views     a view (pages\...\<name>_view.cpp) includes only the pages' draw kit (page_view.h, page_kit.h), HUD 2's draw kit
#             (ui\hud2_kit.h) and a screen's model (core\game\screens\<window>_model.h): it draws a model, it reads nothing of the game.
#   names     a file name is unique in its tree (core\, each module): the build names each wrapper by the file's stem
#             (build.cmd :wrapmodule), and an include resolves by its name, so two pages\<family>\list_view.cpp would collide.
#   borrowed  the calls that work the game's own window controls from a page (a click or scroll of its control, a control thrown
#             off screen, a screen message), in the HUD module and the screens: the count is shown against PAGES_BORROWED (a
#             reference, not a check, since 27 Nov 2026), as the pages' actions move from the game's buttons to the model's own calls.
#   actions   pages\ calls no game function itself (no exe:: symbol, hk::Call, uiclick click or scroll, room::SendScreenMsg): its
#             actions go through a screen's table and pagerun's runner (core\game\screens\action.h). The runtime is the exception:
#             it parks the game's window by the window's own setter (PAGES_RUNTIME).
PAGES_DIR = "modules/hud/src/pages/"
SCREENS_DIR = "core/game/screens/"
PAGES_RUNTIME = ("modules/hud/src/pages/pagerun.",)
VIEW_KIT = {"modules/hud/src/pages/page_view.h", "modules/hud/src/pages/page_kit.h", "core/ui/hud2_kit.h"}
PAGES_BORROWED = 45  # (45 since audit 342_: basepage.cpp no longer moves the board text's scroll bar by its place each frame, its offset swung it across the text; 46 since audit 185_ U5: the chat line's box parked off the screen while HUD 2 draws the line, chatline.cpp - a new one, not a move: hiding it by its state bits would stop its keys, 0x45F700 / 0x57CEB0 act only with bit 0; 45 since audit 185_ U1: the server list's CONNECT / MAIN MENU click moved into mpsession_screen.cpp from padmenus.cpp's ClickNamed the same way; 41 since audit 176_ U1: the pause menu's button click moved into pause_screen.cpp from padmenus.cpp / menu.cpp, outside the count; 42 since U2: the save / load window's button click moved into saves_screen.cpp from padmenus.cpp the same way; 43 since U3: the front load screen's DELETE / back click moved into front_screen.cpp from padmenus.cpp's ClickNamed the same way; 44 since U4: the Options screen's close moved into prefs_screen.cpp from padmenus.cpp's ClickNamed the same way)
BORROW_PATTERNS = [re.compile(r"\buiclick\s*::\s*(Click|Scroll)\s*\("), re.compile(r"\b(PlaceAt)\s*\("),
                   re.compile(r"\broom\s*::\s*(SendScreenMsg)\s*\(")]
PAGES_FORBIDDEN = re.compile(r"\b(exe\s*::|hk\s*::\s*Call\b|uiclick\s*::\s*(?:Click|Scroll)\b|room\s*::\s*SendScreenMsg\b)")


def view_includes(texts):
    """A view's includes outside the draw kits and the screens' models."""
    sources = set(texts)
    found = []
    for path in sorted(p for p in texts if p.startswith(PAGES_DIR) and p.endswith("_view.cpp")):
        for number, line in enumerate(texts[path].split("\n"), 1):
            match = INCLUDE.match(line)
            if not match:
                continue
            target = resolve_source(path, match.group(1), sources)
            if not (target in VIEW_KIT or (target or "").startswith(SCREENS_DIR) and target.endswith("_model.h")):
                found.append(f"{path}:{number} includes {target or match.group(1)}")
    return found


def duplicate_names(sources):
    """File names used twice in one tree (core\\, or one module)."""
    seen = collections.defaultdict(list)
    for s in sources:
        parts = s.split("/")
        tree = "core" if parts[0] == "core" else "/".join(parts[:2])
        seen[(tree, parts[-1])].append(s)
    return [f"{name} in {tree}: " + ", ".join(sorted(paths)) for (tree, name), paths in sorted(seen.items()) if len(paths) > 1]


def borrowed_uses(texts):
    """[(path, line, what)]: the calls working the game's window controls, in the HUD module and the screens."""
    uses = []
    for path in sorted(p for p in texts if p.startswith(("modules/hud/", SCREENS_DIR))):
        for number, line in enumerate(strip_code(texts[path]).split("\n"), 1):
            for pattern in BORROW_PATTERNS:
                uses += [(path, number, m.group(1)) for m in pattern.finditer(line)]
    return uses


def pages_calls(texts):
    """A page file's own calls into the game (the runtime aside)."""
    found = []
    for path in sorted(p for p in texts if p.startswith(PAGES_DIR) and not p.startswith(PAGES_RUNTIME)):
        for number, line in enumerate(strip_code(texts[path]).split("\n"), 1):
            found += [f"{path}:{number} {m.group(1).replace(' ', '')}" for m in PAGES_FORBIDDEN.finditer(line)]
    return found


# ---- the views by name (audit 296_ RF2; 267_ rule R3 "pure_by_name"): every pages\...\<name>_view.cpp holds the game-free core's
# `statics` and `hidden` rules as well (its includes are the views rule's above): the design bench draws it again from a recorded
# scene (pages\page_scene.h), so what it reads must be in the scene. One read stays allowed: the kit's plain glyph forms (Glyph,
# GlyphWidth without a GlyphStyle), whose family and look the scene records with the kit's pass (page_scene.h Kit) and the bench
# sets. VIEW_BOUND: the views' mutable statics known today (INFO's layout of its text, which the bench lays out again); it may only
# shrink.
VIEW_HIDDEN = re.compile(BENCH_HIDDEN.pattern.replace(r"|Glyph(?:Width)?\s*\(\s*(?!PartsGlyphs\s*\(|style\b)", ""))
VIEW_BOUND = {("modules/hud/src/pages/neuronet/info_view.cpp", "s_lines")}


def view_paths(texts):
    return sorted(p for p in texts if p.startswith(PAGES_DIR) and p.endswith("_view.cpp"))


def view_hidden(texts):
    """A view's reads of the host's live state (the kit's plain glyph forms aside)."""
    found = []
    for path in view_paths(texts):
        for number, line in enumerate(strip_code(texts[path]).split("\n"), 1):
            found += [f"{path}:{number} {m.group(0).strip()}" for m in VIEW_HIDDEN.finditer(line)]
    return found


def view_statics(texts):
    """[(path, line, name)]: the views' mutable statics, VIEW_BOUND's included."""
    return [(p, n, name) for p in view_paths(texts) for n, name in mutable_statics(texts[p])]


def pages_report(listing, overlay=None):
    """The page framework's lines of the report; returns (enforce failures, report failures)."""
    texts = read_texts(tracked_sources(), overlay)
    views = view_includes(texts)
    hidden = view_hidden(texts)
    statics = view_statics(texts)
    unbound = [s for s in statics if (s[0], s[2]) not in VIEW_BOUND]
    gone = sorted(b for b in VIEW_BOUND if not any((s[0], s[2]) == b for s in statics))
    for line in hidden:
        print("  A VIEW READS THE HOST'S LIVE STATE: " + line + " (hand it in: ViewIn or the model; the bench cannot see it)")
    for path, number, name in unbound:
        print(f"  A VIEW HOLDS A MUTABLE STATIC: {path}:{number} {name} (its state belongs in the model's mutable members or PageState)")
    for path, name in gone:
        print(f"  THE VIEWS' STATICS SHRANK: {path} {name} is gone: take it out of VIEW_BOUND in tools\\test\\module_lint.py in this commit")
    names = duplicate_names(list(texts))
    calls = pages_calls(texts)
    borrowed = borrowed_uses(texts)
    for line in views:
        print("  VIEW INCLUDES MORE THAN THE KIT AND ITS MODEL: " + line)
    for line in names:
        print("  NAME USED TWICE IN ONE TREE: " + line)
    for line in calls:
        print("  A PAGE CALLS THE GAME ITSELF (an action belongs in its screen's table): " + line)
    if listing:
        for path, number, what in borrowed:
            print(f"  borrowed {path}:{number} {what}")
    rose, fell = len(borrowed) > PAGES_BORROWED, len(borrowed) < PAGES_BORROWED
    if rose:
        print(f"  (shown, not a check) pages' borrowed uses rose: {len(borrowed)}, the reference is {PAGES_BORROWED}: a new call that "
              "works the game's window (--list names each one); the model's own action is preferred")
    if fell:
        print(f"  (shown, not a check) pages' borrowed uses fell: {len(borrowed)}, the reference is {PAGES_BORROWED}: PAGES_BORROWED "
              "may be lowered")
    print(f"module_lint: pages: {len(views)} view includes outside the kit, {len(hidden)} live reads and {len(unbound)} mutable statics in "
          f"views ({len(statics) - len(unbound)} of {len(VIEW_BOUND)} known aside), {len(names)} names used twice, {len(calls)} game calls from "
          f"pages, {len(borrowed)} borrowed uses of the game's windows (baseline {PAGES_BORROWED})")
    # (the count is shown, never a failing check: the owner, 27 Nov 2026, "Too many checks"; it rose six times for planned moves
    # and caught nothing. A page that calls the game itself is still refused: `calls` above)
    bad = bool(views or hidden or unbound or names or calls)
    return bad or bool(gone), bad


# HUD 2's workers (mode tests I8, audit 157B): a thread HUD 2 starts must be joined when HUD 2 leaves, stops or faults, so every
# modules\hud\src file that calls CreateThread has its namespace's Shutdown() in hud2_entry.cpp's one give-back list (GiveBack).
# Its limits: the namespace is the file's first named one, and a thread started through another API (std::thread, _beginthreadex)
# is not seen; the live nets fault_giveback and hud_modules hold the rest.
# The other accepted form (audit 312_, 21 Nov 2026): `<ns>::Drop()` in GiveBack and `<ns>::Shutdown()` in hud2entry::Shutdown. A join
# in GiveBack runs at every switch-off (Leave, each `hud_style 0`): mapcells' below-normal worker, starved on a busy PC, held the game's
# thread 7-9 s with no frame there. Drop cancels the work and ignores its result without waiting; the join stays where the code unloads
# (the module's stop, which a fault's stop reaches too). Drop with no Shutdown in the module's stop is refused: the thread would run on in
# code the logic's unload takes away.
HUD_SRC = "modules/hud/src/"
GIVEBACK_FILE = "modules/hud/src/hud2_entry.cpp"
GIVEBACK_HEAD = re.compile(r"\bstatic\s+void\s+GiveBack\s*\(\s*int\s+\w+\s*\)\s*\{")
STOP_HEAD = re.compile(r"(?m)^void\s+Shutdown\s*\(\s*\)\s*\{")  # hud2entry::Shutdown, the module's stop


def body_after(code, head):
    """The braced body after the first match of `head` in `code` (already stripped), "" when it is not found."""
    m = head.search(code)
    if not m:
        return ""
    depth, i = 1, m.end()
    while i < len(code) and depth:
        depth += {"{": 1, "}": -1}.get(code[i], 0)
        i += 1
    return code[m.end():i]


def giveback_body(text):
    """hud2_entry.cpp's GiveBack body (comments and strings blanked), "" when it is not found."""
    return body_after(strip_code(text), GIVEBACK_HEAD)


def giveback_missing(texts):
    """Each HUD 2 source with a CreateThread whose namespace's Shutdown() is not in GiveBack (nor its Drop() there with its Shutdown()
    in hud2entry::Shutdown): 'path: why' lines."""
    body = giveback_body(texts.get(GIVEBACK_FILE, ""))
    stop = body_after(strip_code(texts.get(GIVEBACK_FILE, "")), STOP_HEAD)
    found = [] if body else [f"{GIVEBACK_FILE}: no GiveBack(int) found"]
    for path in sorted(texts):
        if not path.startswith(HUD_SRC) or not path.endswith(".cpp"):
            continue
        code = strip_code(texts[path])
        if not re.search(r"\bCreateThread\s*\(", code):
            continue
        ns = NAMESPACE.search(code)
        if not ns:
            found.append(f"{path}: CreateThread outside a named namespace (its Shutdown cannot be named)")
        elif re.search(r"\b" + ns.group(1) + r"\s*::\s*Shutdown\s*\(", body):
            pass
        elif re.search(r"\b" + ns.group(1) + r"\s*::\s*Drop\s*\(", body):
            if not re.search(r"\b" + ns.group(1) + r"\s*::\s*Shutdown\s*\(", stop):
                found.append(f"{path}: CreateThread, {ns.group(1)}::Drop() in GiveBack but {ns.group(1)}::Shutdown() is not in "
                             f"{GIVEBACK_FILE} Shutdown")
        else:
            found.append(f"{path}: CreateThread, but {ns.group(1)}::Shutdown() is not in {GIVEBACK_FILE} GiveBack")
    return found


def giveback_report(overlay=None):
    """The workers' rule's lines of the report; returns (enforce failures, report failures)."""
    texts = read_texts(tracked_sources(), overlay)
    missing = giveback_missing(texts)
    for line in missing:
        print("  HUD 2 THREAD NOT GIVEN BACK: " + line)
    threads = sum(1 for p, t in texts.items() if p.startswith(HUD_SRC) and re.search(r"\bCreateThread\s*\(", strip_code(t)))
    print(f"module_lint: HUD 2's workers: {threads} files start a thread, {len(missing)} without their Shutdown in GiveBack")
    return bool(missing), bool(missing)


# ---- a player's settings are written whole or not at all (INIWRITE, 19 Dec 2026; docs\design\settings.md 6.6)
# Single keys of an ini file go through core\iniwrite.h (settings::Commit), a whole file through core\wholefile.h. Refused in core\ and
# modules\: Windows' own profile writes, also by name in a string (GetProcAddress), and an ini file opened for writing by its name on the
# same line, or by a constant or variable of the same source that was given one. A TRIPWIRE, no proof: it stops the old way coming back by
# habit. A path built elsewhere, a call through a pointer or split over lines passes it; the review and `flbench files` judge the writer.
# A planted fixture must give its 7 findings on every run. The independent copies that check the writer (tools\bench, tests\) call
# Windows' writes and are not read.
PROFILE_WRITE = re.compile(r"\bWrite(?:Private)?Profile(?:String|Section|Struct)[AW]?\b")
INI_OPENED = re.compile(r"\b(?:ofstream|_?w?fs?open(?:_s)?|CreateFile[2AW]?)\b(.*)")
INI_NAME = re.compile(r"\b(\w+)(?:\[\w*\])?\s*=[^=].*\.ini\"")
READ_ONLY = re.compile(r"\bifstream\b|L?\"rb?t?\"|\bGENERIC_READ\s*,")
INPLACE_FIXTURE = ("WritePrivateProfileStringA(\"Modules\", \"hud\", \"1\", ini);\n"
                   "WritePrivateProfileSectionW(s, v, f);\n"
                   "WriteProfileString(s, k, v);\n"
                   "auto f = GetProcAddress(kernel, \"WritePrivateProfileStringW\");\n"
                   "std::ofstream out(dir + \"FLvibed.ini\");\n"
                   "HANDLE h = CreateFile2(L\"FLvibed.ini\", GENERIC_WRITE, 0, CREATE_ALWAYS, nullptr);\n"
                   "static const char kPad[] = \"FLController.ini\"; FILE* p = fopen(kPad, \"w\");\n"
                   "GetPrivateProfileStringA(s, k, \"\", b, 9, ini); // not WritePrivateProfileStringA\n"
                   "FILE* f = _wfsopen((dir + L\"FLvibed.ini\").c_str(), L\"rb\", _SH_DENYNO);\n")


def inplace_findings(path, text):
    """[path:line what]: the writes of an ini file in place in one source."""
    found = []
    code = strip_code(text, keep_strings=True)
    ini = re.compile(r"\.ini\b|\b(?:" + "|".join({n for n in INI_NAME.findall(code)} | {"\\.ini"}) + r")\b")
    for number, line in enumerate(code.split("\n"), 1):
        m = PROFILE_WRITE.search(line) or (not READ_ONLY.search(line) and INI_OPENED.search(line))
        if m and (not m.groups() or ini.search(m.group(1))):
            found.append(f"{path}:{number} {m.group(0).strip()[:80]}")
    return found


def inplace_report(overlay=None):
    """The whole-file rule's lines of the report; returns (enforce failures, report failures)."""
    texts = read_texts(tracked_sources(), overlay)
    planted = [p.split(" ")[0] for p in inplace_findings("fixture", INPLACE_FIXTURE)]
    blind = planted != [f"fixture:{n}" for n in range(1, 8)]
    found = [line for path in sorted(texts) for line in inplace_findings(path, texts[path])]
    if blind:
        print(f"  IN-PLACE RULE BLIND: its planted fixture gave {planted}, not its lines 1-7")
    for line in found:
        print(f"  SETTINGS WRITTEN IN PLACE: {line} (keys: core\\iniwrite.h and settings::Commit; a whole file: core\\wholefile.h)")
    print(f"module_lint: settings written in place: {len(found)} in {len(texts)} sources, the planted fixture {len(planted)} of 7")
    bad = bool(found or blind)
    return bad, bad


# ---- a button's sign has one height a HUD size (core\\game\\signsize.h; the maintainer, 23 Dec 2026 06:52). HUD 2's painter takes none from a caller;
# what only looks like a sign, a part of a drawing of its own, is SIGN_OWN's. The older kit and the classic HUD hand the height in: a source of
# theirs that draws a glyph or a keycap names it by hudsize::SignH (skinkit::SignH), or by the frame's copy of it (navmap_scene.h signH; nnstrip_view.cpp has the
# bumper laid out by it), never by a share of the screen or a font. SIGN_OFF: the kit itself, and the retired flight HUD the bench replays.
SIGN_OWN = {"modules/hud/src/h2/h2_paint.h", "modules/hud/src/h2/h2_middle.cpp", "modules/hud/src/h2/h2_padpic.cpp"}
SIGN_OFF = ("core/ui/glyphs.", "core/ui/hud2_kit", "modules/hud/src/hud2_", "modules/hud/src/h2/")
SIGN_DRAWN = re.compile(r"\bglyphs::(?:Draw|Width|Text)\s*\(|(?<![\w:.>])(?:hud2kit::)?(?:Glyph|Keycap)\s*\((?!\s*glyphs::Id\b)[^(),;]*,[^,;]*,")
SIGN_NAMED = re.compile(r"\bSignH\b|\bsignH\b|\bbumperW\b")
SIGN_MADE = re.compile(r"\b(?:gh|glyphH|footGlyphH|kh)\s*=\s*([^,;]+)")
SIGN_FIXTURE = {"modules/a/own.cpp": "const float gh = 0.03f * H;\nGlyph(glyphs::A, x, y, gh, c);\n",
                "modules/a/font.cpp": "const float gh = hudsize::SignH(H), glyphH = f.lineHeight;\nglyphs::Draw(id, x, y, gh);\n",
                "modules/a/good.cpp": "const float gh = hudsize::SignH(H);\nGlyph(glyphs::A, x, y, gh, c);\n",
                "modules/hud/src/h2/h2_lb.cpp": "p.OwnFace(0, 0, f, 9, true);\n"}


def sign_findings(texts):
    """Each source that draws a button's sign at a height of its own."""
    found = []
    for path in sorted(texts):
        code = strip_code(texts[path])
        if path.startswith("modules/hud/src/h2/") and path not in SIGN_OWN and re.search(r"\bOwn(?:Face|ChipH)\s*\(", code):
            found.append(f"{path}: a sign of its own size")
        if not path.startswith(("core/", "modules/")) or path.startswith(SIGN_OFF) or not SIGN_DRAWN.search(code):
            continue
        own = [m.group(1).strip() for m in SIGN_MADE.finditer(code) if not re.search(r"SignH|signH|bumperW|^s\.pad", m.group(1))]
        if own or not SIGN_NAMED.search(code):
            found.append(f"{path}: {own[0] if own else 'no hudsize::SignH'}")
    return found


def sign_report(overlay=None):
    """The one height's lines of the report; returns (enforce failures, report failures)."""
    texts = read_texts(tracked_sources(), overlay)
    blind = len(sign_findings(SIGN_FIXTURE)) != 3
    found = sign_findings(texts)
    if blind:
        print("  SIGN RULE BLIND: its planted fixture did not give its 3 findings")
    for line in found:
        print(f"  A BUTTON'S SIGN AT ANOTHER HEIGHT: {line} (hudsize::SignH, core\\game\\signsize.h)")
    print(f"module_lint: {len(found)} sources draw a button's sign at a height of their own")
    bad = bool(found or blind)
    return bad, bad


# ---- a pass's device states have one keeper (core\\game\\render_state.*, 23 Dec 2026; docs\\game\\rendering.md "State blocks")
# dgVoodoo 2.54 never gives a deleted state block back: one made a pass filled the process within minutes. So no source of core\\ or
# modules\\ makes one: the method's name as the slot of a call, or its slot number in a call through the vtable. And what the shared
# drawers (STATE_PASSES) set by number is in the keeper's lists (render_state.h kRs, kTss0, kTss1) or read alone in the same source.
# STATE_FAKES: the devices that stand in for Direct3D's own (test starts). A planted fixture must give its 5 findings on every run.
STATE_LISTS = "core/game/render_state.h"
STATE_PASSES = ("core/game/render.cpp", "core/game/depthprobe.cpp", "core/ui/hud2_kit_d3d8.cpp")
STATE_FAKES = ("core/host/nulldev.cpp",)
STATE_BLOCK = re.compile(r"\b(?:Create|Capture|Begin|End)StateBlock\b|\bV(?:t|Call)\s*<[^>]*>\s*\([^,()]*,\s*(?:52|53|55|57)\s*,")
STATE_SET = re.compile(r"\bSetRS\(\s*(?:\w+\s*,\s*)?(\d+)\s*,|\bSetTSS\(\s*(?:[a-z]\w*\s*,\s*)?(\d+)\s*,\s*(\d+)\s*,")
STATE_READ = re.compile(r"\bGetRenderState\s*,\s*(\d+)u?\b")
STATE_FIXTURE = ("constexpr int CreateStateBlock = 57;\n"
                 "VCall<HRESULT>(g_dev, dev::CreateStateBlock, 1u, &saved);\n"
                 "Vt<long>(dev, 57, 1ul, &block);\n"
                 "SetRS(d, 60, 1); // TEXTUREFACTOR: not kept\n"
                 "SetTSS(1, 13, 3); // stage 1's ADDRESSU: not kept\n"
                 "SetRS(7, 0), SetTSS(0, 16, 2);\n"
                 "VCall<HRESULT>(g_dev, dev::GetRenderState, 181u, &tess), SetRS(181, 0);\n"
                 "renderstate::Save(kept, dev, renderstate::kStream0); // CreateStateBlock: a comment\n"
                 "VCall<HRESULT>(g_dev, dev::SetRenderState, 57, 1);\n")


def state_kept(header):
    """The keeper's lists: (render states, {stage: its states}); an empty one when the header holds it otherwise."""
    lists = {n: {int(x) for x in re.findall(r"\d+", v)} for n, v in re.findall(r"\b(kRs|kTss0|kTss1)\[\]\s*=\s*\{([^}]*)\}", strip_code(header))}
    return lists.get("kRs", set()), {0: lists.get("kTss0", set()), 1: lists.get("kTss1", set())}


def state_findings(path, text, kept):
    """[path:line what]: the state blocks one source makes, and the states a shared drawer sets that nobody puts back."""
    code = strip_code(text)
    alone = {int(n) for n in STATE_READ.findall(code)}
    found = []
    for number, line in enumerate(code.split("\n"), 1):
        if m := STATE_BLOCK.search(line):
            found.append(f"{path}:{number} {m.group(0).strip()}")
        if path in STATE_PASSES or path == "fixture":
            for rs, stage, tss in STATE_SET.findall(line):
                if (rs and int(rs) not in kept[0] | alone) or (stage and int(tss) not in kept[1].get(int(stage), set())):
                    found.append(f"{path}:{number} " + (f"render state {rs}" if rs else f"stage {stage} state {tss}") + " set, not kept")
    return found


def state_report(overlay=None):
    """The one keeper's lines of the report; returns (enforce failures, report failures)."""
    texts = read_texts(tracked_sources(), overlay)
    kept = state_kept(texts.get(STATE_LISTS, ""))
    planted = [p.split(" ")[0] for p in state_findings("fixture", STATE_FIXTURE, kept)]
    blind = planted != [f"fixture:{n}" for n in range(1, 6)] or not all(p in texts and STATE_SET.search(strip_code(texts[p])) for p in STATE_PASSES)
    found = [line for path in sorted(texts) if path not in STATE_FAKES for line in state_findings(path, texts[path], kept)]
    if blind:
        print(f"  STATE RULE BLIND: its planted fixture gave {planted}, not its lines 1-5, or a source of STATE_PASSES sets none by number")
    for line in found:
        print(f"  A PASS'S STATES OUTSIDE THEIR KEEPER: {line} (core\\game\\render_state.h: Save / Restore, its lists)")
    print(f"module_lint: a pass's states outside their keeper: {len(found)} in {len(texts)} sources, the planted fixture {len(planted)} of 5")
    bad = bool(found or blind)
    return bad, bad


def ratchet(count, baseline, name="HUD2_USES", what="HUD 2 USES"):
    """(ok under --enforce, ok in a report, the message): the count may only fall, and a fall lowers the baseline."""
    if count > baseline:
        return False, False, (f"{what} ROSE: {count}, the baseline is {baseline}: a new use of HUD 2 (--list names each one). "
                              "Reach HUD 2 from its own zone, or move the code into it")
    if count < baseline:
        return False, True, f"{what} FELL: {count}, the baseline is {baseline}: set {name} = {count} in tools\\test\\module_lint.py in this commit"
    return True, True, ""


def tracked_sources():
    """Core's and the modules' sources, tracked or new (not ignored)."""
    git = ["git", "-C", ROOT, "ls-files", "--cached", "--others", "--exclude-standard", "core", "modules"]
    files = subprocess.run(git, capture_output=True, text=True).stdout.split("\n")
    return sorted({f for f in files if f.endswith(SOURCE_EXT) and os.path.exists(os.path.join(ROOT, f))})


def read_texts(sources, overlay=None):
    texts = {}
    for source in sources:
        with open(os.path.join(ROOT, source), encoding="utf-8", errors="replace") as f:
            texts[source] = f.read()
    texts.update(overlay or {})
    return texts


def zone_report(listing, overlay=None):
    """The zones' lines of the report; returns (enforce failures, report failures)."""
    rows = read_zones()
    texts = read_texts(tracked_sources(), overlay)
    counts = collections.Counter((zone_row(s, rows) or {}).get("zone") or "none" for s in texts)
    problems = zone_problems(rows, list(texts))
    for line in problems:
        print("  ZONE: " + line)
    print(f"module_lint: zones: {len(texts)} sources, hud2 {counts['hud2']}, shared {counts['shared']}, classic {counts['classic']}, "
          f"door {counts['door']}, {len(problems)} problems (tools\\test\\hud_zones.tsv)")
    bad_classic = classic_includes(texts, rows)
    for line in bad_classic:
        print("  CLASSIC INCLUDES HUD 2: " + line)
    uses = hud2_uses(texts, rows)
    kinds = collections.Counter(u[2] for u in uses)
    if listing:
        for path, number, kind, what in uses:
            print(f"  use {path}:{number} {kind} {what}")
    ok_enforce, ok_report, message = ratchet(len(uses), HUD2_USES)
    if message:
        print("  " + message)
    print(f"module_lint: {len(uses)} uses of HUD 2 from outside it (baseline {HUD2_USES}): "
          + ", ".join(f"{k} {kinds[k]}" for k in ("view", "bus", "include", "name", "style", "using")))
    core_outside = [u for u in uses if u[0].startswith("core/")]
    for path, number, kind, what in core_outside:
        print(f"  CORE REACHES HUD 2 OUTSIDE THE DOOR: {path}:{number} {kind} {what} (call it through core\\ui\\hud_door.h)")
    door = hud2_uses(texts, rows, door=True)
    if listing:
        for path, number, kind, what in door:
            print(f"  door {path}:{number} {kind} {what}")
    door_enforce, door_report, door_message = ratchet(len(door), HUD2_DOOR_USES, "HUD2_DOOR_USES", "THE DOOR'S USES")
    if door_message:
        print("  " + door_message)
    print(f"module_lint: {len(door)} uses of HUD 2 by the door (baseline {HUD2_DOOR_USES})")
    return (bool(problems or bad_classic or core_outside or not ok_enforce or not door_enforce),
            bool(bad_classic or core_outside or not ok_report or not door_report))


# ---- the classic checks of a change


def changed_files(argv):
    """The changed paths: given after --changed, or git's staged index (--staged), or a commit range (--range a..b)."""
    if "--staged" in argv:
        out = subprocess.run(["git", "-C", ROOT, "diff", "--cached", "--name-only"], capture_output=True, text=True)
    elif "--range" in argv:
        at = argv.index("--range")
        if at + 1 >= len(argv):
            raise SystemExit("module_lint: --range needs a commit range (a..b)")
        out = subprocess.run(["git", "-C", ROOT, "diff", "--name-only", argv[at + 1]], capture_output=True, text=True)
        if out.returncode:
            raise SystemExit("module_lint: git diff " + argv[at + 1] + ": " + out.stderr.strip())
    else:
        at = argv.index("--changed")
        paths = []
        for arg in argv[at + 1:]:
            if arg.startswith("--"):
                break
            full = os.path.abspath(arg) if os.path.isabs(arg) or os.path.exists(arg) else os.path.join(ROOT, arg)
            rel = os.path.relpath(full, ROOT)
            paths.append(norm(rel if not rel.startswith("..") else arg))
        return paths
    return [norm(p) for p in out.stdout.split("\n") if p.strip()]


def checks_for(paths, rows):
    """[(path, zone or None, [check ids])] and the union in CHECKS order; a path outside core\\ and modules\\ or not a source has none."""
    per = []
    union = set()
    for path in paths:
        if not path.startswith(("core/", "modules/")) or not path.endswith(SOURCE_EXT):
            per.append((path, "", []))
            continue
        row = zone_row(path, rows)
        if row is None:
            per.append((path, None, []))
            continue
        checks = list(row["checks"])
        if row["zone"] == "hud2":
            checks += [c for c in HUD2_STANDDOWN if c not in checks]
        per.append((path, row["zone"], checks))
        union.update(checks)
    return per, [c for c in CHECKS if c in union]


def changed_report(argv):
    rows = read_zones()
    per, union = checks_for(changed_files(argv), rows)
    unzoned = [p for p, zone, _ in per if zone is None]
    sources = [x for x in per if x[1]]
    print(f"module_lint: {len(per)} changed files, {len(sources)} sources in a zone")
    for path, zone, checks in per:
        if zone is None:
            print(f"  {path}: IN NO ZONE (add a row to tools\\test\\hud_zones.tsv)")
        elif zone:
            note = " (HUD 2's entries still run under hud_style 0)" if zone == "hud2" and checks else ""
            print(f"  {path}: {zone}: {' '.join(checks) or 'no classic check'}{note}")
    for c in sorted({c for _, _, checks in per for c in checks if c not in CHECKS}):
        print(f"  WARNING: check '{c}' of tools\\test\\hud_zones.tsv is not in CHECKS: it is not run (fix the row; --enforce refuses it)")
    if union:
        print("module_lint: run these classic checks:")
        for c in union:
            print(f"  {c:15} {CHECKS[c]}")
    else:
        print("module_lint: no classic check")
    return 1 if unzoned else 0


# ---- the self-test


def selftest():
    """The rules on in-memory sources, then the real tree with one new use added in memory: --enforce must refuse it."""
    bad = []

    def check(ok, what):
        print(("  ok    " if ok else "  FAIL  ") + what)
        if not ok:
            bad.append(what)

    rows = [{"path": "core/", "zone": "shared", "checks": [], "why": ""},
            {"path": "core/game/hud2only.", "zone": "hud2", "checks": [], "why": ""},
            {"path": "modules/hud/", "zone": "hud2", "checks": [], "why": ""},
            {"path": "modules/hud/src/cue.", "zone": "shared", "checks": ["pixels"], "why": ""},
            {"path": "modules/pad/", "zone": "shared", "checks": ["nn_pages", "window_prompts"], "why": ""},
            {"path": "modules/pad/src/layer.", "zone": "classic", "checks": ["nn_pages"], "why": ""}]
    texts = {
        "core/game/hud2only.h": "namespace hud2only\n{\ninline int Wake() { return 1; }\n}\n",
        "core/ui/views.h": "namespace views\n{\nstruct HudContext {};\ninline bool HudActive() { return hud.Active && hud.Active(); }\n}\n",
        "modules/hud/src/hud2.h": "namespace hud2 { void Update(); }\n",
        "modules/hud/src/hud2.cpp": '#include "hud2.h"\nvoid f() { views::HudActive(); views::hud.Flight(1); }\n',
        "modules/hud/src/cue.cpp": '#include "hud2.h"\n',
        "modules/pad/src/menu.cpp": ("// views::HudActive() in a comment\n"
                                     'const char* s = "views::SkinOn()";\n'
                                     "if (views::hud.Overlay)\n"
                                     "    views::hud.Overlay(d);\n"
                                     "views::HudContext hc;\n"
                                     "if (bus->ReadLayout && bus->ReadLayout(&l)) {}\n"
                                     "u.hudStyle = h.hudStyle;\n"
                                     "int w = hud2only::Wake();\n"),
        "modules/pad/src/layer.cpp": '#include "../../hud/src/hud2.h"\n#include "ui/hud2_kit.h"\n',
        "core/ui/hud2_kit.h": "namespace hud2kit {}\n",
    }
    uses = hud2_uses(texts, rows)
    got = sorted((p, k, w) for p, _, k, w in uses)
    want = sorted([("modules/hud/src/cue.cpp", "include", "modules/hud/src/hud2.h"),
                   ("modules/pad/src/menu.cpp", "view", "Overlay"),
                   ("modules/pad/src/menu.cpp", "bus", "ReadLayout"),
                   ("modules/pad/src/menu.cpp", "style", "hudStyle"),
                   ("modules/pad/src/menu.cpp", "name", "hud2only"),
                   ("modules/pad/src/layer.cpp", "include", "modules/hud/src/hud2.h")])
    check(got == want, f"uses counted: a view call, the bus's layout, a read of hud_style, a HUD 2 core name, includes; not inside HUD 2, "
                       f"not a comment, a string, a null test, a type or a write ({len(got)} of {len(want)})")
    if got != want:
        print("        got  " + repr(got))
    # the cheap dodges: each must count as one use
    dodges = [("a #define body", "#define HUD_UP views::HudActive()\nbool a = HUD_UP;\n", "view"),
              ("spaces around ::", "bool a = views :: HudActive();\n", "view"),
              ("spaces in a view entry's call", "views :: hud . Flight(1);\n", "view"),
              ("hud_style through a pointer", "int s = o->hudStyle;\n", "style"),
              ("the bus by value", "g_bus.ReadLayout(&l);\n", "bus"),
              ("a using-declaration of a view helper", "using views::HudActive;\n", "using"),
              ("a using-declaration of the HUD's view", "using views::hud;\n", "using"),
              ("using namespace views", "using namespace views;\n", "using"),
              ("using namespace of a HUD 2 core namespace", "using namespace hud2only;\n", "using"),
              ("a HUD 2 core name with spaces", "int w = hud2only :: Wake();\n", "name")]
    for what, line, kind in dodges:
        one = {p: t for p, t in texts.items() if p != "modules/pad/src/menu.cpp"}
        one["modules/pad/src/menu.cpp"] = line
        found = [u for u in hud2_uses(one, rows) if u[0] == "modules/pad/src/menu.cpp"]
        check(len(found) == 1 and found[0][2] == kind, f"a dodge counted as one {kind} use: {what} ({len(found)})")
    check(classic_includes(texts, rows) == ["modules/pad/src/layer.cpp:1 includes modules/hud/src/hud2.h",
                                            "modules/pad/src/layer.cpp:2 includes core/ui/hud2_kit.h"],
          "a classic-only file's includes of HUD 2 and of its draw kit are refused")
    check(zone_problems(rows + [{"path": "modules/gone/", "zone": "shared", "checks": ["nope"], "why": ""}], list(texts) + ["tools/x.cpp"])
          == ["modules/gone/: check 'nope' is not in CHECKS", "modules/gone/: the row matches no source (a moved or deleted file?)",
              "tools/x.cpp: in no zone (add a row to tools\\test\\hud_zones.tsv)"],
          "the table refuses an unknown check, a row matching nothing, a source in no zone")
    check(zone_row("modules/hud/src/cue.cpp", rows)["zone"] == "shared" and zone_row("modules/hud/src/hud2.cpp", rows)["zone"] == "hud2",
          "the longest prefix wins")
    per, union = checks_for(["modules/pad/src/menu.cpp", "modules/hud/src/hud2.cpp", "docs/X.md", "modules/new/a.cpp"], rows)
    check(per[0][2] == ["nn_pages", "window_prompts"] and per[1][2] == HUD2_STANDDOWN and per[2] == ("docs/X.md", "", [])
          and per[3][1] is None and union == [c for c in CHECKS if c in {"nn_pages", "window_prompts", *HUD2_STANDDOWN}],
          "--changed: a shared file's checks, HUD 2's stand-down check, nothing for a doc, a new folder in no zone")
    door_rows = rows + [{"path": "core/ui/door.", "zone": "door", "checks": [], "why": ""}]
    door_texts = dict(texts, **{"core/ui/door.cpp": "void Frame() { views::hud.Flight(1); }\nint s = hudrows::g.hudStyle;\n"})
    check(hud2_uses(door_texts, door_rows) == hud2_uses(texts, rows)
          and sorted((k, w) for _, _, k, w in hud2_uses(door_texts, door_rows, door=True)) == [("style", "hudStyle"), ("view", "Flight")],
          "the door's uses are counted apart from the uses from outside HUD 2")
    check(ratchet(5, 5)[0] and not ratchet(6, 5)[0] and not ratchet(6, 5)[1] and not ratchet(4, 5)[0] and ratchet(4, 5)[1],
          "the ratchet: at the baseline it passes; a rise fails; a fall fails --enforce until the baseline is lowered")
    # the real tree: at the baseline, and with one new use in a shared file (in memory only: no source is written)
    rows = read_zones()
    sources = tracked_sources()
    real = read_texts(sources)
    base = hud2_uses(real, rows)
    check(len(base) == HUD2_USES, f"the real tree is at the baseline ({len(base)} uses, baseline {HUD2_USES})")
    target = "modules/controller/src/impl/padbases.cpp"
    edited = dict(real)
    edited[target] = real[target] + "\nstatic bool NewHud2Branch() { return views::HudActive(); }\n"
    after = hud2_uses(edited, rows)
    new = [u for u in after if u not in base]
    print("        the zones' report with that line added (what --enforce prints):")
    fails_enforce, fails_report = zone_report(False, {target: edited[target]})
    check(len(after) == len(base) + 1 and len(new) == 1 and new[0][2:] == ("view", "HudActive") and fails_enforce and fails_report,
          f"a new views::HudActive() in {target} is refused, by --enforce and by the plain report")
    check(hud2_names(real, rows) == ["indicators", "promptshow", "roletext"], # (gamedata, equiprules shared since audit 78_)
          "the names of HUD 2's core files: " + ", ".join(hud2_names(real, rows)))
    check(zone_problems(rows, sources) == [], "every source of core\\ and modules\\ is in one zone, every row matches a source")
    # the page framework's rules (audit 70b F1b): each planted violation is found, the allowed forms are not
    pt = {"modules/hud/src/pages/page_view.h": "", "modules/hud/src/pages/page_kit.h": "", "core/ui/hud2_kit.h": "",
          "core/game/screens/nnhelp_model.h": "", "core/game/screens/nnhelp_screen.h": "", "modules/hud/src/nnpage.h": "",
          "modules/hud/src/pages/neuronet/info_view.cpp": ('#include "../page_view.h"\n#include "../page_kit.h"\n#include "ui/hud2_kit.h"\n'
                                                          '#include "game/screens/nnhelp_model.h"\n#include <vector>\n'
                                                          '#include "game/screens/nnhelp_screen.h"\n#include "../../nnpage.h"\n'),
          "modules/hud/src/pages/neuronet/info_page.cpp": ("// exe::X in a comment\nvoid A() { hk::Call<int>(1); }\n"
                                                          "bool B() { return exe::Thing.ok(); }\n"),
          "modules/hud/src/pages/pagerun.cpp": "void Park() { hk::Call<void>(exe::ControlSetPosition, 0); }\n",
          "core/game/screens/market_screen.cpp": "static bool Buy(u32 r) { return uiclick::Click(r, \"Buy\"); } // uiclick::Click(\n",
          "modules/hud/src/basepage.cpp": "void F() { nnkit::PlaceAt(c, 1, 2); room::SendScreenMsg(r, 1); }\n"}
    check(view_includes(pt) == ["modules/hud/src/pages/neuronet/info_view.cpp:6 includes core/game/screens/nnhelp_screen.h",
                                "modules/hud/src/pages/neuronet/info_view.cpp:7 includes modules/hud/src/nnpage.h"],
          "a view includes only the draw kits and a screen's model: " + "; ".join(view_includes(pt)))
    # the views by name (audit 296_ RF2): a planted game read, clock read and static in a view are found; the kit's plain glyph forms are not
    check(VIEW_HIDDEN.pattern != BENCH_HIDDEN.pattern, "the views' hidden rule is the core's without the glyph forms (its text matched)")
    pv = {"modules/hud/src/pages/dealers/status_view.cpp": ("void View() { Glyph(glyphs::R3, 1, 2, 3, 4); GlyphWidth(glyphs::RS, 2); }\n"
                                                            "static float Planted() { return uiopt::Get().textSize + GetTickCount(); }\n"
                                                            "static int s_count = 0;\n")}
    check(len(view_hidden(pv)) == 2 and all("status_view.cpp:2" in f for f in view_hidden(pv)),
          "a planted settings read and clock read in a view are found, the glyph forms are not: " + "; ".join(view_hidden(pv)))
    check([s[2] for s in view_statics(pv)] == ["s_count"], "a planted mutable static in a view is found")
    check(duplicate_names(["core/a/x.h", "core/b/x.h", "modules/hud/src/x.h", "modules/hud/src/pages/dealers/list_view.cpp",
                           "modules/hud/src/pages/neuronet/list_view.cpp", "modules/npc/src/list_view.cpp"])
          == ["x.h in core: core/a/x.h, core/b/x.h",
              "list_view.cpp in modules/hud: modules/hud/src/pages/dealers/list_view.cpp, modules/hud/src/pages/neuronet/list_view.cpp"],
          "a file name twice in one tree is refused, once in each of two trees is not")
    check(pages_calls(pt) == ["modules/hud/src/pages/neuronet/info_page.cpp:2 hk::Call", "modules/hud/src/pages/neuronet/info_page.cpp:3 exe::"],
          "a page's own game call is refused (not in a comment; the runtime's park allowed): " + "; ".join(pages_calls(pt)))
    check(sorted(w for _, _, w in borrowed_uses(pt)) == ["Click", "PlaceAt", "SendScreenMsg"],
          "the borrowed uses: a control's click, a control thrown, a screen message (not in a comment)")
    real_borrowed = len(borrowed_uses(real))
    check(real_borrowed == PAGES_BORROWED, f"the real tree is at the pages' borrowed baseline ({real_borrowed}, baseline {PAGES_BORROWED})")
    check(view_includes(real) == [] and duplicate_names(sources) == [] and pages_calls(real) == [],
          "the real tree: views include only the kits and models, every name once in its tree, no page calls the game")
    # HUD 2's game-free core (audit 71b B3c): the statics rule on in-memory sources, each planted violation found, the allowed forms not
    st = ("namespace hud2\n{\n"
          "static FrameHost g_host;\n"                     # 3  found (a mutable file-scope static)
          "static const PartsIn kNoIn;\n"                  #    const: not found
          "static const PartsIn* g_in = &kNoIn;\n"         # 5  found (a mutable pointer to const)
          "static const wchar_t* const kWords[2] = {L\"A\", L\"B\"};\n"
          "constexpr const wchar_t* kList[2] = {L\"A\", L\"B\"};\n"
          "int g_plain = 1;\n"                             # 8  found (namespace scope, no keyword)
          "inline float g_inline = 0;\n"                   # 9  found
          "extern int g_extern;\n"                         # 10 found
          "static void (*g_fn)() = nullptr;\n"             # 11 found (a function pointer)
          "alignas(4) static void (*g_aligned)() = nullptr;\n"  # found (a pointer after closed parentheses)
          "template <size_t N> int Pick(const char* const (&names)[N], int d);\n"  # a function: an array's reference its parameter
          "static double NoSeconds() { return 0; }\n"
          "float Draw(const Model& m, float a = 1.0f);\n"
          "struct S\n{\n    float t = 0;\n    static int s_count;\n    static constexpr int kN = 2;\n    bool Up() const { return t > 0; }\n};\n"
          "void F()\n{\n    static std::vector<int> rows;\n    static const int kCmds[2] = {1, 2};\n    int local = 0;\n"
          "    auto f = [&](int x) { static int s_in = x; return x; };\n    for (int i = 0; i < 2; ++i) { local += i; }\n}\n"
          "static struct\n{\n    float update = 0;\n} g_perf;\n"
          "static int g_brace{0};\nstatic Foo g_obj{};\nstatic const int kBrace{2};\n"  # brace initialisers (the verifier's finding)
          "template <class T> T g_tpl = T();\ntemplate <class T> constexpr T kTpl = T();\n"
          "void G()\n{\n    static int s_brace{3};\n    try { local(); } catch (...) {}\n}\n"
          "class C\n{\npublic: static int s_pub;\nprivate:\n    static int s_priv = 0;\nprotected: int m_member;\n};\n"  # after a label
          "void H(int x)\n{\n    switch (x)\n    {\n    case K::A: static int s_case = 0; break;\n    default: static int s_def; break;\n    }\n}\n"
          "template <class T, class = void> struct Takes : std::false_type\n{\n};\n"  # braces inside decltype: no variable
          "template <class T> struct Takes<T, std::void_t<decltype(T{(void(0), Any{})})>> : std::true_type\n{\n};\n"
          "static int g_after_decltype = 0;\n"  # found: the scan is back in step after the specialisation
          "struct Writer;\nclass Reader;\nenum class Kind;\n"  # forward declarations: no variable (hud2_state_io.h's Writer, E3)
          "void D()\n{\n    std::vector<decltype(x)> v(Make([] { static int s_after_closed = 0; return 1; }));\n}\n"  # found (B4a verifier)
          "} // namespace hud2\n")
    got_st = [name for _, name in mutable_statics(st)]
    want_st = ["g_host", "g_in", "g_plain", "g_inline", "g_extern", "g_fn", "g_aligned", "s_count", "rows", "s_in", "g_perf", "g_brace", "g_obj",
               "g_tpl", "s_brace", "s_pub", "s_priv", "s_case", "s_def", "g_after_decltype", "s_after_closed"]
    check(got_st == want_st, "the bench core's statics rule: mutable file, namespace, inline, extern, function-pointer, class, local and lambda statics "
                             "found; const, constexpr, functions, members and locals not (" + ", ".join(got_st) + ")")
    planted_static = BENCH_CORE[2]  # hud2_parts.cpp
    real_bench = bench_includes(real) + bench_hidden(real)
    real_statics = [s for s in bench_statics(real) if (s[0], s[2]) not in BENCH_BOUND]
    check(not real_bench and not real_statics and all(p in real for p in BENCH_CORE),
          "the real tree: the bench core includes only game-free headers, holds no mutable static beside its binding, reads no live host state")
    with_static = dict(real, **{planted_static: real[planted_static] + "\nnamespace hud2\n{\nstatic int g_planted = 0;\n}\n"})
    check([s[2] for s in bench_statics(with_static) if (s[0], s[2]) not in BENCH_BOUND] == ["g_planted"],
          "a planted static in " + planted_static + " is found")
    with_include = dict(real, **{BENCH_CORE[4]: '#include "game/fl.h"\n' + real[BENCH_CORE[4]]})  # hud2_target.cpp
    check(any("game/fl.h" in line for line in bench_includes(with_include)), "a planted game include in " + BENCH_CORE[4] + " is found")
    with_read = dict(real, **{BENCH_CORE[1]: real[BENCH_CORE[1]] + "\nstatic bool Planted() { return uiopt::Get().hudThreats && GetTickCount(); }\n"})
    check(len(bench_hidden(with_read)) == 2, "a planted live read of the settings and the clock in " + BENCH_CORE[1] + " is found")
    # one line of each refused kind, each reported with file:line and its call (the 277 verifier: two alternatives once sat
    # outside the group and crashed the report); the readers' from-bytes entries (utf::LeavesOf, ini::Parse) stay allowed
    kinds = ["uiopt::Get(", "hudrows::g", "glyphs::Current(", "deckmode::g_on", "hudsize::g_scale", "textfit::MinSize",
             "promptfit::Hud2Scale", "GetTickCount", "GetTickCount64", "timeGetTime", "QueryPerformanceCounter", "perf::Now",
             "Glyph(", "GlyphWidth(", "ini::Read(", "ini::DataPath(", "ini::DataFiles(", "utf::Leaves("]
    planted_file = BENCH_CORE[-1]  # reticle_look.cpp
    planted_lines = "".join(f"void K{i}() {{ auto x = {k}{'p)' if k.endswith('(') else '(p)'}; }}\n" for i, k in enumerate(kinds)) + \
        "void Ok() { auto a = utf::LeavesOf(b); auto c = ini::Parse(b); auto d = Glyph(style); }\n"
    try:
        got_kinds = bench_hidden({planted_file: planted_lines})
    except Exception as e:  # a crash is a failed check, not a dead selftest
        got_kinds = [f"CRASH {type(e).__name__}: {e}"]
    want_kinds = [f"{planted_file}:{i + 1} {k}" for i, k in enumerate(kinds)]
    check(got_kinds == want_kinds, "one line of each refused live read or file open is reported with file:line, "
                                   "the from-bytes readers not (" + "; ".join(got_kinds) + ")")
    print("        the bench core's report with the planted static (what --enforce prints):")
    fails_enforce, fails_report = bench_report(False, {planted_static: with_static[planted_static]})
    check(fails_enforce and fails_report, "--enforce and the plain report refuse the planted static")
    # HUD 2's workers (mode tests I8): the real tree passes; a planted thread with no Shutdown in GiveBack, and the real
    # mapcells::Shutdown() taken out of GiveBack, are each found; a call only in a comment does not count
    check(not giveback_missing(real), "the real tree: every HUD 2 file with CreateThread has its Shutdown in GiveBack")
    planted_thread = "modules/hud/src/planted_worker.cpp"
    with_thread = dict(real, **{planted_thread: "namespace plantedworker\n{\nvoid Start() { CreateThread(nullptr, 0, nullptr, nullptr, 0, nullptr); }\n"
                                                 "void Shutdown() {}\n}\n"})
    check(giveback_missing(with_thread) == [f"{planted_thread}: CreateThread, but plantedworker::Shutdown() is not in {GIVEBACK_FILE} GiveBack"],
          "a planted HUD 2 thread with no Shutdown in GiveBack is found")
    entry = real[GIVEBACK_FILE]
    without = dict(real, **{GIVEBACK_FILE: re.sub(r"\bmapcells::Drop\(\);", "// mapcells::Drop();", entry, count=1)})
    check(entry != without[GIVEBACK_FILE] and any("mapcells" in line for line in giveback_missing(without)),
          "mapcells::Drop() taken out of GiveBack (left in a comment) is found")
    # the Drop form (audit 312_): Drop() in GiveBack + Shutdown() in hud2entry::Shutdown is accepted; Drop() alone is refused
    dropper = "namespace planteddrop\n{\nvoid Start() { CreateThread(nullptr, 0, nullptr, nullptr, 0, nullptr); }\nvoid Drop() {}\nvoid Shutdown() {}\n}\n"
    in_giveback = re.sub(r"(\bmapcells::Drop\(\);)", r"\1 planteddrop::Drop();", entry, count=1)
    both = re.sub(r"(?m)^(void\s+Shutdown\s*\(\s*\)\s*\{)", r"\1 planteddrop::Shutdown();", in_giveback, count=1)
    planted_drop = "modules/hud/src/planted_drop.cpp"
    check(in_giveback != entry and both != in_giveback and not giveback_missing(dict(real, **{planted_drop: dropper, GIVEBACK_FILE: both})),
          "a planted thread with Drop() in GiveBack and Shutdown() in hud2entry::Shutdown is accepted")
    check(giveback_missing(dict(real, **{planted_drop: dropper, GIVEBACK_FILE: in_giveback})) ==
          [f"{planted_drop}: CreateThread, planteddrop::Drop() in GiveBack but planteddrop::Shutdown() is not in {GIVEBACK_FILE} Shutdown"],
          "a planted thread with Drop() in GiveBack and no Shutdown() in hud2entry::Shutdown is refused")
    no_stop = dict(real, **{GIVEBACK_FILE: re.sub(r"(?m)^(\s*)mapcells::Shutdown\(\);", r"\1// mapcells::Shutdown();", entry, count=1)})
    check(no_stop[GIVEBACK_FILE] != entry and any("mapcells::Drop() in GiveBack but mapcells::Shutdown()" in line for line in giveback_missing(no_stop)),
          "the real mapcells::Shutdown() taken out of hud2entry::Shutdown (left in a comment) is refused")
    print("        the workers' report with the planted thread (what --enforce prints):")
    fails_enforce, fails_report = giveback_report({planted_thread: with_thread[planted_thread]})
    check(fails_enforce and fails_report, "--enforce and the plain report refuse the planted thread")
    # HUD 2's new core is general (HUD2CORE): the planted fixture's 6 lines found, its 2 passing lines not; a branch on the
    # screen's height planted in the real h2_frame.cpp refused
    planted = general_findings("fixture", GENERAL_FIXTURE)
    check(sorted(int(p.split(":")[1]) for p, _ in planted) == [1, 2, 3, 4, 5, 6], "the general rule finds the fixture's 6 lines and passes its last 2")
    frame = "modules/hud/src/h2/h2_frame.cpp"
    print("        the general rule's report with a planted branch (what --enforce prints):")
    fails_enforce, fails_report = general_report(False, {frame: real.get(frame, "") + "\nint Planted(float H) { return H < 900 ? 1 : 2; }\n"})
    check(fails_enforce and fails_report, "--enforce and the plain report refuse a branch on the screen's height in HUD 2's new core")
    # a player's settings written whole or not at all (INIWRITE): the fixture's 7 lines found, its 2 reads not; a new one refused
    check([p.split(" ")[0] for p in inplace_findings("fixture", INPLACE_FIXTURE)] == [f"fixture:{n}" for n in range(1, 8)],
          "the in-place rule finds the fixture's 7 writes and passes its 2 reads")
    movies = "modules/movies/src/impl/movies.cpp"
    print("        the in-place rule's report with a planted write (what --enforce prints):")
    fails_enforce, fails_report = inplace_report({movies: real.get(movies, "") + "\nvoid P() { WritePrivateProfileStringA(\"a\", \"b\", \"c\", \"d\"); }\n"})
    check(fails_enforce and fails_report, "--enforce and the plain report refuse a new WritePrivateProfileString in a module")
    # a pass's device states have one keeper: the fixture's 5 lines found, its 4 others not; a new maker and a state nobody keeps refused
    check([p.split(" ")[0] for p in state_findings("fixture", STATE_FIXTURE, state_kept(real.get(STATE_LISTS, "")))] == [f"fixture:{n}" for n in range(1, 6)],
          "the state rule finds the fixture's 5 lines and passes its last 4")
    drawer = "core/game/render.cpp"
    print("        the state rule's report with a planted maker (what --enforce prints):")
    fails_enforce, fails_report = state_report({drawer: real.get(drawer, "") + "\nvoid P(void* d, u32* b) { VCall<HRESULT>(d, 57, 1u, b); }\n"})
    check(fails_enforce and fails_report, "--enforce and the plain report refuse a state block made in the renderer")
    fails_enforce, fails_report = state_report({drawer: real.get(drawer, "") + "\nvoid P() { SetRS(26, 1); }\n"})
    check(fails_enforce and fails_report, "... and a state set there that the keeper's lists lack")
    print(f"selftest: {'OK' if not bad else 'FAILED'} ({len(bad)} failure(s))")
    return not bad


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if "--selftest" in argv:
        return 0 if selftest() else 1
    if "--changed" in argv or "--staged" in argv or "--range" in argv:
        return changed_report(argv)
    enforce = "--enforce" in argv
    listing = "--list" in argv
    owners = read_map()
    # the zones first: tools\test\drift_check.ps1 takes the last line printed as its row, and that stays the module boundary's summary
    zones_enforce, zones_report = zone_report(listing)
    pages_enforce, pages_fail = pages_report(listing)  # the page framework's rules (audit 70b F1b)
    bench_enforce, bench_fail = bench_report(listing)  # HUD 2's game-free core (audit 71b B3c)
    threads_enforce, threads_fail = giveback_report()  # HUD 2's workers given back (mode tests I8)
    general_enforce, general_fail = general_report(listing)  # HUD 2's new core is general (HUD2CORE)
    inplace_enforce, inplace_fail = inplace_report()  # a player's settings written whole or not at all (INIWRITE)
    state_enforce, state_fail = state_report()  # a pass's device states have one keeper
    sign_enforce, sign_fail = sign_report()  # a button's sign has one height
    zones_enforce = sign_enforce or zones_enforce or pages_enforce or bench_enforce or threads_enforce or general_enforce or inplace_enforce or state_enforce
    zones_report = sign_fail or zones_report or pages_fail or bench_fail or threads_fail or general_fail or inplace_fail or state_fail
    stale = stale_lines()
    print(f"module_lint: {len(stale)} map rows point past their file")
    for line in stale[:20]:
        print("  " + line)
    pairs = collections.Counter()
    crossings = []
    unowned = 0
    missing = []
    for source, owner in sorted(owners.items()):
        path = os.path.join(ROOT, source)
        if not os.path.exists(path):
            missing.append(source)
            continue
        if owner in UNOWNED:
            unowned += 1
            continue
        with open(path, encoding="utf-8", errors="replace") as f:
            for number, line in enumerate(f, 1):
                match = INCLUDE.match(line)
                if not match:
                    continue
                target = resolve(source, match.group(1), owners)
                if target is None:
                    continue
                to = owners[target]
                if to in UNOWNED or to == owner or to == "core":
                    continue
                pairs[(owner, to)] += 1
                crossings.append(f"{source}:{number} {owner} -> {to} ({os.path.basename(target)})")
    # most of core is not in the map, and a module's header included there is the crossing that matters most
    core_files = subprocess.run(["git", "-C", ROOT, "ls-files", "core"], capture_output=True, text=True).stdout.split("\n")
    for source in core_files:
        if source in owners or not source.endswith((".cpp", ".h")):
            continue
        with open(os.path.join(ROOT, source), encoding="utf-8", errors="replace") as f:
            for number, line in enumerate(f, 1):
                match = INCLUDE.match(line)
                target = resolve(source, match.group(1), owners) if match else None
                if target and target.startswith("modules/"):
                    pairs[("core", owners[target])] += 1
                    crossings.append(f"{source}:{number} core -> {owners[target]} ({os.path.basename(target)})")
    print(f"module_lint: {len(owners)} files mapped, {unowned} without one owner yet, {len(crossings)} crossings")
    for (a, b), count in pairs.most_common():
        print(f"  {a} -> {b}: {count}")
    if listing:
        print("\n".join(crossings))
    for source in missing:
        print(f"  MISSING: {source} (in the map, not on disk)")
    # a cut module (its files are under modules\) reaches the rest only through core, from the day it is cut
    cut = {owner for path, owner in owners.items() if path.startswith("modules/")}
    out_of_cut = [c for c in crossings if c.split(" ")[1] in cut]
    for line in out_of_cut:
        print("  CUT MODULE CROSSES: " + line)
    print(f"module_lint: cut modules {sorted(cut)}, {len(out_of_cut)} crossings out of them")
    # .gitignore is a whitelist: P5's first commit left a module's new files behind, and it still built here
    git = ["git", "-C", ROOT, "ls-files", "--others", "modules"]
    loose = [f for f in subprocess.run(git, capture_output=True, text=True).stdout.split("\n") if f]
    for path in loose:
        print("  NOT TRACKED: " + path)
    misplaced = sorted(f"{p}: owner {o}" for p, o in owners.items() if p.startswith("modules/") and p.split("/")[1] != FOLDER.get(o))
    tracked = subprocess.run(["git", "-C", ROOT, "ls-files", "modules"], capture_output=True, text=True).stdout.split("\n")
    unlisted = sorted(f for f in tracked if f.endswith((".cpp", ".h")) and f not in owners)
    for line in misplaced:
        print("  NOT IN ITS OWNER'S FOLDER: " + line)
    for line in unlisted:
        print("  NOT IN THE MAP: " + line)
    print(f"module_lint: {len(misplaced)} files outside their owner's folder, {len(unlisted)} sources not in the map")
    bare = unguarded()
    for line in bare:
        print("  VIEW ENTRY WITHOUT A GUARD: " + line)
    print(f"module_lint: {len(bare)} view entries without a guard")
    if out_of_cut or loose or bare or zones_report or (enforce and (crossings or missing or unowned or misplaced or unlisted or zones_enforce)):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
