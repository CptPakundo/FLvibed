// `flbench install <folder>` and `flbench prove <folder>` (audit 326_ unit E4, results under "E4 22 Nov"): the install
// picker's back end and the proof's plan. No game, no device, no window: files read, nothing in the install written.
//   flbench install <game folder> [--code-exe <decrypted Freelancer.exe>] [--out <file>]
//       what the install is (the game's version, the exe's build and its patches, the render chain, the plugins, the HUD's
//       positions, the fonts) and what the bench can draw of it natively, each line with its source; what it cannot draw or
//       has not proven is said so. Exit 0 drawable (natively, not proven until a proof set exists), 2 partly (named), 3
//       refused (named), 1 an argument error.
//   flbench prove <game folder> [--code-exe ...] [--plan-only] [--sizes WxH,...] [--walks a,b] [--parallel 1|2] [--keep]
//       (--parallel: games at once, prove_game.ps1's -Parallel, default 2 - 1 while another proof's game runs on the PC)
//       the proof set's plan (326_ section 5: one throw-away game of the install per size) and its place in the store; the
//       plan is written there. Then the game half, detached from the foreground (nofocus.h lock 1): this program starts
//       tools\bench\classic\prove_game.ps1 (the throw-away copy, the hidden engine's walks, the judges, verdict.txt), whose
//       no-games check (tools\test\nogames.ps1) admits it while ..\.flvibed\no_games.flag stands only by the flag's flbench-prove
//       exception (the maintainer, 23 Nov 2026). Exit: the script's (0 proven, 4 not all, 7 refused, 1 failed); 0 with --plan-only.
#include "install.h"
#include "layout.h"
#include "model.h"
#include "nofocus.h"
#include "rich.h"
#include "runtime.h"
#include "text.h"
#include "../../setup/flmm_state.h"

#include <bcrypt.h>
#include <filesystem>
#include <set>
#include <sstream>
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "version.lib")

namespace classic
{
namespace
{
std::string ILower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string ITrim(std::string s)
{
    s.erase(0, s.find_first_not_of(" \t"));
    s.erase(s.find_last_not_of(" \t\r\n") + 1);
    return s;
}
std::vector<u8> ReadAll(const std::string& path)
{
    std::ifstream f(Wide(path), std::ios::binary);
    return f ? std::vector<u8>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()) : std::vector<u8>();
}
bool Exists(const std::string& path)
{
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::path(Wide(path)), ec);
}
// the game's own [Libraries] (research\game\Vanilla\Freelancer\EXE\DACOM.ini: the CD's, unchanged by the 1.1 patch)
const std::set<std::string> kGameLibraries = {"readfile.dll", "x86math.dll", "engbase.dll",  "system.dll",  "rp8.dll",
                                              "soundstreamer.dll", "soundmanager.dll", "deformable2.dll", "thorn.dll", "shading.dll",
                                              "rendcomp.dll", "alchemy.dll", "ximage.dll", "flmaterials.dll", "dosfile.dll"};
// the game's own files beside the exe (the CD install's EXE folder: research\game\Vanilla\Freelancer\EXE)
const std::set<std::string> kGameFiles = {"alchemy.dll", "common.dll", "dacom.dll", "dalib.dll", "debuglib.dll", "deformable2.dll",
                                          "ebueula.dll", "engbase.dll", "equipresources.dll", "flmaterials.dll", "gundll.dll", "imeui.dll",
                                          "infocards.dll", "luaprofile.dll", "misctext.dll", "misctextinfo2.dll", "movie.dll",
                                          "nameresources.dll", "offerbriberesources.dll", "rp8.dll", "rpclocal.dll", "readfile.dll",
                                          "remoteclient.dll", "remoteserver.dll", "rendcomp.dll", "resources.dll", "server.dll",
                                          "serverresources.dll", "shading.dll", "soundmanager.dll", "soundstreamer.dll", "system.dll",
                                          "thorn.dll", "ximage.dll", "zlib.dll", "unicows.dll", "x86math.dll", "content.dll"};
// what the bench applies natively of a plugin (the rest of what any plugin does is not modelled: replayed from a capture or absent)
const std::map<std::string, std::string> kModelled = {
    {"jflp.dll", "the interface camera's fit to the height and the font code's width H x 4 / 3 (model.cpp InterfaceProjection, text.cpp "
                 "TextScreenOf); not its other width reads (contact list clip, crosshair, news ticker, nav map), the 3D cameras"},
    {"hudshift.dll", "the HUD's positions from HudShift.ini (layout.cpp, HudShift.cpp v2.12's rules); not the gauge bars' screen x"},
    {"flplusplus.dll", "fonts.ini [FontFiles] registered privately (text.cpp OpenFonts); not its other options"},
    {"flvibed.dll", "FLvibed itself: HUD 2 through its own kit (classic\\hud2_native.cpp); its edits of the classic HUD (font sizes "
                    "under HUD 2) not modelled"},
};
} // namespace

std::string Sha1Hex(const std::vector<u8>& data)
{
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    unsigned char d[20] = {};
    std::string out;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA1_ALGORITHM, nullptr, 0) == 0 && BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0 &&
        BCryptHashData(h, const_cast<PUCHAR>(data.data()), static_cast<ULONG>(data.size()), 0) == 0 && BCryptFinishHash(h, d, 20, 0) == 0)
    {
        char b[3];
        for (unsigned char c : d)
            sprintf_s(b, "%02x", c), out += b;
    }
    if (h)
        BCryptDestroyHash(h);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    return out;
}

std::string FileVersionOf(const std::string& path, std::string* description)
{
    DWORD handle = 0;
    const DWORD n = GetFileVersionInfoSizeW(Wide(path).c_str(), &handle);
    if (!n)
        return "";
    std::vector<u8> buf(n);
    if (!GetFileVersionInfoW(Wide(path).c_str(), 0, n, buf.data()))
        return "";
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    std::string v;
    if (VerQueryValueW(buf.data(), L"\\", reinterpret_cast<void**>(&fi), &len) && fi)
    {
        char b[64];
        sprintf_s(b, "%u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS), LOWORD(fi->dwFileVersionLS));
        v = b;
    }
    if (description)
    {
        description->clear();
        struct Lang
        {
            WORD lang, cp;
        }* tr = nullptr;
        if (VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&tr), &len) && tr && len >= sizeof(Lang))
            for (const wchar_t* key : {L"FileDescription", L"ProductName"})
            {
                wchar_t q[96];
                swprintf_s(q, L"\\StringFileInfo\\%04x%04x\\%s", tr->lang, tr->cp, key);
                wchar_t* s = nullptr;
                if (VerQueryValueW(buf.data(), q, reinterpret_cast<void**>(&s), &len) && s && *s)
                {
                    char nb[256] = {};
                    WideCharToMultiByte(CP_UTF8, 0, s, -1, nb, sizeof nb - 1, nullptr, nullptr);
                    if (!description->empty())
                        *description += " / ";
                    *description += nb;
                }
            }
    }
    return v;
}

