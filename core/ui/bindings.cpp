// The player's pad layouts: first places, the rules of a bind, the slot files' reader and writer, the three slots (bindings.h).
#include "ui/bindings.h"

#include "log.h"
#include "settings.h"
#include "str.h"
#include "wholefile.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>

namespace bindings
{
// ---------------------------------------------------------------- binds
static bool IsFirst(const Binds& b, Place p) { return ((b.table.first[p.btn] >> static_cast<int>(p.press)) & 1) != 0; }
static void SetFirst(Binds& b, Place p, bool on)
{
    const int bit = 1 << static_cast<int>(p.press);
    u16& first = b.table.first[p.btn];
    first = static_cast<u16>(on ? first | bit : first & ~bit);
}
static void SetAt(Table& t, Place p, Action a)
{
    presets::Binding& b = t.b[p.btn];
    (p.press == Press::Tap ? b.tap : p.press == Press::Hold ? b.hold : b.dbl) = a;
}
static Place PlaceNo(int i) { return {static_cast<glyphs::Id>(i / kPresses), static_cast<Press>(i % kPresses)}; }
constexpr int kPlaces = glyphs::kAllCount * kPresses;

std::vector<Place> Places(const Binds& b, Action a)
{
    std::vector<Place> out;
    if (a == Action::None)
        return out;
    for (int i = 0; i < kPlaces; ++i)
        if (const Place p = PlaceNo(i); At(b.table, p) == a)
            out.insert(IsFirst(b, p) ? out.begin() : out.end(), p);
    return out;
}

bool FirstPlace(const Binds& b, Action a, Place& out)
{
    const std::vector<Place> all = Places(b, a);
    return !all.empty() && (out = all[0], true);
}

Binds MarkFirst(const Table& t)
{
    Binds b;
    b.table = t;
    for (int i = 0; i < kPlaces; ++i)
    {
        const Place p = PlaceNo(i);
        const Action a = At(t, p);
        glyphs::Id btn = glyphs::COUNT;
        int slot = -1;
        if (a != Action::None && presets::Find(t, a, btn, slot) && p == Place{btn, static_cast<Press>(slot)})
            SetFirst(b, p, true);
    }
    return b;
}

void Put(Binds& b, Place p, Action a)
{
    const Action was = At(b.table, p);
    if (was == a)
        return;
    const bool first = IsFirst(b, p);
    SetAt(b.table, p, Action::None), SetFirst(b, p, false);
    Place next;
    if (first && FirstPlace(b, was, next)) // (the old action's next place takes over)
        SetFirst(b, next, true);
    if (a == Action::None)
        return;
    const bool alone = !FirstPlace(b, a, next);
    SetAt(b.table, p, a), SetFirst(b, p, alone);
}

void Swap(Binds& b, Place p, Place q)
{
    const Action ap = At(b.table, p), aq = At(b.table, q);
    const bool fp = IsFirst(b, p), fq = IsFirst(b, q);
    if (ap == aq)
        return;
    SetAt(b.table, p, aq), SetAt(b.table, q, ap);
    SetFirst(b, p, fq), SetFirst(b, q, fp);
}

void MakeFirst(Binds& b, Place p)
{
    const Action a = At(b.table, p);
    if (a == Action::None)
        return;
    for (const Place& other : Places(b, a))
        SetFirst(b, other, other == p);
}

// ---------------------------------------------------------------- the install's key commands
static constexpr const char* kKeyPrefix = "key.";
static std::vector<std::string>& Commands() // (Action::COUNT + its index; the process's, never written down)
{
    static std::vector<std::string> names;
    return names;
}

Action KeyCommand(const std::string& nickname)
{
    const std::string name = str::Lower(nickname);
    if (name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
        return Action::None;
    std::vector<std::string>& all = Commands();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i] == name)
            return static_cast<Action>(static_cast<size_t>(Action::COUNT) + i);
    if (static_cast<size_t>(Action::COUNT) + all.size() > 0xFFFF)
        return Action::None;
    all.push_back(name);
    return static_cast<Action>(static_cast<size_t>(Action::COUNT) + all.size() - 1);
}

