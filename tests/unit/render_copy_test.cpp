// portrait_gpu's card copy, its allow-list (core\game\render_copy.h), and the wash-out guard's (Use::Scene): the version resource
// read from its bytes (VS_VERSIONINFO built here as the resource compiler lays it out) and Decide over the six renderers' facts
// (grabgpu.ps1's chains: Microsoft's d3d8.dll 10.0.26100 in SysWOW64 and 10.0.18362.356 in a game folder, DxWrapper 1.3.7700.25
// and its stub, dgVoodoo 2.86.2 and 2.54), with dgVoodoo's filter as ReadFilter reads it from dgVoodoo.conf.
#include "game/render_copy.h"

#include "test.h"

#include <windows.h>

#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Bytes = std::vector<uint8_t>;
void Put16(Bytes& b, size_t at, size_t v) { b[at] = static_cast<uint8_t>(v), b[at + 1] = static_cast<uint8_t>(v >> 8); }
void Pad(Bytes& b)
{
    while (b.size() % 4)
        b.push_back(0);
}
// one node: wLength, wValueLength, wType, the key (UTF-16, terminated), padding, the value, then each child DWORD-aligned
Bytes Node(const char* key, const Bytes& value, size_t vlen, uint16_t type, const std::vector<Bytes>& kids = {})
{
    Bytes b(6, 0);
    for (const char* k = key;; ++k)
    {
        b.push_back(static_cast<uint8_t>(*k)), b.push_back(0);
        if (!*k)
            break;
    }
    Pad(b);
    b.insert(b.end(), value.begin(), value.end());
    for (const Bytes& kid : kids)
        Pad(b), b.insert(b.end(), kid.begin(), kid.end());
    Put16(b, 0, b.size()), Put16(b, 2, vlen), Put16(b, 4, type);
    return b;
}
// a String: its UTF-16 text (wide characters as given) with the terminator; wValueLength in characters (or bytes: `bytes`)
Bytes Str(const char* key, const std::u16string& text, bool bytes = false)
{
    Bytes v;
    for (char16_t c : text)
        v.push_back(static_cast<uint8_t>(c)), v.push_back(static_cast<uint8_t>(c >> 8));
    v.push_back(0), v.push_back(0);
    return Node(key, v, bytes ? v.size() : text.size() + 1, 1);
}
using Quad = std::vector<uint16_t>; // (a version's four numbers)
Bytes Fixed(uint16_t a, uint16_t b, uint16_t c, uint16_t d, const Quad& p = {0, 0, 0, 0})
{
    Bytes v(52, 0);
    const uint32_t f[6] = {0xFEEF04BDu, 0x00010000u, static_cast<uint32_t>(a) << 16 | b, static_cast<uint32_t>(c) << 16 | d,
                           static_cast<uint32_t>(p[0]) << 16 | p[1], static_cast<uint32_t>(p[2]) << 16 | p[3]};
    memcpy(v.data(), f, sizeof(f));
    return v;
}
Bytes Version(uint16_t a, uint16_t b, uint16_t c, uint16_t d, const std::vector<Bytes>& strings, const std::vector<Bytes>& more = {},
              const Quad& product = {0, 0, 0, 0})
{
    std::vector<Bytes> tables = {Node("040904B0", {}, 0, 1, strings)};
    tables.insert(tables.end(), more.begin(), more.end());
    const Bytes var = Node("VarFileInfo", {}, 0, 1, {Node("Translation", {0x09, 0x04, 0xB0, 0x04}, 4, 0)});
    return Node("VS_VERSION_INFO", Fixed(a, b, c, d, product), 52, 0, {Node("StringFileInfo", {}, 0, 1, tables), var});
}
rendercopy::Code Read(const Bytes& res, bool systemDir)
{
    rendercopy::Code c;
    c.known = true, c.systemDir = systemDir;
    CHECK(rendercopy::ReadVersion(res.data(), res.size(), c));
    return c;
}
bool Ver(const rendercopy::Code& c, uint16_t a, uint16_t b, uint16_t d3, uint16_t d4)
{
    return c.ver[0] == a && c.ver[1] == b && c.ver[2] == d3 && c.ver[3] == d4;
}
} // namespace