std::vector<DacomLibrary> DacomLibraries(const std::string& root)
{
    std::vector<DacomLibrary> out;
    std::set<std::string> seen;
    auto readFile = [&](const std::string& name, int depth, auto& self) -> void {
        if (depth > 8 || !seen.insert(ILower(name)).second)
            return;
        std::ifstream f(Wide(root + "\\EXE\\" + name));
        if (depth > 0)
            out.push_back({name, "", "", static_cast<bool>(f), true});
        if (!f)
            return;
        std::string line;
        bool inLib = false;
        while (std::getline(f, line))
        {
            const std::string t = ITrim(line.substr(0, line.find(';')));
            if (t.empty())
                continue;
            if (ILower(t).rfind("@include", 0) == 0) // (the dacom reader's include: a file beside the ini)
            {
                self(ITrim(t.substr(8)), depth + 1, self);
                continue;
            }
            if (t[0] == '[')
            {
                inLib = ILower(t) == "[libraries]";
                continue;
            }
            // DACOM takes the line's first word as the DLL, the rest cut at the first blank or tab (Freelancer-Decomp
            // docs\ini\engine-dacom.md section 4): "TurretZoom.dll max=1000 ..." is TurretZoom.dll with its arguments (a line
            // was skipped for holding a '=' until 23 Nov 2026)
            const size_t sp = t.find_first_of(" \t");
            if (!inLib || t.substr(0, sp).find('=') != std::string::npos)
                continue;
            DacomLibrary l;
            l.file = t.substr(0, sp);
            if (l.file.rfind(".\\", 0) == 0)
                l.file = l.file.substr(2);
            l.args = sp == std::string::npos ? "" : ITrim(t.substr(sp));
            l.from = name;
            l.exists = Exists(root + "\\EXE\\" + l.file);
            out.push_back(l);
        }
    };
    readFile("dacom.ini", 0, readFile);
    return out;
}

std::vector<PatchEdit> ReadPatchDoc(const std::string& text, const std::string& onlyFile)
{
    std::vector<PatchEdit> out;
    std::stringstream in(text);
    std::string line, file;
    while (std::getline(in, line))
    {
        line = ITrim(line);
        bool optional = false;
        if (!line.empty() && line[0] == '#')
            optional = true, line = ITrim(line.substr(1));
        // a block's head: "<file> <sha1>. Base: ..."
        const size_t sp = line.find(' ');
        if (sp != std::string::npos && line.find(". Base:") != std::string::npos && line.find(':') > sp)
        {
            if (!optional)
                file = ILower(line.substr(0, sp));
            continue;
        }
        const size_t colon = line.find(':'), arrow = line.find("->"), eq = line.find(" = ", arrow == std::string::npos ? 0 : arrow);
        if (file.empty() || colon == std::string::npos || colon > 8 || arrow == std::string::npos || eq == std::string::npos)
            continue;
        if (!onlyFile.empty() && file != ILower(onlyFile))
            continue;
        PatchEdit e;
        e.file = file;
        e.offset = static_cast<u32>(strtoul(line.substr(0, colon).c_str(), nullptr, 16));
        std::stringstream head(line.substr(colon + 1, arrow - colon - 1));
        head >> e.type;
        std::string tok;
        while (head >> tok)
            e.original += (e.original.empty() ? "" : " ") + tok;
        e.replaced = ITrim(line.substr(arrow + 2, eq - arrow - 2));
        e.what = ITrim(line.substr(eq + 3));
        if (const size_t t = e.what.find(" ~"); t != std::string::npos)
            e.what = e.what.substr(0, t);
        e.optional = optional;
        out.push_back(e);
    }
    return out;
}

namespace
{
// a patch value as bytes ("Hex 0F 85", "Int8 32", "Int32 -1", "UInt32 1125", "Float32 0.13"); alternatives ("2, 4, 8") each
std::vector<std::vector<u8>> PatchBytes(const std::string& type, const std::string& value)
{
    std::vector<std::vector<u8>> alts;
    const std::string t = ILower(type);
    if (t == "hex")
    {
        std::vector<u8> b;
        std::stringstream ss(value);
        std::string x;
        while (ss >> x)
            b.push_back(static_cast<u8>(strtoul(x.c_str(), nullptr, 16)));
        alts.push_back(b);
        return alts;
    }
    std::stringstream ss(value);
    std::string x;
    while (std::getline(ss, x, ','))
    {
        x = ITrim(x);
        if (x.empty())
            continue;
        std::vector<u8> b;
        if (t == "int8")
            b.push_back(static_cast<u8>(atoi(x.c_str())));
        else if (t == "int32" || t == "uint32")
        {
            const u32 v = static_cast<u32>(t == "int32" ? static_cast<u32>(strtol(x.c_str(), nullptr, 10)) : strtoul(x.c_str(), nullptr, 10));
            for (int i = 0; i < 4; ++i)
                b.push_back(static_cast<u8>(v >> (8 * i)));
        }
        else if (t == "float32")
        {
            const float f = static_cast<float>(atof(x.c_str()));
            u32 v = 0;
            memcpy(&v, &f, 4);
            for (int i = 0; i < 4; ++i)
                b.push_back(static_cast<u8>(v >> (8 * i)));
        }
        if (!b.empty())
            alts.push_back(b);
    }
    return alts;
}
} // namespace

std::string PatchState(const std::vector<u8>& file, const PatchEdit& e)
{
    auto at = [&](const std::vector<std::vector<u8>>& alts) {
        for (const auto& b : alts)
            if (!b.empty() && e.offset + b.size() <= file.size() && !memcmp(&file[e.offset], b.data(), b.size()))
                return true;
        return false;
    };
    if (at(PatchBytes(e.type, e.replaced)))
        return "applied";
    if (at(PatchBytes(e.type, e.original)))
        return "original";
    return "other";
}

ModPackage ReadPackage(const std::string& folder)
{
    ModPackage p;
    p.folder = folder;
    for (const char* s : {"\\script.xml", "\\Script.xml"})
        if (p.title.empty())
        {
            const std::vector<u8> b = ReadAll(folder + s);
            const std::string t(b.begin(), b.end());
            const size_t h = t.find("<header");
            const size_t n = h == std::string::npos ? h : t.find("name=\"", h);
            if (n != std::string::npos && n < h + 200)
                p.title = t.substr(n + 6, t.find('"', n + 6) - n - 6);
        }
    std::error_code ec;
    const std::filesystem::path base(Wide(folder));
    for (auto it = std::filesystem::recursive_directory_iterator(base, ec); it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
    {
        if (ec)
            break;
        const std::string rel = ILower(it->path().lexically_relative(base).string());
        const std::string top = rel.substr(0, rel.find('\\'));
        if (it->is_directory(ec))
        {
            if (it.depth() == 0 && (top == "extras" || top == "options" || top == "update"))
                it.disable_recursion_pending(); // (FLMM copies none of these: flmm.md section 3)
            continue;
        }
        if (it.depth() == 0 && (rel == "readme.txt" || rel == "readme.html" || rel == "installinfo.txt" ||
                                (rel.size() > 4 && rel.substr(rel.size() - 4) == ".xml")))
            continue;
        p.files.push_back({rel, static_cast<unsigned long long>(it->file_size(ec))});
    }
    std::sort(p.files.begin(), p.files.end());
    return p;
}

namespace
{
std::vector<ModPackage>& PackageList()
{
    static std::vector<ModPackage> packages;
    return packages;
}
} // namespace

void AddPackagePlace(const std::string& folder)
{
    KnownPackages(); // (the table's first)
    if (Exists(folder + "\\script.xml"))
        PackageList().push_back(ReadPackage(folder));
    else
    {
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(Wide(folder)), ec))
            if (e.is_directory(ec) && Exists(e.path().string() + "\\script.xml"))
                PackageList().push_back(ReadPackage(e.path().string()));
    }
}

