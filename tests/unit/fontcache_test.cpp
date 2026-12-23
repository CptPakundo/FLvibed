// core\game\fontcache.h (plan_050 row P, the speed agent's fix 2): a face's raster built once and kept. Its answer equals
// render::RasterizeFont's field for field and byte for byte (Arial, as type_scheme_test) from GDI, from memory, and from its
// file on a later start; a file changed or cut short is not used (GDI again, the file written again); with no folder no
// file is written; a face GDI does not hold is refused as RasterizeFont refuses it.
#include "../../core/game/fontcache.h"

#include "test.h"

#include <windows.h>

#include <cstring>
#include <string>

namespace
{
bool Equal(const render::Raster& a, const render::Raster& b)
{
    if (a.metrics != b.metrics || a.ascent != b.ascent || a.lineHeight != b.lineHeight || a.underPos != b.underPos || a.underSize != b.underSize ||
        a.texW != b.texW || a.texH != b.texH || a.glyphs.size() != b.glyphs.size() || a.coverage != b.coverage)
        return false;
    for (size_t i = 0; i < a.glyphs.size(); ++i)
    {
        const render::RasterGlyph &x = a.glyphs[i], &y = b.glyphs[i];
        if (x.c != y.c || x.x != y.x || x.y != y.y || x.g.w != y.g.w || x.g.h != y.g.h || x.g.ox != y.g.ox || x.g.oy != y.g.oy ||
            x.g.advance != y.g.advance || memcmp(&x.g.u0, &y.g.u0, 4 * sizeof(float)))
            return false;
    }
    return true;
}
std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
std::wstring OneFile(const std::wstring& dir) // the folder's one .bin file (empty: none or more)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*.bin").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return std::wstring();
    std::wstring one = dir + L"\\" + fd.cFileName;
    if (FindNextFileW(h, &fd))
        one.clear();
    FindClose(h);
    return one;
}
std::string Read(const std::wstring& path)
{
    std::string s;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") || !f)
        return s;
    char b[4096];
    for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;)
        s.append(b, n);
    fclose(f);
    return s;
}
void Write(const std::wstring& path, const std::string& s)
{
    FILE* f = nullptr;
    if (!_wfopen_s(&f, path.c_str(), L"wb") && f)
        fwrite(s.data(), 1, s.size(), f), fclose(f);
}
} // namespace

void Test_fontcache()
{
    const std::wstring dir = Wide(TempPath("fontcache", "fontcache_test"));
    std::wstring chars;
    for (wchar_t c = 0x20; c < 0x7F; ++c)
        chars += c;
    render::Raster gdi;
    CHECK(render::RasterizeFont(gdi, L"Arial", 24, 700, chars));
    fontcache::Forget();
    const fontcache::Counts c0 = fontcache::Now();
    // the first ask: GDI's raster, its file written
    render::Raster a;
    CHECK(fontcache::Rasterize(a, L"Arial", 24, 700, chars, false, dir) && Equal(a, gdi));
    fontcache::Counts c = fontcache::Now();
    CHECK(c.gdi == c0.gdi + 1 && c.stored == c0.stored + 1 && c.disk == c0.disk);
    const std::wstring file = OneFile(dir);
    CHECK(!file.empty());
    // asked again: from memory
    render::Raster b;
    CHECK(fontcache::Rasterize(b, L"Arial", 24, 700, chars, false, dir) && Equal(b, gdi) && fontcache::Now().memory == c.memory + 1);
    // a later start: from its file, equal
    fontcache::Forget();
    render::Raster d;
    CHECK(fontcache::Rasterize(d, L"Arial", 24, 700, chars, false, dir) && Equal(d, gdi));
    CHECK(fontcache::Now().disk == c.disk + 1 && fontcache::Now().gdi == c.gdi);
    // a file changed (one byte of its coverage) or cut short: not used, GDI's again, the file written again
    const std::string bytes = Read(file);
    CHECK(bytes.size() > 1000);
    if (bytes.size() > 1000)
    {
        std::string bent = bytes;
        bent[bent.size() - 300] ^= 0x5A;
        Write(file, bent);
        fontcache::Forget();
        c = fontcache::Now();
        render::Raster e;
        CHECK(fontcache::Rasterize(e, L"Arial", 24, 700, chars, false, dir) && Equal(e, gdi));
        CHECK(fontcache::Now().refused == c.refused + 1 && fontcache::Now().gdi == c.gdi + 1 && fontcache::Now().stored == c.stored + 1);
        CHECK(Read(file) == bytes); // (written again, whole)
        Write(file, bytes.substr(0, bytes.size() / 2));
        fontcache::Forget();
        c = fontcache::Now();
        render::Raster f;
        CHECK(fontcache::Rasterize(f, L"Arial", 24, 700, chars, false, dir) && Equal(f, gdi) && fontcache::Now().refused == c.refused + 1);
    }
    // another size: its own file
    render::Raster g30, k30;
    CHECK(render::RasterizeFont(g30, L"Arial", 30, 700, chars));
    CHECK(fontcache::Rasterize(k30, L"Arial", 30, 700, chars, false, dir) && Equal(k30, g30) && OneFile(dir).empty());
    // no folder: no file
    fontcache::Forget();
    c = fontcache::Now();
    render::Raster h;
    CHECK(fontcache::Rasterize(h, L"Arial", 24, 700, chars, false, std::wstring()) && Equal(h, gdi));
    CHECK(fontcache::Now().gdi == c.gdi + 1 && fontcache::Now().stored == c.stored);
    // a face GDI does not hold: refused, as RasterizeFont refuses it
    render::Raster none;
    CHECK(!fontcache::Rasterize(none, L"No Such Face FLvibed", 24, 700, chars, false, dir));
    fontcache::Forget();
}
