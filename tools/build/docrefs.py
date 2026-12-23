#!/usr/bin/env python
"""The doc reference check: every backticked repository path in a tracked .md file must exist.

Two kinds of backticked tokens are checked (the whole token, else its first word):
- rooted paths, whose first part is a top-level folder or file of the repository (`docs\\STATE.md`,
  `tools\\test\\harness\\flctl.ps1`, `..\\docs\\kb\\`): they must resolve against the repository root, the doc's own folder
  or a module folder (controller\\, subtitles\\, subtitles\\review\\); `..\\` from the root reaches the environment
  folder (`FLvibed\\...` counts from there). `x\\name` without an extension also counts as `x\\name.*`.
- other paths with a file extension or a trailing slash (`missions\\Leg.ps1`, `notes.md`): written relative to a
  folder named nearby, so they count when any tracked file or folder ends with them, or anything in the git-ignored
  local material on disk (LOCAL_POOL: research\\, the review's work folders, the generated kb tables, the
  environment's hooks).
Paths into absent local material (a fresh clone without research\\ or Install\\) are not judged. Skipped: placeholders
(`<n>`, `YYYY`, `Mxx`, `%..%`, `$..`), URLs, game-data paths (`DATA\\..`, `EXE\\..`, `.ini` / `.cmp` / `.3db` names),
evidence tags (`R2\\frames\\..`, docs\\LEG_DOSSIER.md's shorthand) and fragments (`_combat.cpp`, `.launches.tsv`). Not
checked: docs\\research\\ (its own check-up round, docs\\research\\README.md) and
subtitles\\review\\docs\\SUBTITLE_WORKFLOW.md (a proposal: it names files not built yet).

Every relative markdown link in every tracked .md must reach a file too, docs\\research\\ included.

--export judges the public repository: what `git archive` leaves out (`export-ignore`) does not exist there, so a public doc must
not link to it or name it by a rooted path. tools\\build\\package.ps1 stops a release on it.

Usage (the repository's Python: research\\tools\\ocr\\.venv\\Scripts\\python.exe -I):
    tools\\build\\docrefs.py           list broken references (file:line token); exit 1 when any (tools\\test\\drift_check.ps1 "doc-refs")
    tools\\build\\docrefs.py --export  list the public docs' references a public reader cannot follow: into export-ignored
                                       files, the private history tag or audit folder, a link into local-only folders
                                       (research\\, Install\\, .flvibed\\, build\\, scratch\\), a bare-name mention of
                                       OWNER_WORDS.md / CLAUDE.md / tools\\ai on a line that does not say it is private
                                       (the .md docs and the Feature Tour's .html); exit 1 when any
    tools\\build\\docrefs.py --staged  only the lines the index adds to staged .md files (the pre-commit hook; fast)
"""
import fnmatch
import glob
import io
import os
import re
import subprocess
import sys
import tarfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXTS = ("md", "ps1", "py", "js", "tsv", "json", "cpp", "h", "txt", "cmd", "html", "lss", "toml", "lock", "mkv", "jpg",
        "png", "mp4", "csv", "log", "fl")
NAMED = ("md", "ps1", "py", "js", "tsv", "json", "cpp", "h", "cmd")  # bare file names judged
LOCAL = ("research", "Install", "build")
LOCAL_POOL = ("research", "subtitles/review/FLSubtitles", "docs/data/kb", "../.claude", "../.flvibed", "Install/instances")
# outside research notes (docs\compatibility\: they name the studied projects' own files);
# SUBTITLE_WORKFLOW.md: a plan naming files that do not exist yet
SKIP_DOCS = ("docs/OWNER_WORDS.md", "docs/compatibility/", "subtitles/review/docs/SUBTITLE_WORKFLOW.md")
SKIP_TOKEN = re.compile(r"[<>{}|=]|YYYY|Mxx|nnn|%|\$|afk\.flag|\w\.\.\w|^R\d[\\/]|^https?:|://|^[A-Z]:\\|\.\.\.|^_|^\.\w|^/|^(calm|combat|reticle)\.\w+\.|(^|[\\/])EXE[\\/]")
GAME = re.compile(r"^(DATA|EQUIPMENT|SHIPS|MISSIONS|UNIVERSE|AUDIO|FX|AI|SAVE|FLDOCS|AppData|Interface"
                  r"|MaterialAnim|VMesh\w*|Cons|Cmpnd)[\\/]", re.I)