const std::vector<ModPackage>& KnownPackages()
{
    // tools\bench\mod_places.tsv: a folder (relative to the repository, or whole; %NAME% the environment's), then 0 (it is a
    // package) or 1 (packages one level down); a package is a folder with a script.xml
    std::vector<ModPackage>& packages = PackageList();
    static bool read = false;
    if (read)
        return packages;
    read = true;
    std::ifstream t(FlvibedRoot() + "\\tools\\bench\\mod_places.tsv");
    std::string l;
    auto isPackage = [](const std::string& f) { return Exists(f + "\\script.xml"); };
    while (std::getline(t, l))
    {
        l = ITrim(l);
        if (l.empty() || l[0] == '#' || l.rfind("folder\t", 0) == 0)
            continue;
        std::stringstream ss(l);
        std::string place, depth;
        std::getline(ss, place, '\t');
        std::getline(ss, depth, '\t');
        char b[MAX_PATH * 2];
        const DWORD n = ExpandEnvironmentStringsA(place.c_str(), b, sizeof b);
        place = n && n < sizeof b ? std::string(b) : place;
        if (!(place.size() > 1 && place[1] == ':'))
            place = FlvibedRoot() + "\\" + place;
        if (atoi(depth.c_str()) == 0)
        {
            if (isPackage(place))
                packages.push_back(ReadPackage(place));
            continue;
        }
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(Wide(place)), ec))
            if (e.is_directory(ec) && isPackage(e.path().string()))
                packages.push_back(ReadPackage(e.path().string()));
    }
    return packages;
}

PackageMatch MatchPackage(const std::string& root, const ModPackage& p)
{
    PackageMatch m;
    for (const auto& f : p.files)
    {
        const std::string at = root + "\\" + f.first;
        std::error_code ec;
        const std::filesystem::path wp(Wide(at));
        if (!std::filesystem::is_regular_file(wp, ec))
        {
            ++m.missing;
            if (m.missings.size() < 12)
                m.missings.push_back(f.first);
            continue;
        }
        bool same = std::filesystem::file_size(wp, ec) == f.second;
        // the program files byte for byte (a size can hide a patched byte); the data by size (6,000-odd files of a large mod)
        if (same && (f.first.rfind("exe\\", 0) == 0 || f.first.rfind("dlls\\", 0) == 0))
            same = ReadAll(at) == ReadAll(p.folder + "\\" + f.first);
        if (same)
            ++m.same;
        else
        {
            ++m.differ;
            if (m.differs.size() < 12)
                m.differs.push_back(f.first);
        }
    }
    m.holds = !p.files.empty() && m.missing == 0 && m.differ * 20 <= static_cast<int>(p.files.size());
    return m;
}

std::string FlvibedRoot()
{
    char p[MAX_PATH * 2] = {};
    GetModuleFileNameA(nullptr, p, sizeof p);
    std::filesystem::path d = std::filesystem::path(p).parent_path(); // build\bench
    return d.parent_path().parent_path().string();
}

std::string ScratchRoot()
{
    const std::filesystem::path r = FlvibedRoot();
    std::error_code ec;
    const std::filesystem::path d = std::filesystem::is_directory(r / ".git", ec) ? r.parent_path() / ".flvibed" : r / "scratch";
    std::filesystem::create_directories(d, ec);
    return d.string();
}

bool NoGamesFlag(std::string& where)
{
    // tools\test\nogames.ps1's flag in the project's local state (CONTRIBUTING.md "Local state"): FLVIBED_STATE_DIR's when set,
    // AND always ..\.flvibed\no_games.flag beside the repository, looked for upwards from the repository (the variable adds a
    // place, never removes the real one). A place that cannot be checked counts as there (fails closed)
    char state[MAX_PATH * 2] = {};
    const DWORD sn = GetEnvironmentVariableA("FLVIBED_STATE_DIR", state, sizeof state);
    if (sn >= sizeof state)
        return where = "FLVIBED_STATE_DIR (too long to check)", true;
    if (sn)
    {
        const std::filesystem::path f = std::filesystem::path(state) / "no_games.flag";
        std::error_code ec;
        const bool there = std::filesystem::exists(f, ec);
        if (there || ec)
            return where = f.string(), true;
    }
    std::filesystem::path d = FlvibedRoot();
    for (int i = 0; i < 4 && !d.empty(); ++i, d = d.parent_path())
    {
        const std::filesystem::path f = d / ".flvibed" / "no_games.flag";
        std::error_code ec;
        const bool there = std::filesystem::exists(f, ec);
        if (there || ec)
            return where = f.string(), true;
        if (d == d.parent_path())
            break;
    }
    where.clear();
    return false;
}