void Test_render_copy()
{
    using rendercopy::Decide;
    using rendercopy::Gate;
    // Microsoft's d3d8.dll: the system's (vanilla, Freelancer 1.1) and one in a game folder (legacy) - any version
    const Bytes ms = Version(10, 0, 18362, 356, {Str("CompanyName", u"Microsoft Corporation"), Str("FileDescription", u"Microsoft Direct3D"),
                                                 Str("OriginalFilename", u"D3D8.dll")});
    rendercopy::Code c = Read(ms, false);
    CHECK(Ver(c, 10, 0, 18362, 356));
    CHECK(strcmp(c.company, "Microsoft Corporation") == 0 && strcmp(c.original, "D3D8.dll") == 0);
    CHECK(Decide(c) == Gate::Microsoft);
    CHECK(Decide(Read(ms, true)) == Gate::System);
    c.known = false; // the module not found: closed whatever its facts
    CHECK(Decide(c) == Gate::Closed);
    // Microsoft's other modules: not the proven one
    CHECK(Decide(Read(Version(10, 0, 26100, 1, {Str("CompanyName", u"Microsoft Corporation"), Str("OriginalFilename", u"d3d9.dll")}), true)) == Gate::Closed);

    // HD Edition's DxWrapper (d3d8to9 in dxwrapper.dll): exactly the versions measured; its stub d3d8.dll is not the device's code
    auto dxw = [](uint16_t c3, uint16_t c4, const char16_t* original) {
        return Version(1, 3, c3, c4, {Str("CompanyName", u"Sadrate Presents"), Str("OriginalFilename", original)});
    };
    CHECK(Decide(Read(dxw(7700, 25, u"dxwrapper.dll"), false)) == Gate::DxWrapper);
    CHECK(Decide(Read(dxw(7700, 25, u"DXWRAPPER.DLL"), false)) == Gate::DxWrapper); // (case as Windows: none)
    const std::vector<uint8_t> dxw08 = Version(1, 9, 8700, 25, {Str("OriginalFilename", u"dxwrapper.dll")}); // (HD Edition 0.8's)
    CHECK(Decide(Read(dxw08, false)) == Gate::DxWrapper && Decide(Read(dxw08, false), rendercopy::Use::Scene) == Gate::DxWrapper);
    CHECK(Decide(Read(Version(1, 9, 8700, 26, {Str("OriginalFilename", u"dxwrapper.dll")}), false)) == Gate::Closed);
    CHECK(Decide(Read(dxw(7700, 24, u"dxwrapper.dll"), false)) == Gate::Closed);
    CHECK(Decide(Read(dxw(7701, 25, u"dxwrapper.dll"), false)) == Gate::Closed);
    CHECK(Decide(Read(Version(1, 4, 7700, 25, {Str("OriginalFilename", u"dxwrapper.dll")}), false)) == Gate::Closed);
    CHECK(Decide(Read(dxw(7700, 25, u"Stub.dll"), false)) == Gate::Closed);
    CHECK(Decide(Read(dxw(7700, 25, u"dxwrapper.dll"), true)) == Gate::Closed); // (a wrapper in the system folder: unproven)

    // dgVoodoo (both 4.8.2.134 by their file version, a d3d8.dll by name): only the company tells it from Microsoft's, only the
    // product version 2.86.2 from 2.54. The exact copy: closed for both; the scene's (the wash-out guard's): open for both
    auto dgvOf = [](const Quad& product) {
        return Version(4, 8, 2, 134,
                       {Str("CompanyName", std::u16string{u'D', char16_t(0xE9), u'g', char16_t(0xE9)}), Str("OriginalFilename", u"D3D8.dll"),
                        Str("ProductName", u"dgVoodoo")},
                       {}, product);
    };
    const Bytes dgv = dgvOf({2, 8, 6, 2}), dgvOld = dgvOf({2, 5, 4, 0});
    using rendercopy::Use;
    c = Read(dgv, false);
    CHECK(strcmp(c.company, "D?g?") == 0 && strcmp(c.product, "dgVoodoo") == 0 && Ver(c, 4, 8, 2, 134));
    CHECK(c.prod[0] == 2 && c.prod[1] == 8 && c.prod[2] == 6 && c.prod[3] == 2);
    // its filter (dgVoodoo.conf's [DirectX] Filtering): not known = closed; app-driven = open (proven within one level); Forced
    // (ReadFilter gives it only for a measured value, below) = open (OWNER_WORDS.md:1780); the exact copy closed in all three
    using rendercopy::Filter;
    CHECK(c.filter == Filter::Unknown && Decide(c, Use::Scene) == Gate::Closed);
    for (Filter f : {Filter::Unknown, Filter::AppDriven, Filter::Forced})
    {
        c.filter = f;
        CHECK(Decide(c) == Gate::Closed && Decide(c, Use::Exact) == Gate::Closed);
    }
    c.filter = Filter::AppDriven;
    CHECK(Decide(c, Use::Scene) == Gate::DgVoodoo); // 2.86.2 + no forced filter = open
    c.filter = Filter::Forced;
    CHECK(Decide(c, Use::Scene) == Gate::DgVoodoo); // 2.86.2 + a measured forced filter = open (his word)
    auto withFilter = [](rendercopy::Code k, Filter f) {
        k.filter = f;
        return k;
    };
    for (Filter f : {Filter::AppDriven, Filter::Forced})
    {
        CHECK(Decide(withFilter(Read(dgvOld, false), f), Use::Scene) == Gate::DgVoodoo); // (2.54)
        CHECK(Decide(withFilter(Read(dgvOld, false), f)) == Gate::Closed && Decide(Read(dgvOld, false), Use::Scene) == Gate::Closed);
        CHECK(Decide(withFilter(Read(dgvOf({2, 8, 7, 0}), false), f), Use::Scene) == Gate::Closed); // (another release: unmeasured)
        CHECK(Decide(withFilter(Read(dgv, true), f)) == Gate::Closed && Decide(withFilter(Read(dgv, true), f), Use::Scene) == Gate::Closed); // (in the system folder)
        CHECK(Decide(withFilter(Read(Version(4, 8, 2, 134, {Str("OriginalFilename", u"D3D8.dll")}, {}, {2, 8, 6, 2}), false), f), Use::Scene) ==
              Gate::Closed); // (no product name)
    }
    // the file: HD Edition's dgVoodoo_new.conf's layout (its [Glide] TMUFiltering, the comment's list, [DirectXExt] after)
    auto filterOf = [](const std::string& text, std::string* said = nullptr) {
        char s[48] = {};
        const Filter f = rendercopy::ReadFilter(text.data(), text.size(), s);
        if (said)
            *said = s;
        return f;
    };
    auto conf = [](const char* value) {
        return std::string(";====\r\n; === Text based config file for dgVoodoo2\r\n\r\nVersion = 0x286\r\n\r\n[Glide]\r\n"
                           "TMUFiltering                        = bilinear\r\n\r\n[DirectX]\r\n\r\n"
                           ";  Filtering: \"appdriven\", \"pointsampled\", \"bilinear\", \"pointmip\", \"linearmip\", \"trilinear\"\r\n"
                           "DisableAndPassThru                  = false\r\n") +
               value + "\r\nKeepFilterIfPointSampled            = false\r\n\r\n[DirectXExt]\r\nDefaultEnumeratedResolutions = all\r\n";
    };
    std::string said;
    CHECK(filterOf(conf("Filtering                           = appdriven"), &said) == Filter::AppDriven && said == "appdriven");
    CHECK(filterOf(conf("Filtering                           = 16"), &said) == Filter::Forced && said == "16");
    // every value the file's own comment documents, each with what the gate makes of it: Forced only where measured (the
    // installer's 2, 4, 8, 16; bilinear, trilinear, pointsampled), every other one Unknown, said "not measured"; the layout's freedom kept
    for (const char* v : {"Filtering = 2", "Filtering = 4", "Filtering = 8", "Filtering=16", "Filtering = trilinear", "Filtering = BILINEAR",
                          "\tFiltering\t=\tbilinear  ", "Filtering = pointsampled"})
        CHECK(filterOf(conf(v)) == Filter::Forced);
    const std::string unmeasured[] = {"pointmip", "linearmip", "PointMip", "1", "3", "5", "6", "7", "9", "10", "11", "12", "13", "14", "15"};
    for (const std::string& v : unmeasured)
        CHECK(filterOf(conf(("Filtering = " + v).c_str()), &said) == Filter::Unknown && said == "Filtering " + v + " not measured");
    for (int level = 1; level <= 16; ++level) // (each level: open if and only if the installer writes it)
        CHECK((filterOf(conf(("Filtering = " + std::to_string(level)).c_str())) == Filter::Forced) == (level == 2 || level == 4 || level == 8 || level == 16));
    CHECK(filterOf("\xEF\xBB\xBF[DirectX]\nFiltering = appdriven") == Filter::AppDriven); // (a UTF-8 mark; LF lines, no last one)
    // any doubt: not known
    for (const char* v : {"Filtering = 0", "Filtering = 17", "Filtering = 016", "Filtering = 4x", "Filtering = \"appdriven\"", "Filtering =",
                          "Filtering = appdriven ; note", "; Filtering = appdriven", "Filter = appdriven", ""})
        CHECK(filterOf(conf(v), &said) == Filter::Unknown && !said.empty() && said.find("not measured") == std::string::npos);
    CHECK(filterOf(conf("Filtering = bicubic"), &said) == Filter::Unknown && said == "Filtering bicubic not known");
    CHECK(filterOf(conf("Filtering = 16\r\nFiltering = appdriven"), &said) == Filter::Unknown && said == "[DirectX] Filtering twice");
    CHECK(filterOf("[DirectXExt]\nFiltering = appdriven\n", &said) == Filter::Unknown && said == "no [DirectX]");
    CHECK(filterOf("[Glide]\nTMUFiltering = appdriven\n[DirectX]\nTMUFiltering = appdriven\n", &said) == Filter::Unknown &&
          said == "no Filtering in [DirectX]");
    CHECK(filterOf("[DirectX]\n[General]\nFiltering = appdriven\n") == Filter::Unknown); // (another section's)
    CHECK(filterOf(std::string("[DirectX]\nFiltering = appdriven\0", 32), &said) == Filter::Unknown && said == "neither of its formats");
    // 2.54's binary file: its filter the last four bytes, as the installer writes them; another size or mark is not it
    auto oldConf = [](unsigned char filter, size_t n = 138, const char* mark = "DEGET\x02") {
        std::string b(n, '\0');
        b.replace(0, 6, mark, 6);
        if (n > 0x86)
            b[0x86] = static_cast<char>(filter);
        return b;
    };
    CHECK(filterOf(oldConf(0), &said) == Filter::AppDriven && said == "appdriven");
    for (int level = 1; level <= 255; ++level)
        CHECK((filterOf(oldConf(static_cast<unsigned char>(level)), &said) == Filter::Forced) == (level == 2 || level == 4 || level == 8 || level == 16));
    CHECK(said == "Filtering 255 not measured");
    for (const std::string& b : {oldConf(0, 137), oldConf(0, 139), oldConf(0, 138, "DEGET\x03"), std::string(138, '\0')})
        CHECK(filterOf(b, &said) == Filter::Unknown && said == "neither of its formats");
    CHECK(filterOf(std::string(256 * 1024 + 1, ' '), &said) == Filter::Unknown && said == "over 256 KB");
    char s48[48];
    CHECK(rendercopy::ReadFilter(nullptr, 0, s48) == Filter::Unknown && strcmp(s48, "not read") == 0);
    CHECK(filterOf(conf(("Filtering = " + std::string(100, 'z')).c_str()), &said) == Filter::Unknown && said.size() < 48 &&
          said.find("not known") != std::string::npos); // (a long value cut, said)
    // the exact copy's devices are the scene's too
    CHECK(Decide(Read(ms, true), Use::Scene) == Gate::System && Decide(Read(dxw(7700, 25, u"dxwrapper.dll"), false), Use::Scene) == Gate::DxWrapper);

    // no version resource, or one without strings: closed
    rendercopy::Code bare;
    bare.known = true;
    CHECK(Decide(bare) == Gate::Closed);
    CHECK(Decide(Read(Version(10, 0, 1, 1, {}), true)) == Gate::Closed);

    // the reader: the first table's value wins; a String whose wValueLength counts bytes still reads to its terminator
    c = Read(Version(1, 0, 0, 0, {Str("CompanyName", u"First", true), Str("OriginalFilename", u"one.dll")},
                     {Node("040704B0", {}, 0, 1, {Str("CompanyName", u"Second"), Str("OriginalFilename", u"two.dll")})}),
             false);
    CHECK(strcmp(c.company, "First") == 0 && strcmp(c.original, "one.dll") == 0);
    // a long value is cut to the field, terminated
    c = Read(Version(1, 0, 0, 0, {Str("CompanyName", std::u16string(200, u'x'))}), false);
    CHECK(strlen(c.company) == sizeof(c.company) - 1);
    // not a version resource, or broken: false (or what fits), never a read past the bytes (every prefix, and lengths over n)
    rendercopy::Code none;
    CHECK(!rendercopy::ReadVersion(nullptr, 0, none));
    Bytes wrong = Node("VS_VERSION_INFX", Fixed(1, 2, 3, 4), 52, 0);
    CHECK(!rendercopy::ReadVersion(wrong.data(), wrong.size(), none) && Ver(none, 0, 0, 0, 0));
    for (size_t n = 0; n < ms.size(); ++n)
    {
        Bytes cut(ms.begin(), ms.begin() + static_cast<std::ptrdiff_t>(n)); // (its own buffer: ASan sees a read past it)
        rendercopy::Code k;
        k.known = true;
        if (rendercopy::ReadVersion(cut.data(), cut.size(), k))
            CHECK(Decide(k) == Gate::Closed || n == ms.size());
    }
    Bytes big = ms;
    Put16(big, 0, 0xFFFF);
    CHECK(!rendercopy::ReadVersion(big.data(), big.size(), none));
    Bytes kid = ms;
    Put16(kid, 92, 0xFFF0); // (StringFileInfo's wLength past the root's end: its strings skipped, the version still read)
    rendercopy::Code k2;
    k2.known = true;
    CHECK(rendercopy::ReadVersion(kid.data(), kid.size(), k2) && Ver(k2, 10, 0, 18362, 356) && !k2.company[0] && Decide(k2) == Gate::Closed);

    // the gate of no device: closed, and the copy refused before any device call
    const char* what = nullptr;
    CHECK(rendercopy::GateOf(nullptr, &what) == Gate::Closed && what && strcmp(what, "no device") == 0);
    // whose code a device is: the module most of its 97 methods lie in, though another patched the first (Windows' compatibility
    // layer does, from the system folder), and it is named; methods in no module: not known
    void* sys = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetTickCount"));
    std::vector<void*> mine(97, reinterpret_cast<void*>(&Test_render_copy)), theirs(97, sys), nowhere(97, nullptr);
    mine[0] = sys;
    void* dev = mine.data();
    const rendercopy::Code own = rendercopy::CodeOf(&dev, &what);
    CHECK(own.known && !own.systemDir && strstr(what, "; methods patched by "));
    dev = theirs.data();
    CHECK(rendercopy::CodeOf(&dev, &what).systemDir && !strstr(what, "patched by"));
    dev = nowhere.data();
    CHECK(!rendercopy::CodeOf(&dev, &what).known && strstr(what, "its module not found") && rendercopy::GateOf(&dev) == Gate::Closed);
    // the most is not enough: below half (35 of 97, the system's the largest) and a tie are no module's code, both gates closed (the
    // copy's and the read-back's systemDir), the split named; one more than half is, the methods in no module not counted
    void* own1 = reinterpret_cast<void*>(&Test_render_copy);
    void* nt = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtClose"));
    auto devOf = [](std::initializer_list<std::pair<void*, int>> parts) {
        std::vector<void*> v;
        for (const std::pair<void*, int>& p : parts)
            v.insert(v.end(), static_cast<size_t>(p.second), p.first);
        return v;
    };
    std::vector<void*> low = devOf({{own1, 31}, {sys, 35}, {nt, 31}}), tie = devOf({{sys, 48}, {own1, 48}, {nullptr, 1}}),
                       over = devOf({{own1, 47}, {sys, 48}, {nullptr, 2}});
    CHECK(low.size() == 97 && tie.size() == 97 && over.size() == 97);
    dev = low.data();
    rendercopy::Code split = rendercopy::CodeOf(&dev, &what);
    CHECK(!split.known && !split.systemDir && rendercopy::GateOf(&dev) == Gate::Closed);
    CHECK(strstr(what, "no module holds more than half of its 97 methods: ") && strstr(what, " 35, ") && strstr(what, " 31, ") && !strstr(what, "patched by"));
    dev = tie.data();
    split = rendercopy::CodeOf(&dev, &what);
    CHECK(!split.known && !split.systemDir && strstr(what, "its 96 methods: ") && strstr(what, " 48, "));
    dev = over.data();
    split = rendercopy::CodeOf(&dev, &what);
    CHECK(split.known && split.systemDir && strstr(what, "patched by"));
    void* tex = nullptr;
    CHECK(rendercopy::CopyRegion(nullptr, 0, 0, 8, 8, tex) == rendercopy::Why::NoDevice && !tex);
    CHECK(strcmp(rendercopy::GateName(Gate::Closed), "closed") == 0);
}