std::string Name(Action a)
{
    if (!IsKeyCommand(a))
        return presets::ActionName(a);
    const size_t i = static_cast<size_t>(a) - static_cast<size_t>(Action::COUNT);
    return i < Commands().size() ? kKeyPrefix + Commands()[i] : "?";
}

Action FromName(const std::string& name)
{
    const std::string low = str::Lower(name);
    return low.rfind(kKeyPrefix, 0) == 0 ? KeyCommand(low.substr(strlen(kKeyPrefix))) : presets::ActionFromName(low.c_str());
}

// ---------------------------------------------------------------- the rules
static bool IsStick(glyphs::Id b) { return b == glyphs::LS || b == glyphs::RS; }

// a hand can hold a layer's button and press `b` too: in some table another button than `b` is the layer's, or none is
static bool BesideTheLayer(const Layout& l, glyphs::Id b)
{
    bool any = false;
    for (const Section s : {Flight, FlightAp})
        for (int m = 0; m < glyphs::kAllCount; ++m)
            if (IsModifier(l.binds[s].table, static_cast<glyphs::Id>(m)))
            {
                if (m != b)
                    return true;
                any = true;
            }
    return !any;
}

Refused CanBind(const Layout& l, Section s, Place p, Action a)
{
    if (a == Action::None)
        return Refused::No;
    if (IsAxis(a))
    {
        if (s == Layer)
            return Refused::AxisInLayer;
        const bool lever = a == Action::Throttle && p.btn == glyphs::RT;
        return p.press == Press::Tap && (IsStick(p.btn) || lever) ? Refused::No : Refused::NotAnAxis;
    }
    if (IsStick(p.btn) && !(a == Action::Handback && s == FlightAp && p.press == Press::Tap))
        return Refused::StickMoves;
    if (s == Layer && !BesideTheLayer(l, p.btn))
        return Refused::LayerButton;
    return Refused::No;
}

bool Runs(const Table& t, Place p)
{
    const Action a = At(t, p);
    if (a == Action::None)
        return false;
    if (IsStick(p.btn))
        return p.press == Press::Tap && (IsAxis(a) || a == Action::Handback);
    return !IsAxis(a) || (a == Action::Throttle && p.btn == glyphs::RT && p.press == Press::Tap);
}

int WeaponGroups(const Table& flight)
{
    const auto has = [&flight](Action a)
    {
        glyphs::Id b;
        int slot;
        return presets::Find(flight, a, b, slot);
    };
    return has(Action::FireGroup1) || has(Action::FireGroup2) ? 2 : has(Action::WeaponGroup) ? 1 : 0;
}

bool Reachable(Action a, const Table& live, const Table& layer, bool layerRuns)
{
    if (a == Action::None)
        return false;
    for (int i = 0; i < kPlaces; ++i)
        if (At(live, PlaceNo(i)) == a && Runs(live, PlaceNo(i)))
            return true;
    if (!layerRuns)
        return false;
    for (int i = 0; i < kPlaces; ++i)
    {
        const Place m = PlaceNo(i);
        if (At(live, m) != Action::ActionWheel || m.press == Press::Double)
            continue;
        for (int k = 0; k < kPlaces; ++k)
            if (const Place p = PlaceNo(k); p.btn != m.btn && !IsStick(p.btn) && At(layer, p) == a && Runs(layer, p))
                return true;
    }
    return false;
}

// ---------------------------------------------------------------- the file's words
static constexpr const char* kSectionNames[kSections] = {"Flight", "Layer", "FlightAp"};
static constexpr const char* kPressNames[kPresses] = {"tap", "hold", "double"};
static constexpr const char* kOptions = "Bindings";
static constexpr const char* kToggles = "Toggle";