std::string InstallKey(const std::string& root, std::string& made)
{
    // what decides the install's picture (326_ section 5.3: the proof names the renderer and the card): the exe (or its code
    // stand-in), dacom.ini and its includes, the chain's files, the HUD's ini files, every plugin dacom.ini loads, the interface
    // data's file names and sizes, and this machine's display adapter
    std::vector<u8> all;
    std::ostringstream m;
    auto add = [&](const std::string& label, const std::string& path) {
        const std::vector<u8> b = ReadAll(path);
        const std::string h = b.empty() ? "-" : Sha1Hex(b);
        const std::string line = label + " " + h + "\n";
        all.insert(all.end(), line.begin(), line.end());
        m << "  " << label << " " << h << "\n";
    };
    add("exe", ExeFile(root));
    add("EXE\\dacom.ini", root + "\\EXE\\dacom.ini");
    for (const char* f : {"d3d8.dll", "dxwrapper.dll", "dxwrapper.ini", "d3d9.dll", "dgVoodoo.conf"})
        add(std::string("EXE\\") + f, root + "\\EXE\\" + f);
    for (const char* f : {"DATA\\INTERFACE\\HudShift.ini", "DATA\\FONTS\\fonts.ini", "DATA\\FONTS\\rich_fonts.ini", "DATA\\cameras.ini", "EXE\\freelancer.ini"})
        add(f, root + "\\" + f);
    for (const DacomLibrary& l : DacomLibraries(root))
        if (!l.include && !kGameLibraries.count(ILower(l.file)))
            add("plugin " + l.file + (l.args.empty() ? "" : " " + l.args), root + "\\EXE\\" + l.file);
    // (23 Nov 2026: each only when present, so an install with neither keeps its key) FLPatch's rows, and a plugin the bench
    // models that the game loads on another route (HudShift from freelancer.ini [Initial SP DLLs])
    if (Exists(root + "\\EXE\\patches.ini"))
        add("EXE\\patches.ini", root + "\\EXE\\patches.ini");
    for (const RunDll& d : ReadRuntime(root).plugins)
        if (d.loads && d.route.rfind("freelancer.ini", 0) == 0 && kModelled.count(ILower(d.name.substr(d.name.find_last_of("\\/") + 1))))
            add("plugin " + d.name + " (" + d.route + ")", d.path);
    {
        std::vector<std::string> names;
        std::error_code ec;
        const std::filesystem::path data = std::filesystem::path(Wide(root)) / L"DATA" / L"INTERFACE";
        for (auto it = std::filesystem::recursive_directory_iterator(data, ec); it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
        {
            if (ec)
                break;
            if (it->is_regular_file(ec))
                names.push_back(ILower(it->path().lexically_relative(data).string()) + " " + std::to_string(it->file_size(ec)));
        }
        std::sort(names.begin(), names.end());
        std::string s;
        for (const std::string& n : names)
            s += n + "\n";
        const std::string h = Sha1Hex(std::vector<u8>(s.begin(), s.end()));
        all.insert(all.end(), h.begin(), h.end());
        m << "  DATA\\INTERFACE " << names.size() << " files (names and sizes) " << h << "\n";
    }
    {
        DISPLAY_DEVICEA dd = {};
        dd.cb = sizeof dd;
        std::string card = "-";
        for (DWORD i = 0; EnumDisplayDevicesA(nullptr, i, &dd, 0); ++i)
            if (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)
            {
                card = std::string(dd.DeviceString) + " " + dd.DeviceID;
                break;
            }
        all.insert(all.end(), card.begin(), card.end());
        m << "  the display adapter: " << card << "\n";
    }
    made = m.str();
    return Sha1Hex(all).substr(0, 16);
}

std::string ProofDir(const std::string& key) { return FlvibedRoot() + "\\research\\experience\\bench\\proof\\" + key; }

bool ProofStatus(const std::string& root, std::string& key, std::string& line, std::string* madeOut)
{
    std::string made;
    key = InstallKey(root, made);
    if (madeOut)
        *madeOut = made;
    const std::string verdict = ProofDir(key) + "\\verdict.txt";
    std::ifstream f(verdict);
    std::string first;
    if (f && std::getline(f, first) && ITrim(first) == "PROVEN")
        return line = "proven: " + verdict, true;
    line = "NOT PROVEN: no proof set for this install on this machine (" + ProofDir(key) + "; `flbench prove " + root + "`)";
    return false;
}

namespace
{
bool FaceInstalled(const std::string& face)
{
    LOGFONTA lf = {};
    lf.lfCharSet = DEFAULT_CHARSET;
    strncpy_s(lf.lfFaceName, face.c_str(), _TRUNCATE);
    bool found = false;
    HDC dc = GetDC(nullptr);
    EnumFontFamiliesExA(dc, &lf, [](const LOGFONTA*, const TEXTMETRICA*, DWORD, LPARAM p) -> int { *reinterpret_cast<bool*>(p) = true; return 0; },
                        reinterpret_cast<LPARAM>(&found), 0);
    ReleaseDC(nullptr, dc);
    return found;
}
} // namespace

InstallReport ReadInstall(const std::string& root)
{
    InstallReport r;
    r.root = root;
    std::ostringstream o;
    auto cap = [&](const std::string& what, int level, const std::string& how) { // 0 native, 1 partly, 2 not
        r.caps.push_back({what, level, how});
        r.worst = (std::max)(r.worst, level);
    };
    // ---- the game
    const std::string exePath = root + "\\EXE\\Freelancer.exe";
    const std::vector<u8> exe = ReadAll(exePath);
    if (exe.empty())
    {
        r.lines.push_back("REFUSED: " + exePath + " missing: not a Freelancer install");
        r.worst = 3;
        return r;
    }
    r.exeSha1 = Sha1Hex(exe);
    std::string desc;
    const std::string exeVer = FileVersionOf(exePath, &desc);
    r.exeVersion = exeVer;
    const bool encrypted = ExeEncrypted(exePath);
    std::string commonDesc;
    const std::string commonVer = FileVersionOf(root + "\\EXE\\common.dll", &commonDesc);
    // a known build (tools\bench\installs.tsv: the exe's SHA-1, its name, where it was seen)
    std::string known;
    {
        std::ifstream t(FlvibedRoot() + "\\tools\\bench\\installs.tsv");
        std::string l;
        while (std::getline(t, l))
            if (l.rfind(r.exeSha1 + "\t", 0) == 0)
                known = l.substr(41);
        while (!known.empty() && (known.back() == '\r' || known.back() == '\n'))
            known.pop_back();
        const size_t tab = known.find('\t');
        r.known = known.substr(0, tab), r.knownSeen = tab == std::string::npos ? "" : known.substr(tab + 1);
        for (char& c : known)
            if (c == '\t')
                c = ' ';
    }
    std::string hde;
    {
        std::ifstream cl(Wide(root + "\\CHANGELOG.md"));
        std::string l, text;
        for (int n = 0; std::getline(cl, l) && n < 40; ++n)
        {
            text += l + "\n";
            if (hde.empty() && l.rfind("## [[v", 0) == 0)
                hde = l.substr(6, l.find(']') - 6);
        }
        if (text.find("freelancer-hd-edition") == std::string::npos)
            hde.clear();
    }
    r.product = hde.empty() ? "Freelancer" : "Freelancer: HD Edition";
    // ---- the mods in it (audit 326_ "FLMM-modded installs"): FL Mod Manager's own record (tools\setup\flmm_state.h), else a mod
    // package the bench knows whose files are here (tools\bench\mod_places.tsv). Either way the folder as it stands is what
    // the game runs: base and mods together; this says what it is made of.
    std::string baseCommon = commonVer, baseNote; // (the base's own Common.dll when a mod replaced it)
    {
        const flmm::State fs = flmm::Read(flmm::FromUtf8(root));
        auto titled = [&](const flmm::Mod& m) -> std::string {
            if (!m.title.empty())
                return flmm::Utf8(m.title);
            // a known package whose files are the mod's file list (9 in 10 of the game files it lists)
            std::set<std::string> listed;
            for (const flmm::FileEntry& e : m.files)
                if (e.kind == L' ')
                    listed.insert(ILower(flmm::Utf8(e.path)));
            for (const ModPackage& p : KnownPackages())
            {
                size_t in = 0;
                for (const auto& f : p.files)
                    in += listed.count(f.first);
                if (!p.title.empty() && !listed.empty() && in * 10 >= listed.size() * 9)
                    return p.title;
            }
            return flmm::Utf8(m.name);
        };
        if (fs.any)
        {
            for (const flmm::Mod& m : fs.mods)
            {
                const std::string t = titled(m);
                if (m.record)
                    r.modsLine += (r.modsLine.empty() ? "" : ", ") + t;
                std::ostringstream d;
                d << t << (t != flmm::Utf8(m.name) ? " (FL Mod Manager's name for it: " + flmm::Utf8(m.name) + ")" : "") << ": ";
                if (!m.record)
                    d << "listed as active by FL Mod Manager, but no record of it in this folder";
                else
                    d << m.shown << " of the " << (m.files.size() - m.outside) << " game files it wrote are shown by the game"
                      << (m.options.empty() ? "" : "; its options " + flmm::Utf8(m.options)) << (m.hardLinked ? "; hard-linked to its own copy" : "")
                      << (m.readOnly ? "; some files read-only" : "");
                r.mods.push_back(d.str());
                o << "mod: " << d.str() << "\n";
                // the base's Common.dll: the original the first mod to replace it kept
                if (baseNote.empty())
                    for (const flmm::FileEntry& e : m.files)
                        if (e.backup && ILower(flmm::Utf8(e.path)) == "exe\\common.dll")
                        {
                            const std::string orig = root + "\\flmmbak\\" + flmm::Utf8(m.name) + "\\EXE\\common.dll";
                            baseCommon = FileVersionOf(orig, nullptr);
                            baseNote = " (the base's Common.dll as FL Mod Manager kept it: flmmbak\\" + flmm::Utf8(m.name) + ")";
                        }
            }
            r.modsHow = "FL Mod Manager (its record in flmmbak\\; the order: " + flmm::Utf8(fs.orderHow) + ")";
            for (const std::wstring& p : fs.problems)
                r.modProblems.push_back(flmm::Utf8(p)), o << "mods: PROBLEM: " << flmm::Utf8(p) << "\n";
            for (const std::wstring& n : fs.notes)
                o << "mods: " << flmm::Utf8(n) << "\n";
        }
        else
            for (const ModPackage& p : KnownPackages())
            {
                const PackageMatch pm = MatchPackage(root, p);
                if (!pm.holds)
                    continue;
                const std::string t = p.title.empty() ? p.folder : p.title;
                r.modsLine += (r.modsLine.empty() ? "" : ", ") + t;
                std::string d = t + ": its files are here (" + std::to_string(pm.same) + " of " + std::to_string(p.files.size()) + " the same";
                if (pm.differ)
                {
                    d += "; other here: ";
                    for (size_t i = 0; i < pm.differs.size(); ++i)
                        d += (i ? ", " : "") + pm.differs[i];
                    if (pm.differ > static_cast<int>(pm.differs.size()))
                        d += ", ...";
                }
                d += "), copied in without FL Mod Manager (no record of it here)";
                r.mods.push_back(d);
                o << "mod: " << d << "\n";
                r.modsHow = "the mod packages the bench knows (tools\\bench\\mod_places.tsv), file for file, in " + p.folder;
                for (const auto& f : p.files)
                    if (f.first == "exe\\common.dll" && baseNote.empty())
                        baseCommon.clear(), baseNote = " (Common.dll is the mod's: the base's own version is not readable here)";
            }
        o << "mods: " << (r.modsLine.empty() ? "none found (no FL Mod Manager record; no known package's files)" : r.modsHow) << "\n";
    }
    // the game's own version by Common.dll's build: 1223 the CD's 1.0, 1254 the official 1.1 patch's (HD Edition's patch list
    // names its Common.dll base "Default from the official 1.1 Freelancer patch": FileVersion 1.0.1254.x). Freelancer.exe is
    // the same program in both (the 1.1 patch replaces no Freelancer.exe: docs\MOD_COMPATIBILITY.md)
    const std::string base = baseCommon.find(".1254.") != std::string::npos ? "1.1 (Common.dll build 1254: the official patch)" + baseNote
                             : baseCommon.find(".1223.") != std::string::npos ? "1.0 (Common.dll build 1223: the CD's; the 1.1 patch not applied here)" + baseNote
                                                                                : "unknown" + (baseNote.empty() ? " (Common.dll " + (baseCommon.empty() ? std::string("-") : baseCommon) + ")" : baseNote);
    r.version = hde.empty() ? base : "changelog v" + hde + ", on Freelancer " + base;
    o << "game: " << r.product << ", " << r.version << "; Common.dll " << (commonVer.empty() ? "-" : commonVer) << "\n";
    o << "exe: " << exePath << ", " << exe.size() << " bytes, SHA-1 " << r.exeSha1 << ", FileVersion " << (exeVer.empty() ? "-" : exeVer)
      << (known.empty() ? ", not a build the bench has seen (tools\\bench\\installs.tsv)" : ", known: " + known) << "\n";
    if (encrypted)
    {
        const std::string stand = ExeFile(root);
        if (stand == exePath)
        {
            o << "exe: SafeDisc-encrypted on disk (sections stxt*: docs\\MOD_COMPATIBILITY.md): its code and data cannot be read; "
                 "--code-exe <a decrypted exe of the same build> stands in\n";
            cap("the exe's constants (text cap, mip filter, styles, positions)", 2, "SafeDisc-encrypted exe and no --code-exe");
        }
        else
            o << "exe: SafeDisc-encrypted on disk; the code read from " << stand << "\n";
    }
    // ---- the exe's patches: the install's own patch list (HD Edition's FLDOCS\BinaryEdits.patch), else the HD Edition
    // repository's for an HD Edition install
    {
        std::string doc = root + "\\FLDOCS\\BinaryEdits.patch", docHow = "the install's own FLDOCS\\BinaryEdits.patch";
        if (!Exists(doc) && !hde.empty())
            doc = FlvibedRoot() + "\\research\\repos\\freelancer-hd-edition\\FLDOCS\\BinaryEdits.patch",
            docHow = "the HD Edition repository's list (the install has none of its own)";
        const std::vector<u8> d = ReadAll(doc);
        if (d.empty())
            o << "patches: no patch list for this install: its exe's edits are not named (" << (encrypted ? "encrypted exe" : "compare it with a known build") << ")\n";
        else
        {
            const std::vector<PatchEdit> edits = ReadPatchDoc(std::string(d.begin(), d.end()), "");
            std::map<std::string, std::vector<u8>> files;
            std::map<std::string, std::map<std::string, int>> count;
            for (const PatchEdit& e : edits)
            {
                if (!files.count(e.file))
                    files[e.file] = ReadAll(root + "\\EXE\\" + e.file);
                const std::string st = files[e.file].empty() ? "no file" : PatchState(files[e.file], e);
                ++count[e.file][st + (e.optional ? " (installer option)" : "")];
                if (e.file == "freelancer.exe" || e.file == "rp8.dll")
                    r.patches.push_back(e.file + " " + [&] { char b[16]; sprintf_s(b, "%06X", e.offset); return std::string(b); }() + " " + st +
                                        (e.optional ? " (option)" : "") + ": " + e.what);
            }
            o << "patches (" << docHow << ", " << edits.size() << " edits):";
            for (const auto& f : count)
            {
                o << " " << f.first << " [";
                bool first = true;
                for (const auto& s : f.second)
                    o << (first ? "" : ", ") << s.second << " " << s.first, first = false;
                o << "]";
            }
            o << "\n";
        }
    }
    // ---- the render chain
    {
        std::string chain;
        const std::string d3d8 = root + "\\EXE\\d3d8.dll";
        if (Exists(d3d8))
        {
            std::string dd;
            const std::string v = FileVersionOf(d3d8, &dd);
            chain = "EXE\\d3d8.dll (" + (dd.empty() ? std::string("no description") : dd) + " " + v + ")";
            const bool dxw = Exists(root + "\\EXE\\dxwrapper.dll") && Exists(root + "\\EXE\\dxwrapper.ini");
            if (dxw)
            {
                std::string wd;
                const std::string wv = FileVersionOf(root + "\\EXE\\dxwrapper.dll", &wd);
                chain += " -> dxwrapper.dll " + wv;
                bool ok = false;
                for (const IniLine& l : ReadIni(root + "\\EXE\\dxwrapper.ini", ok))
                    if (l.key == "d3d8to9" || l.key == "anisotropicfiltering" || l.key == "antialiasing")
                        chain += ", " + l.key + " " + l.value;
                r.chainKind = "dxwrapper";
            }
            else if (ILower(dd).find("dgvoodoo") != std::string::npos)
                r.chainKind = "dgvoodoo";
            else
                r.chainKind = "unknown";
            const std::string d3d9 = root + "\\EXE\\d3d9.dll";
            if (Exists(d3d9))
            {
                std::string d9;
                const std::string v9 = FileVersionOf(d3d9, &d9);
                chain += " -> EXE\\d3d9.dll (" + (d9.empty() ? std::string("no description") : d9) + " " + v9 + ")";
                if (ILower(d9).find("reshade") != std::string::npos)
                    chain += " [ReShade: post effects on the finished frame, outside the bench; the captures read before it]";
            }
            if (r.chainKind == "dxwrapper")
                cap("the render chain", 0, chain + ": drawn through a copy of the install's own chain (drawer8.cpp)");
            else
                cap("the render chain", 1, chain + ": drawn through a copy of it (drawer8.cpp), its rewrites not read: " + r.chainKind);
        }
        else
        {
            r.chainKind = "system";
            chain = "no d3d8.dll beside the exe: the system's Direct3D 8 (--chain system)";
            cap("the render chain", 0, chain);
        }
        o << "chain: " << chain << "\n";
    }
    // ---- what runs (runtime.h): each DLL by the route the game loads it on, and why one listed does not load
    const Runtime& rt = ReadRuntime(root);
    {
        int plugins = 0;
        std::vector<std::string> notModelled;
        std::set<std::string> listed;
        o << "plugins: DACOM looks in " << rt.dllPath << " (" << rt.dllPathHow << ")\n";
        for (const DacomLibrary& l : DacomLibraries(root))
            if (l.include)
                o << "plugins: @include " << l.file << (l.exists ? "" : " (missing: the game skips it)") << "\n";
        for (const RunDll& d : rt.plugins)
        {
            const std::string f = ILower(d.name.substr(d.name.find_last_of("\\/") == std::string::npos ? 0 : d.name.find_last_of("\\/") + 1));
            listed.insert(f);
            if (kGameLibraries.count(f) && d.route.rfind("dacom.ini", 0) == 0)
            {
                if (!d.loads) // (one of the game's own libraries: said only when it does not load)
                    r.notLoaded.push_back(d.name + " (" + d.route + ", the game's own): " + d.why), o << "plugin: the game's own " << d.name << " DOES NOT LOAD: " << d.why << "\n";
                continue;
            }
            ++plugins;
            std::string dd;
            const std::string v = d.path.empty() ? "" : FileVersionOf(d.path, &dd);
            auto mod = kModelled.find(f);
            o << "plugin: " << d.name << (d.args.empty() ? "" : " [" + d.args + "]") << " (" << (dd.empty() ? "-" : dd) << (v.empty() ? "" : " " + v) << "; "
              << d.route << ", " << d.when << "): " << (d.loads ? "loads (" + d.why + ")" : "DOES NOT LOAD: " + d.why) << "; "
              << (mod != kModelled.end() ? "modelled: " + mod->second : "not modelled") << "\n";
            if (!d.loads)
            {
                r.notLoaded.push_back(d.name + " (" + d.route + "): " + d.why);
                continue;
            }
            if (mod == kModelled.end())
                notModelled.push_back(d.name);
            r.plugins.push_back(d.name);
            r.running.push_back(d.name + ": " + d.route + ", " + d.when);
        }
        // DLLs with a system DLL's name beside the exe (a wrapper or proxy), each loaded or not and why
        for (const RunDll& d : rt.proxies)
        {
            listed.insert(ILower(d.name));
            o << "beside the exe: " << d.name << ": " << d.why << "\n";
            if (d.loads)
                r.running.push_back(d.name + ": " + d.why);
        }
        for (const RunDll& d : rt.resources)
            listed.insert(ILower(d.name));
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(Wide(root)) / L"EXE", ec))
        {
            const std::string n = ILower(e.path().filename().string());
            if (e.path().extension() == ".dll" && !listed.count(n) && !kGameFiles.count(n) && n != "dxwrapper.dll" && n.rfind("d3d8_", 0) != 0)
                o << "beside the exe, not in [Libraries]: " << e.path().filename().string() << " (another plugin may load it)\n";
        }
        if (!notModelled.empty())
        {
            std::string s;
            for (const std::string& n : notModelled)
                s += (s.empty() ? "" : ", ") + n;
            cap("what the plugins draw or change", 1, std::to_string(notModelled.size()) + " plugins not modelled (" + s +
                                                         "): what they put on screen comes only from a capture's replay");
        }
        o << "plugins: " << plugins << " beyond the game's own libraries\n";
    }
    // ---- the resource DLLs in slot order (ids >> 16), each found or not
    for (const RunDll& d : rt.resources)
    {
        o << "resources: slot " << d.slot << " " << d.name << ": " << (d.loads ? d.path : "MISSING: " + d.why) << "\n";
        if (!d.loads)
            r.notLoaded.push_back(d.name + " (" + d.route + "): " + d.why);
    }
    // ---- FLPatch's run-time patches (EXE\patches.ini): the exe's rows are in the bench's reading of the exe (model.cpp ExeDword)
    if (rt.flpatch)
    {
        o << "patches.ini: FLPatch loads: " << rt.patches.size() << " rows, " << rt.patchExe << " in Freelancer.exe (applied to the bench's reading of the "
          << "exe, as the running game has them), " << rt.patchOther << " in other modules (Common, Content, Server ...: the bench reads none of their values)\n";
        for (const std::string& p : rt.patchProblems)
            o << "patches.ini: " << p << "\n";
        r.running.push_back("FLPatch: " + std::to_string(rt.patches.size()) + " patches.ini rows written into the running game (" + std::to_string(rt.patchExe) +
                            " in Freelancer.exe, applied by the bench too)");
    }
    else if (Exists(root + "\\EXE\\patches.ini"))
        o << "patches.ini: here, but FLPatch does not load: not applied (by the game nor by the bench)\n";
    // ---- the settings the game starts with, and run-time overlays
    o << "settings: " << rt.userDataHow << "; " << rt.perfHow << "\n";
    if (!rt.perfSize.empty())
        r.running.push_back("starts at " + rt.perfSize + " (PerfOptions.ini in " + rt.userData + ")");
    for (const std::string& l : rt.lines)
        o << "in operation: " << l << "\n", r.running.push_back(l);
    // ---- the HUD's positions
    {
        const HudShiftIni hs = ReadHudShift(root);
        o << "positions: " << hs.how << "\n";
        if (hs.loaded)
        {
            std::string hsd, hsPath = root + "\\EXE\\HudShift.dll";
            for (const RunDll& d : rt.plugins) // (the copy the game loads: EXE's on DACOM's path, or DLLS\BIN's on [Initial SP DLLs])
                if (d.loads && ILower(d.name.substr(d.name.find_last_of("\\/") + 1)) == "hudshift.dll")
                {
                    hsPath = d.path;
                    break;
                }
            const std::string hv = FileVersionOf(hsPath, &hsd);
            const std::string sha = Sha1Hex(ReadAll(hsPath));
            o << "positions: " << (hsPath.size() > root.size() && ILower(hsPath).rfind(ILower(root) + "\\", 0) == 0 ? hsPath.substr(root.size() + 1) : hsPath) << " " << (hv.empty() ? "-" : hv) << " SHA-1 " << sha << "; its rules as HudShift.cpp v2.12 reads them\n";
            for (const HudShiftIni::Directive& d : hs.directives)
                o << "positions: [HUDShift] " << d.name << " = " << (d.emptyDx || d.dx == 0 ? std::string(d.name == "horizontal" ? "auto (ratio)" : "0") : std::to_string(d.dx)) << "\n";
        }
        u32 probe = 0;
        cap("the HUD's positions", ExeDword(root, 0x45B95D, probe) ? 0 : 2,
            hs.loaded ? "HudShift.ini over the exe's own (layout.cpp)" : "the exe's own immediates" + std::string(ExeDword(root, 0x45B95D, probe) ? "" : ": NOT readable"));
    }
    // ---- models, camera, states
    {
        Install in;
        if (OpenInstall(root, in))
            cap("the interface's models", 0, std::to_string(in.vmeshes.size()) + " mesh data blocks in DATA\\INTERFACE's .vms libraries (model.cpp)");
        else
            cap("the interface's models", 2, in.error);
        std::array<float, 16> proj{};
        std::string how;
        const bool camOk = InterfaceProjection(root, 1920, 1080, proj, how);
        cap("the interface camera", camOk ? 0 : 2, how + " (at 1920x1080)");
        InstallStates st;
        const bool stOk = ReadInstallStates(root, st);
        cap("the render states", stOk ? 0 : 2, st.how);
    }
    // ---- the fonts
    {
        FontSet fs;
        if (!OpenFonts(root, fs))
            cap("the text", 2, fs.error);
        else
        {
            std::set<std::string> faces, missing;
            for (const FontDef& d : fs.defs)
                faces.insert(d.face);
            for (const std::string& f : faces)
                if (!FaceInstalled(f))
                    missing.insert(f);
            std::string s;
            for (const std::string& f : faces)
                s += (s.empty() ? "" : ", ") + f + (missing.count(f) ? " (MISSING)" : "");
            o << "fonts: " << fs.how << "; faces " << s << "\n";
            cap("the text", missing.empty() ? 0 : 2, missing.empty() ? fs.how : "a face is not installed on this machine: GDI would substitute another (refused)");
            for (const std::string& n : fs.registered)
                RemoveFontResourceExA((root + "\\DATA\\" + n).c_str(), FR_PRIVATE, nullptr);
        }
        RichStyles rs;
        if (!OpenRichStyles(root, rs))
            cap("the rich text", 2, rs.error);
        else
        {
            std::set<std::string> faces;
            for (const RichFontSlot& s : rs.slots)
                if (!s.face.empty())
                    faces.insert(s.face);
            std::string s, miss;
            for (const std::string& f : faces)
            {
                const bool ok = FaceInstalled(f);
                s += (s.empty() ? "" : ", ") + f + (ok ? "" : " (MISSING)");
                if (!ok)
                    miss += (miss.empty() ? "" : ", ") + f;
            }
            o << "rich fonts: " << rs.how << "; faces " << s << "\n";
            cap("the rich text", miss.empty() ? 0 : 1, miss.empty() ? rs.how : rs.how + "; not installed here: " + miss + " (GDI substitutes)");
        }
    }
    // ---- the proof
    {
        std::string key, line;
        r.proven = ProofStatus(root, key, line, &r.keyMade);
        r.key = key, r.proofLine = line;
        o << "proof: " << line << "\n";
    }
    r.lines.push_back(o.str());
    return r;
}