MODULES = ("subtitles/review/",) + tuple(f"modules/{m}/" for m in sorted(os.listdir(os.path.join(ROOT, "modules"))))
GENERATED = ("core_all.h", "yvals_core.h")  # written by build.cmd into build\\<config>\\; the second is the compiler's
LINK = re.compile(r"\]\(([^)\s#]+)(?:#[^)\s]*)?\)")


def tracked():
    out = subprocess.run(["git", "-C", ROOT, "ls-files"], capture_output=True, text=True, check=True).stdout
    return [l for l in out.splitlines() if l]


def local_index():
    """Every path in the git-ignored local material that is on disk (relative to the root, forward slashes)."""
    out = []
    for sub in LOCAL_POOL:
        for d, dirs, fs in os.walk(os.path.normpath(os.path.join(ROOT, sub))):
            dirs[:] = [x for x in dirs if x not in (".venv", "__pycache__", ".git")]
            rel = os.path.relpath(d, ROOT).replace("\\", "/")
            out.append(rel + "/")
            out.extend(rel + "/" + f for f in fs)
    return out


def suffix_hit(p, pool):
    if "*" in p:
        return any(fnmatch.fnmatch(f, p) or fnmatch.fnmatch(f, "*/" + p) for f in pool)
    return any(f == p or f.endswith("/" + p) for f in pool)


def exported(files):
    """The files `git archive` keeps, from the archive itself: check-attr reads `tools/ai/ export-ignore` as nothing."""
    archive = subprocess.run(["git", "-C", ROOT, "archive", "--format=tar", "HEAD"], capture_output=True, check=True).stdout
    with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
        kept = {m.name for m in tar.getmembers() if m.isfile()}
    return kept & set(files)


def relative_links(line):
    # a target with no folder and no extension is C in a sentence (`](cmd)`); ../../releases is GitHub's own page
    return [t for t in LINK.findall(line) if not re.match(r"[a-z]+:", t) and not t.startswith("/") and ("/" in t or "." in t) and "releases/" not in t]


def check_links(files, only=None):
    """Relative markdown links that reach nothing (only: {doc: line numbers} to judge, the --staged scope)."""
    bad = 0
    for doc in (sorted(only) if only is not None else files):
        if not doc.endswith(".md") or not os.path.isfile(os.path.join(ROOT, doc)):
            continue
        for n, line in enumerate(open(os.path.join(ROOT, doc), encoding="utf-8", errors="replace"), 1):
            if only is not None and n not in only[doc]:
                continue
            for target in relative_links(line):
                full = os.path.normpath(os.path.join(ROOT, os.path.dirname(doc), target.replace("\\", "/")))
                if not os.path.exists(full) and not (only is not None and already_there(doc, target)):
                    bad += 1
                    print(f"{doc}:{n}  link {target}")
    return bad


# Private by design and NAMED on purpose by the public developer docs (the maintainer's card of 25 Nov 2026: the public copy
# carries STATE, the designs, the game facts and CONTRIBUTING; the maintainer's words, the AI layer, the AI maps and the save notes
# stay back): a backticked name of one of these may stand in a public doc (the doc says it is not in the export); a
# markdown link to one never may. tools\build\private_check.py still guards secrets, e-mail, user names and paths.
NAMED_PRIVATE = ("docs/OWNER_WORDS.md", "docs/game/missions/SAVES.md")
NAMED_PRIVATE_PREFIX = ("tools/ai/",)


def named_private(p):
    return p in NAMED_PRIVATE or p.startswith(NAMED_PRIVATE_PREFIX) or p == "tools/ai" or p.endswith("CLAUDE.md")