// the options with a range, the project's own settings' kind (core\settings.h: the numbers, the ranges, the text)
static std::vector<settings::Def> Options(Layout& l)
{
    return {{"capture_time", settings::Float, &l.captureTime, kCaptureMin, kCaptureMax, ""},
            {"hold_time", settings::Float, &l.holdTime, kHoldMin, kHoldMax, ""},
            {"double_time", settings::Float, &l.doubleTime, kDoubleMin, kDoubleMax, ""}};
}

static bool ReadPlace(const std::string& word, Place& out)
{
    const size_t dot = word.find('.');
    if (dot == std::string::npos)
        return false;
    out.btn = glyphs::FromName(word.substr(0, dot).c_str());
    for (int i = 0; i < kPresses; ++i)
        if (_stricmp(word.c_str() + dot + 1, kPressNames[i]) == 0)
            return out.press = static_cast<Press>(i), out.btn != glyphs::COUNT;
    return false;
}

static int PresetOf(const std::string& name)
{
    for (const int p : {static_cast<int>(presets::FREELANCER), static_cast<int>(presets::ACE)})
        if (_stricmp(presets::PresetName(p), name.c_str()) == 0)
            return p;
    return -1;
}

static const Table& BuiltIn(int preset, int section)
{
    return section == Layer ? presets::Layer() : section == FlightAp ? presets::FlightAp() : presets::Flight(preset);
}

// ---------------------------------------------------------------- reading
namespace
{
struct Reader
{
    File& f;

    void Say(Note::Kind kind, int section, Action a, const std::string& text, Refused why = Refused::No) { f.notes.push_back({kind, section, a, why, text}); }
    void Keep(const ini::Section& from, const std::pair<std::string, std::string>& line, int section)
    {
        Say(Note::UnknownLine, section, Action::None, line.first + " = " + line.second);
        for (ini::Section& s : f.kept)
            if (s.type == from.type)
                return s.kv.push_back(line);
        f.kept.push_back({from.type, {line}});
    }

    void Options(const std::vector<ini::Section>& all)
    {
        std::vector<settings::Def> defs = bindings::Options(f.layout);
        std::vector<std::string> seen;
        for (const ini::Section& s : all)
            for (const auto& line : s.kv)
            {
                if (s.type != str::Lower(kOptions))
                    break;
                const settings::Def* d = settings::Find(defs.data(), defs.size(), line.first);
                if (!d && line.first != "version" && line.first != "copied_from")
                {
                    Keep(s, line, -1);
                    continue;
                }
                const std::string text = line.first + " = " + line.second;
                if (std::find(seen.begin(), seen.end(), line.first) != seen.end())
                {
                    Say(Note::Repeated, -1, Action::None, text);
                    continue;
                }
                seen.push_back(line.first);
                if (line.first == "copied_from")
                {
                    const int p = PresetOf(line.second);
                    if (p < 0)
                        Say(Note::BadValue, -1, Action::None, text);
                    else
                        f.layout.copiedFrom = p;
                }
                else if (d && (settings::Check(*d, line.second) != settings::Ok || !settings::Apply(*d, line.second)))
                    Say(Note::BadValue, -1, Action::None, text);
            }
    }

    void Toggles(const std::vector<ini::Section>& all)
    {
        bool seen[static_cast<int>(Action::COUNT)] = {};
        for (const ini::Section& s : all)
            for (const auto& line : s.kv)
            {
                if (s.type != str::Lower(kToggles))
                    break;
                const Action a = presets::ActionFromName(line.first.c_str());
                const std::string text = line.first + " = " + line.second;
                double v = 0;
                if (a == Action::None)
                    Keep(s, line, -1);
                else if (seen[static_cast<int>(a)])
                    Say(Note::Repeated, -1, a, text);
                else if (seen[static_cast<int>(a)] = true; !CanToggle(a) || !settings::Number(line.second, v))
                    Say(Note::BadValue, -1, a, text);
                else
                    f.layout.toggle[static_cast<int>(a)] = v != 0;
            }
    }