int InstallMain(int argc, char** argv)
{
    if (argc < 3)
        return fprintf(stderr, "usage: flbench install <game folder> [--code-exe <exe>] [--packages <mod package or folder of them>] [--out <file>]\n"), 1;
    const std::string root = argv[2];
    std::string codeExe, out;
    for (int i = 3; i + 1 < argc; ++i)
        if (!strcmp(argv[i], "--code-exe"))
            codeExe = argv[i + 1];
        else if (!strcmp(argv[i], "--out"))
            out = argv[i + 1];
        else if (!strcmp(argv[i], "--packages")) // (besides tools\bench\mod_places.tsv's: e.g. FL Mod Manager's mods folder)
            AddPackagePlace(argv[i + 1]);
    std::ostringstream o;
    o << "install " << root << "\n";
    if (!codeExe.empty())
    {
        std::string why;
        if (!SetCodeExe(root, codeExe, why))
            return fprintf(stderr, "flbench install: --code-exe refused: %s\n", why.c_str()), 1;
        o << "code: " << why << "\n";
    }
    const InstallReport r = ReadInstall(root);
    for (const std::string& l : r.lines)
        o << l;
    o << "what the bench draws natively:\n";
    static const char* kLevel[] = {"native", "PARTLY", "NOT DRAWN"};
    for (const auto& c : r.caps)
        o << "  " << kLevel[c.level] << "  " << c.what << ": " << c.how << "\n";
    if (!r.patches.empty())
    {
        o << "the exe's and rp8's listed edits:\n";
        for (const std::string& p : r.patches)
            o << "  " << p << "\n";
    }
    const int code = r.worst >= 2 ? 3 : r.worst == 1 ? 2 : 0;
    o << "verdict: " << (code == 0 ? "DRAWABLE natively" : code == 2 ? "DRAWABLE in part (above: what not)" : "REFUSED in part (above: what and why)") << "; "
      << (r.proven ? "PROVEN on this machine" : "NOT PROVEN (no proof set)") << "\n";
    fputs(o.str().c_str(), stdout);
    if (!out.empty())
        std::ofstream(Wide(out)) << o.str();
    return code;
}