UNFOLLOWABLE = re.compile(r"history-2026-11-25|audit_2026-11-12")
LOCAL_ONLY = ("research", "Install", ".flvibed", "build", "scratch")
# A bare-name mention (backticked or not) of a private file a public reader is sent to: the maintainer's words file, an
# assistant map, the AI layer. It may stand only on a line that says it is not public; otherwise point at the public home
# (the design's Decisions list, the module's README.md) instead. Public .md and .html (the Feature Tour) are read.
PRIVATE_NAME = re.compile(r"OWNER_WORDS|CLAUDE\.md|tools[\\/]ai\b")
SAYS_PRIVATE = re.compile(r"not in the public (copy|export)|export-ignored|\bprivate\b|outside git", re.I)


def check_export(files):
    """A public doc's links and rooted paths into files the export leaves out."""
    public = exported(files)
    private = [f for f in files if f not in public]
    private_set = set(private)
    names = {f for f in private if "/" in f and not named_private(f)}
    folders = ("tools/ai",)
    bad = 0
    for doc in sorted(public):
        if doc.endswith(".html") and doc.startswith("docs/"):
            for n, line in enumerate(open(os.path.join(ROOT, doc), encoding="utf-8", errors="replace"), 1):
                for m in PRIVATE_NAME.finditer(line):
                    if not SAYS_PRIVATE.search(line):
                        bad += 1
                        print(f"{doc}:{n}  {m.group(0)} (private, named as if present)")
            continue
        if not doc.endswith(".md") or doc in ("CHANGELOG.md",) or doc.startswith("docs/spec/"):
            continue
        for n, line in enumerate(open(os.path.join(ROOT, doc), encoding="utf-8", errors="replace"), 1):
            hits = []
            if not SAYS_PRIVATE.search(line):
                hits += [f"{m.group(0)} (private, named as if present)" for m in PRIVATE_NAME.finditer(line)]
            for target in relative_links(line):
                full = os.path.normpath(os.path.join(os.path.dirname(doc), target.replace("\\", "/"))).replace("\\", "/")
                if full in private_set or full.startswith(folders):
                    hits.append(target)
            for tok in re.findall(r"`([^`\n]+)`", line):
                p = re.sub(r"(#.*|:\d+(-\d+)?)$", "", tok.split(" ")[0].rstrip(".,;:)")).replace("\\", "/")
                while p.startswith("../"):
                    p = p[3:]
                if named_private(p):
                    continue
                if p in names or p.startswith(tuple(f + "/" for f in folders)) or p in folders:
                    hits.append(tok)
            # what a public reader cannot follow at all: the development repository's private history tag and the audit
            # folder it holds, and a link into local-only material (naming research\ or Install\ in prose is fine)
            for m in UNFOLLOWABLE.finditer(line):
                hits.append(f"{m.group(0)} (private history)")
            for target in relative_links(line):
                full = os.path.normpath(os.path.join(os.path.dirname(doc), target.replace("\\", "/"))).replace("\\", "/")
                if full.split("/")[0] in LOCAL_ONLY or full.startswith(("../.flvibed", "../.claude")):
                    hits.append(f"link {target} (local only)")
            for hit in hits:
                bad += 1
                print(f"{doc}:{n}  {hit}")
    print(f"export references: {bad} a public reader cannot follow" if bad else "export references: none a public reader cannot follow")
    return int(bad > 0)


REMOVED = {}  # --staged: {doc: the text of the lines the index removes}; a reference already there is not new


def staged_lines():
    """{doc: set of line numbers} the index adds or changes in staged .md files (the pre-commit hook's scope)."""
    out = subprocess.run(["git", "-C", ROOT, "diff", "--cached", "-U0", "--no-color", "--diff-filter=AMR", "--", "*.md"],
                         capture_output=True, text=True, encoding="utf-8", errors="replace", check=True).stdout
    added, doc = {}, None
    for line in out.splitlines():
        if line.startswith("+++ "):
            doc = line[6:] if line.startswith("+++ b/") else None
        elif line.startswith("@@") and doc:
            m = re.search(r"\+(\d+)(?:,(\d+))?", line)
            start, count = int(m.group(1)), int(m.group(2) or 1)
            added.setdefault(doc, set()).update(range(start, start + count))
        elif line.startswith("-") and not line.startswith("--- ") and doc:
            REMOVED[doc] = REMOVED.get(doc, "") + line[1:] + "\n"
    return added


