// FLvibed - one registry type for every module's tunables. A setting is declared ONCE (name, type, where it lives,
// its range, one line of help) and everything else comes from here: parsing with clamping (`set` / `ap set`), printing,
// the ini load / save, the listing for `config` / `ap settings`, and later the settings UI and the generated docs.
// Before 24 Oct 2026 the controller had this table (kOptions) while the autopilot and the subtitles each spelt their key
// list out three to four times (apply, save, describe, docs) - and the autopilot's save had already lost three keys.
// Header-only: at global scope in the logic, in each host's namespace (build.cmd wraps every source).
#pragma once
#include "common.h"
#include "iniwrite.h"
#include "log.h"

namespace settings
{
enum Type : char
{
    Bool = 'b',   // "0" / "1" (any non-zero number = 1)
    Int = 'i',    // integer (truncated from the number given; clamped to [min, max] unless both are 0)
    Float = 'f',  // float (clamped likewise)
    Hex = 'u',    // u32: decimal or 0x hex (object ids)
    String = 's', // std::string (no clamping)
    Vec3 = '3',   // float[3] as "x, y, z"
};

constexpr float kNoMax = 1e30f; // max for a setting with only a lower bound (min alone would read as "unclamped")

struct Def
{
    const char* name; // the ini key and the command name (snake_case)
    Type type;
    void* ptr;        // the live value (a field of the module's settings struct)
    float min, max;   // Int / Float: the range; 0, 0 = unclamped
    const char* help; // one line: what it does, its values, the default's reason (the ini file, the docs, the UI)
};

inline const Def* Find(const Def* defs, size_t n, const std::string& name)
{
    for (size_t i = 0; i < n; ++i)
        if (name == defs[i].name)
            return &defs[i];
    return nullptr;
}

inline float ClampDef(const Def& d, float v) { return (d.min == 0 && d.max == 0) ? v : Clampf(v, d.min, d.max); }

// One finite number, nothing after it but blanks (fails closed: "nan", "inf", "1x" and "" leave the setting as it is).
// Bools also take true / false, on / off, yes / no.
inline bool Number(const std::string& v, double& out)
{
    const char* s = v.c_str();
    char* end = nullptr;
    out = strtod(s, &end);
    if (end == s || !std::isfinite(out))
    {
        const char* t = s;
        while (*t == ' ' || *t == '\t')
            ++t;
        // (the word alone: "true ; note" is not taken, nothing parses as a half-word)
        for (const char* w : {"true", "on", "yes"})
            if (_stricmp(t, w) == 0)
                return out = 1, true;
        for (const char* w : {"false", "off", "no"})
            if (_stricmp(t, w) == 0)
                return out = 0, true;
        return false;
    }
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')
        ++end;
    return *end == 0 || *end == ';'; // (a hand-edited ini line may carry "; a note" after the value)
}

// Applies one value; false when it does not parse (not a finite number; a Vec3 with fewer than three numbers) - the
// setting then keeps its value. An Int truncates ("1.9" -> 1) as the hand-written parsers did (atoi), after the clamp.
inline bool Apply(const Def& d, const std::string& v)
{
    double x = 0;
    switch (d.type)
    {
    case Bool:
        if (!Number(v, x))
            return false;
        *static_cast<bool*>(d.ptr) = x != 0;
        return true;
    case Int:
        if (!Number(v, x))
            return false;
        if (!(d.min == 0 && d.max == 0))
            x = x < d.min ? d.min : (x > d.max ? d.max : x);
        x = x < -2147483647.0 ? -2147483647.0 : (x > 2147483647.0 ? 2147483647.0 : x); // a defined int conversion
        *static_cast<int*>(d.ptr) = static_cast<int>(x);
        return true;
    case Float:
        if (!Number(v, x))
            return false;
        x = x < -3.0e38 ? -3.0e38 : (x > 3.0e38 ? 3.0e38 : x);
        *static_cast<float*>(d.ptr) = ClampDef(d, static_cast<float>(x));
        return true;
    case Hex:
    {
        char* end = nullptr;
        const unsigned long h = strtoul(v.c_str(), &end, 0);
        if (end == v.c_str())
            return false;
        *static_cast<u32*>(d.ptr) = static_cast<u32>(h);
        return true;
    }
    case String: *static_cast<std::string*>(d.ptr) = v; return true;
    case Vec3:
    {
        float* f = static_cast<float*>(d.ptr);
        float t[3];
        if (sscanf_s(v.c_str(), "%f , %f , %f", &t[0], &t[1], &t[2]) != 3 || !std::isfinite(t[0]) || !std::isfinite(t[1]) || !std::isfinite(t[2]))
            return false;
        f[0] = t[0], f[1] = t[1], f[2] = t[2];
        return true;
    }
    }
    return false;
}

// What Apply would make of a value, without changing the setting (the log's check of a hand-edited ini, core\envblock.h
// ConfigLines): Ok, Bad (does not parse: the setting keeps its value) or Clamped (outside the range). `readAs`: the value
// Apply would keep, in Value's form (Bad: none).
enum Verdict : char { Ok, Bad, Clamped };
inline std::string Value(const Def& d);
inline Verdict Check(const Def& d, const std::string& v, std::string* readAs = nullptr)
{
    // Apply into a scratch value of the row's type, never into the live one
    bool b = false;
    int i = 0;
    float f[3] = {};
    u32 h = 0;
    std::string s;
    Def t = d;
    t.ptr = d.type == Bool ? static_cast<void*>(&b) : d.type == Int ? static_cast<void*>(&i) : d.type == Hex ? static_cast<void*>(&h)
          : d.type == String ? static_cast<void*>(&s) : static_cast<void*>(f);
    if (!Apply(t, v))
        return Bad;
    if (readAs)
        *readAs = Value(t);
    double x = 0;
    const bool ranged = (d.type == Int || d.type == Float) && !(d.min == 0 && d.max == 0) && Number(v, x);
    x = x < -3.0e38 ? -3.0e38 : (x > 3.0e38 ? 3.0e38 : x); // (a defined float conversion)
    if (ranged && (static_cast<float>(x) < d.min || static_cast<float>(x) > d.max)) // (as float: "0.1" is not below a min of 0.1f)
        return Clamped;
    return Ok;
}

inline std::string Value(const Def& d)
{
    char buf[96];
    switch (d.type)
    {
    case Bool: return *static_cast<bool*>(d.ptr) ? "1" : "0";
    case Int: return std::to_string(*static_cast<int*>(d.ptr));
    case Float: sprintf_s(buf, "%g", *static_cast<float*>(d.ptr)); return buf;
    case Hex: sprintf_s(buf, "%u", *static_cast<u32*>(d.ptr)); return buf;
    case String: return *static_cast<std::string*>(d.ptr);
    case Vec3:
    {
        const float* f = static_cast<const float*>(d.ptr);
        sprintf_s(buf, "%g, %g, %g", f[0], f[1], f[2]);
        return buf;
    }
    }
    return "";
}

// "name<eq>value" per setting, `sep` between them (the `config` listings: "name value" lines by default).
inline std::string Describe(const Def* defs, size_t n, const char* eq = " ", const char* sep = "\n")
{
    std::string s;
    for (size_t i = 0; i < n; ++i)
    {
        if (i)
            s += sep;
        s += defs[i].name;
        s += eq;
        s += Value(defs[i]);
    }
    return s;
}

// The reference listing: "name = value  ; help" per setting (the docs' settings section is generated from it).
inline std::string Reference(const Def* defs, size_t n)
{
    std::string s;
    for (size_t i = 0; i < n; ++i)
    {
        s += defs[i].name;
        s += " = ";
        s += Value(defs[i]);
        if (defs[i].help && *defs[i].help)
            s += std::string("  ; ") + defs[i].help;
        s += '\n';
    }
    return s;
}

// A failed write is said once for a file until one works again; the values hold in memory. `say`: the caller's log, where the plain one
// is not there (core\flvibed.cpp). False: the old file stands as it was.
template <class Say> bool Commit(iniwrite::Edit& edit, const Say& say)
{
    static std::map<std::string, bool> said;
    std::string why;
    const bool ok = edit.Write(wholefile::kNoWait, why); // (the game's thread)
    if (wholefile::Tell(ok, said[edit.Path()]))
        say("settings: %s; the old file stands, the values hold until the game ends", why.c_str());
    return ok;
}
inline bool Commit(iniwrite::Edit& edit) { return Commit(edit, Log); } // (a module's Log is an object of its own, core\logic\module_log.h)

// One row's value into the edit. A line the row reads as that value already stays as the player wrote it ("on", "1 ; a note"); one out
// of the row's range is written as the value it was held to.
inline void Put(iniwrite::Edit& edit, const char* section, const Def& d, const std::string& value)
{
    std::string now, held, asked;
    if (edit.Get(section, d.name, now) && Check(d, now, &held) == Ok && Check(d, value, &asked) != Bad && held == asked)
        return;
    edit.Set(section, d.name, value);
}

// Changed defaults carried over. Save writes every key of a section, so an ini holds a default the player never
// touched exactly as if they had chosen it, and a later release's new default would never reach them. A section whose
// default changes keeps a revision key (kRevKey, written by Save with the section's current revision); one Carry row
// per changed default says: a file below revision `beforeRev` that holds `oldValue` for `key` held the old default
// (the alternative did not exist yet, so it was no choice against it) - read it as `newValue`. A file at or above the
// revision is never touched; a file without the key is revision 0. (Not settings_reset.h: that moves every setting
// aside.) First row: the subtitles' font, 0.4.6 (issue 82).
struct Carry
{
    int beforeRev;        // files below this revision wrote oldValue as the default
    const char* key;      // the setting
    const char* oldValue; // the old default as the file holds it (Value's form)
    const char* newValue; // read as this
};
constexpr const char* kRevKey = "settings_rev";

// The value to apply for `key` read as `value` from a file at revision `fileRev` (pure: the unit test's part).
inline std::string Carried(const Carry* rows, size_t n, int fileRev, const char* key, const std::string& value)
{
    for (size_t i = 0; i < n; ++i)
        if (fileRev < rows[i].beforeRev && strcmp(key, rows[i].key) == 0 && value == rows[i].oldValue)
            return rows[i].newValue;
    return value;
}

// Reads the keys present in [section] of the ini (absent keys keep their value), through the carried defaults when
// the section has them. A file below the rows' highest revision is brought up to it at once, as ApplyMerges rewrites its
// file: every row's key that holds its old default (whichever rows this reader registers: one that reads a single row
// still rewrites them all) written as its new one, then the revision, also where no row was carried - so the file says
// what it reads as, and a value set by hand later is never carried. A file that cannot be written keeps its revision and
// is still read as carried; one that is not there is not made (the first run writes it whole, with its comments).
inline void Load(const char* section, const std::string& ini, const Def* defs, size_t n, const Carry* carry = nullptr,
                 size_t carryCount = 0)
{
    const int rev = carryCount ? static_cast<int>(GetPrivateProfileIntA(section, kRevKey, 0, ini.c_str())) : 0;
    int top = 0; // the revision the carry rows reach
    for (size_t i = 0; i < carryCount; ++i)
        top = carry[i].beforeRev > top ? carry[i].beforeRev : top;
    if (rev < top && GetFileAttributesA(ini.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        iniwrite::Edit edit(ini);
        std::string now;
        for (size_t i = 0; i < carryCount; ++i)
            if (rev < carry[i].beforeRev && edit.Get(section, carry[i].key, now) && now == carry[i].oldValue)
                edit.Set(section, carry[i].key, carry[i].newValue);
        edit.Set(section, kRevKey, std::to_string(top));
        Commit(edit); // (the old defaults and the revision together, or neither)
    }
    for (size_t i = 0; i < n; ++i)
    {
        char buf[256] = {};
        if (GetPrivateProfileStringA(section, defs[i].name, "", buf, sizeof(buf), ini.c_str()) > 0)
            Apply(defs[i], carryCount ? Carried(carry, carryCount, rev, defs[i].name, buf) : std::string(buf));
    }
}

// Settings merged into one (the clean-logic rule, OW 4 Dec 21:18 "a set amount of parameters and toggles"; the saved
// values, 21:39: "Migrate silently"). A file that lacks `key` but holds any of the retired keys `from` reads the least of
// their values as `key` (a 0 / off the player chose in either stays: where they changed it from the default), and the file
// is rewritten at once: `key` written, the retired keys dropped, with no word to the player (core\envblock.h kRetired
// names them for a file edited by hand later). A retired switch whose 0 and 1 are other values of `key` says so in `as`.
struct Merge
{
    const char* key;        // the setting
    const char* from[2];    // the retired keys it replaced (null: none)
    const char* as[2] = {}; // what a retired 0 / anything else reads as (null: as written)
};

// The value `key` takes: false when the file holds `key` (`has`) or none of the retired keys parses; else the least of
// `old` (the retired keys' values the file holds) as written, or as `as` says (pure: the unit test's part).
inline bool MergedValue(bool has, const std::string* old, size_t n, std::string& out, const char* const* as = nullptr)
{
    bool any = false;
    double least = 0;
    for (size_t i = 0; !has && i < n; ++i)
    {
        double x = 0;
        if (Number(old[i], x) && (!any || x < least))
            least = x, any = true, out = old[i];
    }
    if (any && as && as[least != 0])
        out = as[least != 0];
    return any;
}

// Applies the merges of [section] (after Load) and rewrites the file where one applied: all of them in one write.
inline void ApplyMerges(const char* section, const std::string& ini, const Def* defs, size_t n, const Merge* rows, size_t count)
{
    iniwrite::Edit edit(ini);
    for (size_t r = 0; r < count; ++r)
    {
        const Def* d = Find(defs, n, rows[r].key);
        if (!d)
            continue;
        std::string v, old[2];
        const bool has = edit.Get(section, rows[r].key, v) && !v.empty();
        size_t k = 0;
        for (const char* f : rows[r].from)
            if (f && edit.Get(section, f, v) && !v.empty())
                old[k++] = v;
        if (!MergedValue(has, old, k, v, rows[r].as) || !Apply(*d, v))
            continue;
        edit.Set(section, d->name, Value(*d));
        for (const char* f : rows[r].from)
            if (f)
                edit.Remove(section, f);
    }
    Commit(edit);
}

// Every setting into [section] of the ini (values only; other keys of the section stay), and the section's revision
// (kRevKey) when it has one.
inline void PutAll(iniwrite::Edit& edit, const char* section, const Def* defs, size_t n, int rev = 0)
{
    for (size_t i = 0; i < n; ++i)
        Put(edit, section, defs[i], Value(defs[i]));
    if (rev > 0)
        edit.Set(section, kRevKey, std::to_string(rev));
}
inline bool Save(const char* section, const std::string& ini, const Def* defs, size_t n, int rev = 0)
{
    iniwrite::Edit edit(ini);
    PutAll(edit, section, defs, n, rev);
    return Commit(edit);
}

// Writes [section] with a comment line per setting into an open file (the self-documenting ini of the first run).
inline void WriteCommented(FILE* f, const char* section, const Def* defs, size_t n)
{
    fprintf(f, "[%s]\n", section);
    for (size_t i = 0; i < n; ++i)
        fprintf(f, "; %s\n%s = %s\n\n", defs[i].help ? defs[i].help : "", defs[i].name, Value(defs[i]).c_str());
}
} // namespace settings