static int RunHeld(const std::string& line, HANDLE out, HANDLE err);   // (below ProveMain)

int ProveMain(int argc, char** argv)
{
    if (argc < 3)
        return fprintf(stderr, "usage: flbench prove <game folder> [--code-exe <exe>] [--sizes WxH,...] [--walks a,b] [--parallel 1|2] [--keep] [--plan-only]\n"), 1;
    const std::string root = argv[2];
    bool planOnly = false, keep = false;
    std::string codeExe, sizes, walks, parallel;
    for (int i = 3; i < argc; ++i)
        if (!strcmp(argv[i], "--plan-only"))
            planOnly = true;
        else if (!strcmp(argv[i], "--keep"))
            keep = true;
        else if (!strcmp(argv[i], "--sizes") && i + 1 < argc)
            sizes = argv[++i];
        else if (!strcmp(argv[i], "--walks") && i + 1 < argc)
            walks = argv[++i];
        else if (!strcmp(argv[i], "--code-exe") && i + 1 < argc)
            codeExe = argv[++i];
        else if (!strcmp(argv[i], "--parallel") && i + 1 < argc)
            parallel = argv[++i];
    if (!parallel.empty() && parallel != "1" && parallel != "2")
        return fprintf(stderr, "flbench prove: --parallel takes 1 or 2 (games at once)\n"), 1;
    for (char c : sizes)
        if (!isdigit(static_cast<unsigned char>(c)) && c != 'x' && c != ',')
            return fprintf(stderr, "flbench prove: --sizes takes WxH[,WxH...]\n"), 1;
    for (char c : walks)
        if (!islower(static_cast<unsigned char>(c)) && !isdigit(static_cast<unsigned char>(c)) && c != ',')
            return fprintf(stderr, "flbench prove: --walks takes names (prove_game.ps1's -Walks) separated by commas\n"), 1;
    // the game half runs detached from the foreground (nofocus.h lock 1): neither this process nor the games it leads to may
    // take the maintainer's focus; the parent only relays the child's output and exit code
    int relaunched = 0;
    if (!planOnly && nofocus::Relaunch(relaunched))
        return relaunched;
    // the tree test (tests\game\bench_prove_tree.ps1, no game): the same detached start and job, the script a fixed stand-in that
    // starts a tree of waiting processes and writes their ids to <pid file>; the test kills flbench and finds none left
    if (root == "--tree-test")
    {
        if (argc < 4 || strpbrk(argv[3], "\"\r\n"))
            return fprintf(stderr, "usage: flbench prove --tree-test <pid file>\n"), 1;
        fflush(stdout), fflush(stderr);
        return RunHeld("pwsh.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" + FlvibedRoot() +
                           "\\tests\\game\\bench_prove_tree_child.ps1\" -PidFile \"" + argv[3] + "\"",
                       reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stdout))), reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stderr))));
    }
    if (!codeExe.empty())
    {
        std::string why;
        if (!SetCodeExe(root, codeExe, why))
            return fprintf(stderr, "flbench prove: --code-exe refused: %s\n", why.c_str()), 1;
    }
    const InstallReport r = ReadInstall(root);
    if (r.exeSha1.empty())
        return fprintf(stderr, "flbench prove: %s\n", r.lines.empty() ? "not an install" : r.lines[0].c_str()), 3;
    std::string made;
    const std::string key = InstallKey(root, made), dir = ProofDir(key);
    std::ostringstream p;
    p << "proof plan for " << root << " (audit 326_ section 5, unit E4), written by flbench prove\n"
      << "install key " << key << " (SHA-1 of what decides the picture):\n" << made
      << "store: " << dir << "\\  (verdict.txt's first line PROVEN marks a proof set; nothing else does)\n"
      << "status: " << (r.proven ? "PROVEN" : "NOT PROVEN") << "\n\n"
      << "the game half (one throw-away game of this install per size; never the install itself, never on the maintainer's screen):\n"
      << "  1. a copy of the folder as a numbered instance (Install\\instances\\proof_" << key << "), its files hash-listed before and after\n"
      << "  2. the capture DLL tools\\test\\mptest\\flmptest.dll and FLvibed added to the copy's dacom.ini [Libraries]; sound off; the window hidden\n"
      << "     (the silent engine's start, 330_ E0); animation time pinned (the frame dt 0: Shading's clock, 329_ section 4)\n"
      << "  3. sizes 1024x768, 1280x800, 1920x1080, 2560x1080, 3840x2160: one start each (a grab breaks Reset: 326_ 5.2)\n"
      << "  4. scenes: flight, classic HUD, a still sky (tools\\bench\\classic\\classic_ref.ps1's SaveC706 sky, or the install's own first\n"
      << "     launch when its saves differ); docked, a base room with the NeuroNet and one dealer open (engine\\e1_walk.ps1 -CaptureFrom)\n"
      << "  5. per frame: two flat backdrops (000000, 808080), every draw call, the control records with poses, the text and rich text\n"
      << "     logs, the frame read before ReShade (flmptest_classicref.h)\n"
      << "  6. judged per element (classic_check.ps1, text_check.ps1 [-Verb rich], frame_check.ps1): no channel off by more than 2,\n"
      << "     at most 0.05 % of pixels above that, each exception class named (anti-aliased edges, transform precision, text edges)\n"
      << "  7. verdict.txt: PROVEN or NOT PROVEN, then per size and element the counts, the renderer (" << r.chainKind << ") and the card\n"
      << "the non-game half (built): this plan, the key, the store's place, the install's report (`flbench install`)\n";
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(Wide(dir)), ec);
    std::ofstream(Wide(dir + "\\plan.txt")) << p.str();
    fputs(p.str().c_str(), stdout);
    printf("plan written: %s\\plan.txt\n", dir.c_str());
    if (planOnly)
        return 0;
    // the game half: tools\bench\classic\prove_game.ps1, started by this program (the no-games check there, tools\test\nogames.ps1,
    // admits the flbench-prove exception only for a script whose process flbench.exe started; the maintainer, 23 Nov 2026). Its exit
    // code is this one's: 0 every judged picture proven, 4 not all, 7 refused (the no-games mode), 1 a failure
    const std::string script = FlvibedRoot() + "\\tools\\bench\\classic\\prove_game.ps1";
    std::string line = "pwsh.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" + script + "\" -Folder \"" + root +
                       "\" -Key " + key + " -Store \"" + dir + "\"";
    if (!codeExe.empty())
        line += " -CodeExe \"" + codeExe + "\"";
    if (!sizes.empty())
        line += " -Sizes " + sizes;
    if (!walks.empty())
        line += " -Walks " + walks;
    if (!parallel.empty())
        line += " -Parallel " + parallel;
    if (keep)
        line += " -Keep";
    fflush(stdout);
    fflush(stderr);
    // the script writes to this process's stdout / stderr (in the detached child: the parent's pipes)
    HANDLE out = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stdout)));
    HANDLE err = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stderr)));
    for (HANDLE h : {out, err})
        if (h && h != INVALID_HANDLE_VALUE)
            SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    return RunHeld(line, out, err);
}