def already_there(doc, tok):
    """The same backticked token (or link target) stood on a removed line: an old reference, not a new one (plain text
    that only now gets backticks counts as new)."""
    old = REMOVED.get(doc, "")
    return tok in {t.strip() for t in re.findall(r"`([^`\n]+)`", old)} or f"]({tok}" in old


def main():
    files = tracked()
    if "--export" in sys.argv:
        return check_export(files)
    # --staged: only the lines a commit adds to staged documents (the pre-commit hook; a reference that was already
    # broken is reported by the full run, never refused by the hook)
    only = staged_lines() if "--staged" in sys.argv else None
    if only is not None and not only:
        return 0
    roots = {f.split("/", 1)[0] for f in files} | set(LOCAL) | {"..", "FLvibed"}
    pool = files + sorted({f.rsplit("/", 1)[0] + "/" for f in files if "/" in f})
    bases_all = [ROOT, os.path.dirname(ROOT)] + [os.path.join(ROOT, m) for m in MODULES]
    local = None
    bad = 0
    for doc in (sorted(only) if only is not None else files):
        if not doc.endswith(".md") or doc.startswith(SKIP_DOCS) or not os.path.isfile(os.path.join(ROOT, doc)):
            continue
        bases = [os.path.dirname(os.path.join(ROOT, doc))] + bases_all
        text = open(os.path.join(ROOT, doc), encoding="utf-8", errors="replace").read()
        text = re.sub(r"```.*?```", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
        for n, line in enumerate(text.splitlines(), 1):
            if only is not None and n not in only[doc]:
                continue
            for tok in re.findall(r"`([^`\n]+)`", line):
                tok = tok.strip()
                heads = [tok, tok.split(" ")[0]] if " " in tok else [tok]
                heads = [re.sub(r"(#.*|:\d+(-\d+)?)$", "", h.rstrip(".,;:)")) for h in heads]
                h0 = heads[-1]
                if SKIP_TOKEN.search(h0) or SKIP_TOKEN.search(tok) or GAME.search(h0) or not re.match(r"^[\w.\-\\/*]+$", h0):
                    continue
                p0 = h0.replace("\\", "/")
                first = p0.split("/", 1)[0]
                name = p0.rstrip("/").rsplit("/", 1)[-1]
                ext = name.rsplit(".", 1)[-1].lower() if "." in name else ""
                # (runs\ is the docs' shorthand for the git-ignored test evidence research\experience\runs\<name>: never a
                # repository path since the unattended-run files went, 25 Nov 2026)
                if first == "runs":
                    continue
                rooted = "/" in p0 and first in roots or p0 in roots
                if not rooted and not (ext in EXTS or p0.endswith("/")):
                    continue
                if not rooted and "/" not in p0 and ext not in NAMED:
                    continue
                ok = False
                for h in heads:
                    p = h.replace("\\", "/")
                    for b in bases:
                        full = os.path.normpath(os.path.join(b, p))
                        if os.path.exists(full) or glob.glob(full if "*" in p else full + ".*"):
                            ok = True
                            break
                    if ok:
                        break
                if not ok and rooted:
                    lead = [x for x in p0.split("/") if x not in ("..", "FLvibed")][0]
                    ok = (lead in LOCAL and not os.path.isdir(os.path.join(ROOT, lead))) or suffix_hit(p0, pool)
                if not ok:
                    if local is None:
                        local = local_index()
                    ok = suffix_hit(p0.lstrip("./"), pool) or suffix_hit(p0.lstrip("./"), local)
                if not ok and name not in GENERATED and not (only is not None and already_there(doc, tok)):
                    bad += 1
                    print(f"{doc}:{n}  {tok}")
    bad += check_links(files, only)
    print(f"doc references: {bad} broken" if bad else "doc references: all resolve")
    return int(bad > 0)


if __name__ == "__main__":
    sys.exit(main())