    // one section's lines, then the actions it has no line for
    void Table(const std::vector<ini::Section>& all, Section section)
    {
        Binds& binds = f.layout.binds[section];
        std::vector<Action> given;
        const auto has = [&given](Action a) { return std::find(given.begin(), given.end(), a) != given.end(); };
        for (const ini::Section& s : all)
            for (const auto& line : s.kv)
            {
                if (s.type != str::Lower(kSectionNames[section]))
                    break;
                const Action a = FromName(line.first);
                if (a == Action::None)
                {
                    Keep(s, line, section);
                    continue;
                }
                if (has(a))
                {
                    Say(Note::Repeated, section, a, line.first + " = " + line.second);
                    continue;
                }
                given.push_back(a);
                if (_stricmp(line.second.c_str(), "none") == 0)
                    continue;
                for (const std::string& word : ini::Fields(line.second))
                {
                    Place p;
                    if (!ReadPlace(word, p))
                        Say(Note::BadBind, section, a, word);
                    else if (At(binds.table, p) != Action::None)
                        Say(Note::Taken, section, a, word);
                    else if (const Refused why = CanBind(f.layout, section, p, a); why != Refused::No)
                        Say(Note::NotAllowed, section, a, word, why);
                    else
                        Put(binds, p, a); // (the line's first bind that stands is the action's first place)
                }
            }
        const Binds from = MarkFirst(BuiltIn(f.layout.copiedFrom, section));
        for (int i = 1; i < static_cast<int>(Action::COUNT); ++i)
        {
            const Action a = static_cast<Action>(i);
            if (has(a))
                continue;
            Say(Note::NotInFile, section, a, Name(a));
            for (const Place& p : Places(from, a))
                if (At(binds.table, p) == Action::None && CanBind(f.layout, section, p, a) == Refused::No)
                    Put(binds, p, a);
        }
    }
};
} // namespace

File Parse(const std::vector<char>& bytes)
{
    File f;
    const std::vector<ini::Section> all = ini::Parse(bytes);
    const std::string* version = nullptr;
    for (const ini::Section& s : all)
        if (!version && s.type == str::Lower(kOptions))
            version = s.Get("version");
    if (!version)
        return f.status = File::NoVersion, f;
    double v = 0;
    if (!settings::Number(*version, v) || v != kFileVersion)
        return f.status = File::OtherVersion, f.detail = *version, f;
    f.status = File::Ok;
    Reader r{f};
    r.Options(all);
    r.Toggles(all);
    r.Table(all, Flight);
    r.Table(all, FlightAp);
    r.Table(all, Layer); // (last: what the layer's own button is stands in the other two)
    for (const ini::Section& s : all)
    {
        bool known = s.type == str::Lower(kOptions) || s.type == str::Lower(kToggles);
        for (const char* name : kSectionNames)
            known = known || s.type == str::Lower(name);
        if (!known)
            f.kept.push_back(s), r.Say(Note::UnknownLine, -1, Action::None, "[" + s.type + "]");
    }
    return f;
}