// The script's whole tree is held by a job of this process that kills it when this process ends (killed or not). Seen 23 Nov 2026
// (tests\game\bench_prove_tree.ps1): the pwsh processes of the tree are born in the job, but a process the packaged pwsh (WindowsApps)
// starts that is not pwsh is in no job at all (ping.exe standing in for the game: IsProcessInJob false, left running when
// flbench was killed), so the job is named and each walk puts its engine in it by name before the engine's first instruction
// (e0_watch.cs HoldInProveJob). The script starts suspended, joins the job, then runs. No job: nothing started.
static int RunHeld(const std::string& line, HANDLE out, HANDLE err)
{
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = nullptr;
    si.hStdOutput = out;
    si.hStdError = err;
    PROCESS_INFORMATION pi = {};
    std::wstring wl = Wide(line);
    const std::wstring wdir = Wide(FlvibedRoot());
    // named, its name in the script's environment (FLBENCH_PROVE_JOB): the walks put each engine they start in it by name
    // (tools\bench\engine\e0_watch.cs HoldInProveJob), because a process the packaged pwsh starts is not born in its job
    wchar_t jobName[64];
    swprintf_s(jobName, L"Local\\FLbenchProveJob_%lu", GetCurrentProcessId());
    HANDLE job = CreateJobObjectW(nullptr, jobName);
    if (job && GetLastError() == ERROR_ALREADY_EXISTS)
        CloseHandle(job), job = nullptr;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li))
    {
        if (job)
            CloseHandle(job);
        return fprintf(stderr, "flbench prove: no job to hold the script's tree (error %lu): nothing started\n", GetLastError()), 1;
    }
    // (CREATE_BREAKAWAY_FROM_JOB: out of the WMI host's job where it allows it, so the job below is the script's own)
    DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_BREAKAWAY_FROM_JOB;
    SetEnvironmentVariableW(L"FLBENCH_PROVE_JOB", jobName);
    BOOL made = CreateProcessW(nullptr, wl.data(), nullptr, nullptr, TRUE, flags, nullptr, wdir.c_str(), &si, &pi);
    if (!made && GetLastError() == ERROR_ACCESS_DENIED)   // (a job that allows no breakaway: the script nests in it)
        made = CreateProcessW(nullptr, wl.data(), nullptr, nullptr, TRUE, flags & ~CREATE_BREAKAWAY_FROM_JOB, nullptr, wdir.c_str(), &si, &pi);
    if (!made)
    {
        CloseHandle(job);
        return fprintf(stderr, "flbench prove: pwsh.exe could not be started (error %lu): nothing started\n", GetLastError()), 1;
    }
    if (!AssignProcessToJobObject(job, pi.hProcess))
    {
        const DWORD e = GetLastError();
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread), CloseHandle(pi.hProcess), CloseHandle(job);
        return fprintf(stderr, "flbench prove: the script could not join its job (error %lu): nothing started\n", e), 1;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(job);   // (kills whatever of the tree is left: a walk or a game the script did not stop)
    return static_cast<int>(code);
}
} // namespace classic
