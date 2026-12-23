// FLvibed - the rules world's confinement test (tools\bench\world\world.cpp): is a path inside the world folder? Pure and
// header only; unit test tests\unit\world_confine_test.cpp. The world refuses every write of the game's DLLs outside its own
// folder, so this answers false on anything it cannot read for certain (fails closed): a relative path (the caller makes it
// full first, GetFullPathName), a ".." above the drive, a device name. Also here: which lines of the install's DACOM ini the
// world leaves out, and the compare of the install's snapshots before and after a run (any change fails the run).
#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace worldfs
{
// A full path in one spelling: '/' -> '\', the "\\?\" prefix dropped, ASCII lower case, empty and "." segments dropped, ".."
// resolved, trailing dots and spaces of a segment dropped (Win32 does the same), no trailing separator. "" = not a full path
// (no "X:\" or "\\server\share" start) or a ".." above its root.
inline std::string Norm(const std::string& in)
{
    std::string s = in;
    for (char& c : s)
        c = c == '/' ? '\\' : (c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
    if (s.compare(0, 4, "\\\\?\\") == 0)
        s.erase(0, 4);
    std::string out;
    size_t i = 0;
    if (s.size() >= 3 && s[0] >= 'a' && s[0] <= 'z' && s[1] == ':' && s[2] == '\\')
        out = s.substr(0, 2), i = 3;
    else if (s.size() >= 3 && s[0] == '\\' && s[1] == '\\' && s[2] != '\\' && s[2] != '.')
        out = "\\", i = 2; // UNC: the server and share become the first two segments
    else
        return {};
    const size_t rootLen = out.size();
    while (i <= s.size())
    {
        size_t j = s.find('\\', i);
        if (j == std::string::npos)
            j = s.size();
        std::string seg = s.substr(i, j - i);
        i = j + 1;
        if (seg == "..")
        {
            const size_t cut = out.find_last_of('\\');
            if (out.size() <= rootLen || cut == std::string::npos || cut < rootLen)
                return {};
            out.erase(cut);
            continue;
        }
        while (!seg.empty() && (seg.back() == '.' || seg.back() == ' '))
            seg.pop_back();
        if (seg.empty())
            continue;
        out += '\\';
        out += seg;
    }
    if (out.size() == rootLen)
        out += '\\'; // the drive's root itself: "c:\"
    return out;
}

// true when `path` is `root` itself or below it; a sibling that only shares a prefix ("c:\w1" against "c:\w") is not.
inline bool Inside(const std::string& path, const std::string& root)
{
    const std::string p = Norm(path), r = Norm(root);
    if (p.empty() || r.empty())
        return false;
    if (p == r)
        return true;
    if (r.back() == '\\') // a drive's root
        return p.compare(0, r.size(), r) == 0;
    return p.size() > r.size() && p.compare(0, r.size(), r) == 0 && p[r.size()] == '\\';
}

// The world's DACOM ini leaves out what a rules world must not load, by section (lower case, no brackets) and the line's
// first word: the server add-ons ([Libraries] FLHook.dll, FLSharp.dll) and the renderer. The renderer is [System] DirectX8
// and its library [Libraries] rp8.dll, which imports d3d8.dll itself; in an HD Edition install d3d8.dll is dxwrapper's
// stub, which loads dxwrapper.dll and the ReShade d3d9.dll, and their logs and settings live in the install's EXE folder.
// Without the pipeline (IID_IRenderPipeline) [System] TextureLibrary and [Engine] RenderManager fail their start with a
// DACOM error box each (TextureLibrary.cpp(776), RenderMgr.cpp(234)), so they are left out as well.
inline bool DropIniLine(const std::string& section, const std::string& line)
{
    std::string w;
    for (char c : line)
    {
        if (c == ';' || c == '=' || c == '\r' || c == '\n')
            break;
        if (c == ' ' || c == '\t')
        {
            if (w.empty())
                continue;
            break;
        }
        w += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    if (section == "libraries")
        return w == "flhook.dll" || w == "flsharp.dll" || w == "rp8.dll";
    if (section == "system")
        return w == "directx8" || w == "texturelibrary";
    if (section == "engine")
        return w == "rendermanager";
    return false;
}

// The install as the run found it: every file and folder below the folders the world must leave alone (path, last write,
// size). A snapshot that could not be read whole is not one (ok false): it never compares as "unchanged".
struct Stamp
{
    std::string path;
    unsigned long long mtime = 0, size = 0;
};
struct Snapshot
{
    bool ok = false;
    std::vector<Stamp> entries;
};

// What changed between two snapshots, one line each ("added <p>", "removed <p>", "changed <p> (size a -> b, mtime a -> b)"),
// in path order whatever order the entries came in; a snapshot not read whole, or empty, is one line saying so. Empty = the
// same install.
inline std::vector<std::string> Changes(const Snapshot& before, const Snapshot& after)
{
    if (!before.ok || before.entries.empty())
        return {"no snapshot before the run"};
    if (!after.ok || after.entries.empty())
        return {"no snapshot after the run"};
    auto sorted = [](const Snapshot& s) {
        std::vector<std::pair<std::string, const Stamp*>> v;
        for (const Stamp& e : s.entries)
            v.emplace_back(Norm(e.path).empty() ? e.path : Norm(e.path), &e);
        std::sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
        return v;
    };
    const auto a = sorted(before), b = sorted(after);
    std::vector<std::string> out;
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size())
    {
        if (j == b.size() || (i < a.size() && a[i].first < b[j].first))
            out.push_back("removed " + a[i++].second->path);
        else if (i == a.size() || b[j].first < a[i].first)
            out.push_back("added " + b[j++].second->path);
        else
        {
            const Stamp &x = *a[i++].second, &y = *b[j++].second;
            if (x.mtime != y.mtime || x.size != y.size)
                out.push_back("changed " + y.path + " (size " + std::to_string(x.size) + " -> " + std::to_string(y.size) + ", mtime " +
                              std::to_string(x.mtime) + " -> " + std::to_string(y.mtime) + ")");
        }
    }
    return out;
}
} // namespace worldfs