// ---------------------------------------------------------------- writing
std::string Write(const Layout& l, const std::vector<ini::Section>& kept)
{
    std::ostringstream o;
    std::vector<bool> written(kept.size(), false);
    const auto keptIn = [&](const char* section)
    {
        for (size_t i = 0; i < kept.size(); ++i)
            if (kept[i].type == str::Lower(section))
            {
                written[i] = true;
                for (const auto& line : kept[i].kv)
                    o << line.first << " = " << line.second << "\r\n";
            }
    };
    o << "; FLvibed pad bindings. Buttons are positions (A is the south button): A B X Y LB RB LT RT LS RS L3 R3 DU DD DL DR VIEW MENU,\r\n"
         "; and a pad's extra ones: RP1 LP1 RP2 LP2 (the paddles, upper right first) M1 .. M6.\r\n"
         "; A bind is BUTTON.press, press is tap, hold or double; the first one on a line is the one the prompts show; none is unbound.\r\n"
         "; key.<nickname> is a command of the game's own key map (keymap.ini).\r\n";
    o << "[" << kOptions << "]\r\nversion = " << kFileVersion << "\r\ncopied_from = " << presets::PresetName(l.copiedFrom) << "\r\n";
    Layout of = l;
    for (const settings::Def& d : Options(of))
        o << d.name << " = " << settings::Value(d) << "\r\n";
    keptIn(kOptions);
    for (int s = 0; s < kSections; ++s)
    {
        o << "\r\n[" << kSectionNames[s] << "]\r\n";
        for (size_t i = 1; i < static_cast<size_t>(Action::COUNT) + Commands().size(); ++i)
        {
            const Action a = static_cast<Action>(i);
            const std::vector<Place> places = Places(l.binds[s], a);
            if (places.empty() && IsKeyCommand(a)) // (the spec's actions all have a line; the install's commands only where bound)
                continue;
            o << Name(a) << " = ";
            for (size_t p = 0; p < places.size(); ++p)
                o << (p ? ", " : "") << glyphs::Name(places[p].btn) << "." << kPressNames[static_cast<int>(places[p].press)];
            o << (places.empty() ? "none\r\n" : "\r\n");
        }
        keptIn(kSectionNames[s]);
    }
    o << "\r\n[" << kToggles << "]\r\n";
    for (int i = 1; i < static_cast<int>(Action::COUNT); ++i)
        if (CanToggle(static_cast<Action>(i)))
            o << Name(static_cast<Action>(i)) << " = " << (l.toggle[i] ? 1 : 0) << "\r\n";
    keptIn(kToggles);
    for (size_t i = 0; i < kept.size(); ++i)
        if (!written[i])
        {
            o << "\r\n[" << kept[i].type << "]\r\n";
            for (const auto& line : kept[i].kv)
                o << line.first << " = " << line.second << "\r\n";
        }
    return o.str();
}

// ---------------------------------------------------------------- the disk
static File Read(const std::wstring& path)
{
    File f;
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        const DWORD e = GetLastError();
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
            return f; // Missing
        return f.status = File::Unreadable, f.detail = "error " + std::to_string(e), f;
    }
    std::ifstream in(path, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!in.is_open() || in.bad())
        return f.status = File::Unreadable, f.detail = "cannot be opened", f;
    return Parse(bytes);
}

File Load(const std::wstring& path)
{
    const File f = Read(path);
    if (f.status == File::Missing)
        return f;
    static const char* const kStatus[] = {"ok", "missing", "unreadable", "no version", "another version"};
    Log("bindings: %s: %s %s, %zu note(s)", str::Narrow(path).c_str(), kStatus[f.status], f.detail.c_str(), f.notes.size());
    static const char* const kKinds[] = {"not known, kept", "no bind", "taken already", "not allowed", "repeated", "bad value", "not in the file", "put aside"};
    static_assert(sizeof kKinds / sizeof kKinds[0] == Note::kKinds, "words for each kind of note");
    for (const Note& n : f.notes)
        Log("bindings:   %s %s '%s': %s", n.section < 0 ? "" : kSectionNames[n.section], n.action == Action::None ? "" : Name(n.action).c_str(), n.text.c_str(), kKinds[n.kind]);
    return f;
}

// `path` moved to the first free <name>.keptN.ini beside it. Moved, not copied: one that cannot be opened goes too, and what
// it holds is on the disk already. Never over a file that is there (no MOVEFILE_REPLACE_EXISTING)
static bool PutAside(const std::wstring& path, std::wstring& to, std::string& why)
{
    for (int n = 1;; ++n)
    {
        to = path.substr(0, path.rfind(L'.')) + L".kept" + std::to_wstring(n) + L".ini";
        if (MoveFileExW(path.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH))
            return true;
        const DWORD e = GetLastError();
        if (GetFileAttributesW(to.c_str()) == INVALID_FILE_ATTRIBUTES) // (else the name is taken: the next)
            return why = str::Narrow(path) + " cannot be read and not put aside (error " + std::to_string(e) + ")", false;
    }
}

bool Save(const std::wstring& path, const Layout& l, const std::vector<ini::Section>& kept, std::string& why, std::string& aside)
{
    aside.clear();
    std::wstring to;
    const File::Status old = Read(path).status; // (as it is now, not as the game's start found it)
    bool ok = old == File::Ok || old == File::Missing || PutAside(path, to, why);
    if (ok && !wholefile::Write(path, Write(l, kept), why))
    {
        ok = false;
        if (!to.empty() && !MoveFileExW(to.c_str(), path.c_str(), 0)) // (back where it was)
            why += "; the old file is " + str::Narrow(to);
    }
    if (!ok)
        return Log("bindings: %s", why.c_str()), false;
    if (!to.empty())
    {
        aside = str::Narrow(to.substr(to.rfind(L'\\') + 1));
        Log("bindings: %s could not be read: kept as %s", str::Narrow(path).c_str(), aside.c_str());
    }
    return true;
}

// ---------------------------------------------------------------- the slots
static File g_slots[kSlots];
static int g_slotsChanged = 0; // moves on with every load and edit (Flying)

std::string FileName(int slot) { return "FLBindings" + std::to_string(slot + 1) + ".ini"; }

void LoadSlots(const std::wstring& exeDir)
{
    for (int i = 0; i < kSlots; ++i)
        g_slots[i] = Load(exeDir + str::Widen(FileName(i)));
    ++g_slotsChanged;
}

const File& InSlot(int slot)
{
    static const File none;
    return slot >= 0 && slot < kSlots ? g_slots[slot] : none;
}

std::string SlotTrouble(int slot)
{
    const File& f = InSlot(slot);
    if (f.status == File::Missing)
        return "";
    if (f.status != File::Ok)
        return FileName(slot) + (f.status == File::OtherVersion ? " is from another FLvibed version." : " cannot be read.") + " Using the Freelancer layout.";
    const auto lost = std::count_if(f.notes.begin(), f.notes.end(), [](const Note& n) { return n.kind != Note::NotInFile && n.kind != Note::SetAside; });
    return lost == 0 ? "" : FileName(slot) + ": " + std::to_string(lost) + (lost == 1 ? " line" : " lines") + " skipped. See FLController.log.";
}

void SetSlot(int slot, const Layout& l)
{
    if (slot < 0 || slot >= kSlots)
        return;
    File& f = g_slots[slot];
    f.status = File::Ok, f.detail.clear(), f.notes.clear();
    f.layout = l;
    ++g_slotsChanged;
}

bool SaveSlot(const std::wstring& exeDir, int slot, std::string& why)
{
    if (InSlot(slot).status != File::Ok)
        return why = "the slot has no layout", false;
    std::string aside;
    File& f = g_slots[slot];
    if (!Save(exeDir + str::Widen(FileName(slot)), f.layout, f.kept, why, aside))
        return false;
    if (!aside.empty())
        f.notes.push_back({Note::SetAside, -1, Action::None, Refused::No, aside});
    return true;
}

Layout Flown(int preset, int weaponGroups, bool swapY, bool holdsAsToggles)
{
    if (const File& f = InSlot(SlotOf(preset)); f.status == File::Ok)
        return f.layout;
    const int base = preset == presets::ACE ? presets::ACE : presets::FREELANCER;
    Layout l;
    static_cast<presets::Feel&>(l) = presets::FeelOf(holdsAsToggles);
    l.copiedFrom = base;
    l.binds[Flight] = MarkFirst(presets::Effective(base, weaponGroups, swapY));
    l.binds[FlightAp] = MarkFirst(presets::EffectiveAp(base, weaponGroups));
    l.binds[Layer] = MarkFirst(presets::Layer());
    return l;
}

const Layout& Flying(int preset, int weaponGroups, bool swapY, bool holdsAsToggles)
{
    static Layout now;
    static int of[5] = {-1, -1, -1, -1, -1};
    const int asked[5] = {preset, weaponGroups, swapY, holdsAsToggles, g_slotsChanged};
    if (memcmp(of, asked, sizeof of))
    {
        memcpy(of, asked, sizeof of);
        now = Flown(preset, weaponGroups, swapY, holdsAsToggles);
    }
    return now;
}
} // namespace bindings
