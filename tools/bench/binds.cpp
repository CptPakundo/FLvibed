// `flbench binds`: the pad's layouts held equal, no game and no unit runner. The tables as flown (core\ui\presets.h: both
// presets, the weapon groups, Swap Y, the autopilot's), the button each action is found on, the layout card's lines and every
// event of the dispatcher over fixed presses and fixed random play, as text: the tables line by line, the events as a count
// and a hash a line. Held against tests\unit\fixtures\binds\held.txt, written from the code before the bindings screen's work.
//   flbench binds                 compares; exit 0 equal, 4 a line differs (named), 2 cannot judge
//   flbench binds --write         writes the held file: only for a change of the default layouts that was asked for
//   flbench binds --show <line's name>   the events behind one line, one a row
//   flbench binds --file <0 | 1>         that preset as its slot file would say it
// And the player's layouts (core\ui\bindings.h): each shipped layout flown as before when asked through them, whole after a
// way through its slot file, and their word on what a hand can reach (Runs) the dispatcher's own.
#include "../../core/ui/bindings.cpp" // (and presets.h; presets.cpp is situation.cpp's)
#include "../../core/ui/bindcapture.h"
#include "../../core/ui/lbmod.h"

#include <cstring>
#include <fstream>
#include <map>
#include <sstream>

namespace benchbinds
{
namespace
{
using presets::Action;

const char* PhaseName(presets::Phase p)
{
    switch (p)
    {
    case presets::Phase::Tap: return "tap";
    case presets::Phase::Dbl: return "dbl";
    case presets::Phase::HoldStart: return "start";
    case presets::Phase::HoldEnd: return "end";
    }
    return "?";
}

struct Named
{
    std::string name;
    presets::Table table;
};
// every table the game can fly today, by the settings that make it
std::vector<Named> Tables()
{
    std::vector<Named> out;
    for (const int p : {0, 1, 2, 3}) // (2 is no layout, 3 CUSTOM: both FREELANCER's)
        out.push_back({"flight" + std::to_string(p), presets::Flight(p)});
    out.push_back({"ap", presets::FlightAp()});
    for (const int p : {0, 1})
        for (const int groups : {0, 1, 2})
        {
            for (const int swap : {0, 1})
                out.push_back({"flown" + std::to_string(p) + ".g" + std::to_string(groups) + ".y" + std::to_string(swap), presets::Effective(p, groups, swap != 0)});
            out.push_back({"ap" + std::to_string(p) + ".g" + std::to_string(groups), presets::EffectiveAp(p, groups)});
        }
    return out;
}

// The dispatcher's events as text, counted and hashed (FNV-1a, 64 bits); kept whole only for --show
struct Stream
{
    uint64_t hash = 14695981039346656037ull;
    int count = 0;
    bool keep = false;
    std::string text;
    void Add(const std::string& s)
    {
        for (const char c : s)
            hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
        ++count;
        if (keep)
            text += s;
    }
};
void Frame(presets::Dispatcher& d, const presets::Table& t, const presets::Feel& feel, const bool down[glyphs::kAllCount], float dt, int frame, Stream& out)
{
    std::vector<presets::Event> ev;
    d.Update(dt, t, down, ev, feel);
    for (const presets::Event& e : ev)
        out.Add(std::to_string(frame) + " " + glyphs::Name(e.btn) + " " + presets::ActionName(e.action) + " " + PhaseName(e.phase) + "\n");
}
// One button alone: a tap, a press just short of the hold, a hold, a double, a double too late, a double held
void Pressed(const presets::Table& t, bool toggles, glyphs::Id btn, Stream& out)
{
    struct Press
    {
        int down, up; // frames at 60 a second
    };
    static const Press kPresses[] = {{6, 60}, {23, 60}, {48, 60}, {6, 6}, {6, 60}, {6, 20}, {6, 60}, {6, 6}, {48, 60}};
    presets::Dispatcher d;
    const presets::Feel feel = presets::FeelOf(toggles);
    int frame = 0;
    for (const Press& p : kPresses)
        for (int f = 0; f < p.down + p.up; ++f)
        {
            bool down[glyphs::kAllCount] = {};
            down[btn] = f < p.down;
            Frame(d, t, feel, down, 1.0f / 60, frame++, out);
        }
}
// Every button at once for a minute: presses of any length, frames of any length, now and then a press taken away, a latch
// ended by the game and a change of mode; what is held and for how long is read every frame
void Played(const presets::Table& t, bool toggles, unsigned seed, Stream& out)
{
    unsigned s = seed * 2654435761u + 1;
    const auto next = [&s](unsigned n) { return s = s * 1664525u + 1013904223u, (s >> 8) % n; };
    presets::Dispatcher d;
    const presets::Feel feel = presets::FeelOf(toggles);
    int left[glyphs::kAllCount] = {};
    bool down[glyphs::kAllCount] = {};
    for (int frame = 0; frame < 3600; ++frame)
    {
        for (int b = 0; b < glyphs::kAllCount; ++b)
            if (b != glyphs::LS && b != glyphs::RS && left[b]-- <= 0) // (the sticks are axes: the pad never hands them in)
                down[b] = !down[b], left[b] = static_cast<int>(next(down[b] ? 45 : 70));
        if (next(200) == 0)
            d.Cancel(static_cast<glyphs::Id>(next(glyphs::kAllCount)));
        if (next(150) == 0)
            d.Unlatch(Action::Afterburner);
        if (next(900) == 0)
            d.Reset();
        Frame(d, t, feel, down, 0.004f + 0.001f * static_cast<float>(next(30)), frame, out);
        std::ostringstream o;
        o << frame << " " << d.Status() << " |";
        for (int b = 0; b < glyphs::kAllCount; ++b)
            o << " " << static_cast<int>(d.HeldFor(static_cast<glyphs::Id>(b)) * 1000 + 0.5f);
        for (const Action a : {Action::Fire, Action::FireGroup1, Action::FireGroup2, Action::Missile, Action::Torpedo, Action::Afterburner,
                               Action::Reverse, Action::Rear, Action::Turret, Action::ActionWheel})
            o << (d.Held(a) ? " 1" : " 0") << (d.Latched(a) ? "1" : "0");
        out.Add(o.str() + "\n");
    }
}

std::string Hex(uint64_t v)
{
    char b[24];
    sprintf_s(b, "%016llx", static_cast<unsigned long long>(v));
    return b;
}

// The whole account, a line a fact: its name, a tab, its value. `show`: that line's events only
std::string Account(const std::string& show, std::string* shown)
{
    std::string out;
    const auto line = [&out](const std::string& name, const std::string& value) { out += name + "\t" + value + "\n"; };
    const auto events = [&](const std::string& name, const auto& run)
    {
        Stream s;
        s.keep = !show.empty() && name == show;
        run(s);
        line(name, std::to_string(s.count) + " " + Hex(s.hash));
        if (s.keep && shown)
            *shown = s.text;
    };
    for (const Named& n : Tables())
    {
        for (int b = 0; b < glyphs::kAllCount; ++b)
        {
            const presets::Binding& x = n.table.b[b];
            line(n.name + "." + glyphs::Name(static_cast<glyphs::Id>(b)),
                 std::string(presets::ActionName(x.tap)) + " " + presets::ActionName(x.hold) + " " + presets::ActionName(x.dbl));
        }
        std::string found;
        for (int a = 1; a < static_cast<int>(Action::COUNT); ++a)
        {
            glyphs::Id btn = glyphs::COUNT;
            int slot = -1;
            if (presets::Find(n.table, static_cast<Action>(a), btn, slot)) // (an action on no button is not written: a new one moves no line)
                found += std::string(found.empty() ? "" : " ") + presets::ActionName(static_cast<Action>(a)) + "=" + glyphs::Name(btn) + "." + std::to_string(slot);
        }
        line(n.name + ".find", found);
        std::string words;
        for (const presets::LayoutLine& l : presets::LayoutLines(n.table))
            words += std::string(words.empty() ? "" : " | ") + glyphs::Name(l.btn) + ": " + l.words;
        line(n.name + ".card", words);
        for (const bool toggles : {false, true})
        {
            const std::string at = n.name + (toggles ? ".toggle." : ".held.");
            for (int b = 0; b < glyphs::kAllCount; ++b)
                events(at + "press." + glyphs::Name(static_cast<glyphs::Id>(b)), [&](Stream& s) { Pressed(n.table, toggles, static_cast<glyphs::Id>(b), s); });
            for (unsigned seed = 1; seed <= 4; ++seed)
                events(at + "play." + std::to_string(seed), [&](Stream& s) { Played(n.table, toggles, seed, s); });
        }
    }
    // the layer: each of its actions by its own name (lbmod.h), where it is found, then the table (presets.h Layer)
    int rows = 0;
    const lbmod::ActRow* acts = lbmod::Rows(rows);
    for (int i = 0; i < rows; ++i)
    {
        glyphs::Id b;
        int slot = 0;
        line(std::string("lbmod.") + acts[i].name, presets::Find(presets::Layer(), acts[i].action, b, slot) ? glyphs::Name(b) : "-");
    }
    for (int b = 0; b < glyphs::kAllCount; ++b)
    {
        const presets::Binding& x = presets::Layer().b[b];
        line(std::string("layer.") + glyphs::Name(static_cast<glyphs::Id>(b)),
             std::string(presets::ActionName(x.tap)) + " " + presets::ActionName(x.hold) + " " + presets::ActionName(x.dbl));
    }
    return out;
}

// ---- the player's layouts
bool Same(const presets::Table& a, const presets::Table& b) { return !memcmp(a.b, b.b, sizeof a.b); } // (the buttons; a layout's first places: below)
int g_asked = 0, g_wrong = 0;
void Ask(bool ok, const std::string& what)
{
    ++g_asked;
    if (!ok && ++g_wrong <= 20)
        printf("  layouts: %s\n", what.c_str());
}
// Is `a` run by this press of the button: an event for it, and held down too when it is an action one holds
bool Fires(const presets::Table& t, glyphs::Id btn, bindings::Press press, Action a)
{
    presets::Dispatcher d;
    bool fired = false, heldDown = false;
    const int downs = press == bindings::Press::Double ? 2 : 1, len = press == bindings::Press::Hold ? 48 : 6;
    for (int f = 0; f < downs * (len + 6) + 60; ++f)
    {
        bool down[glyphs::kAllCount] = {};
        down[btn] = f < downs * (len + 6) && f % (len + 6) < len;
        std::vector<presets::Event> ev;
        d.Update(1.0f / 60, t, down, ev);
        for (const presets::Event& e : ev)
            fired = fired || (e.action == a && e.phase != presets::Phase::HoldEnd);
        heldDown = heldDown || d.Held(a);
    }
    return fired && (heldDown || !presets::IsHeldKind(a));
}
void Layouts()
{
    for (const int p : {0, 1, 2, 3})
        for (int settings = 0; settings < 12; ++settings)
        {
            const int groups = settings % 3;
            const bool swap = settings / 3 % 2 != 0, toggles = settings >= 6;
            const std::string at = "preset " + std::to_string(p) + " groups " + std::to_string(groups) + " swap " + std::to_string(swap) + " toggles " + std::to_string(toggles) + ": ";
            const bindings::Layout l = bindings::Flown(p, groups, swap, toggles);
            // what the pad asks today (controller_flight.cpp ReadPadFrame: CUSTOM is FREELANCER there)
            const int preset = p == presets::CUSTOM ? presets::FREELANCER : p;
            Ask(Same(l.binds[bindings::Flight].table, presets::Effective(preset, groups, swap)), at + "the flight table is not the one flown today");
            Ask(Same(l.binds[bindings::FlightAp].table, presets::EffectiveAp(preset, groups)), at + "the autopilot's table is not the one flown today");
            const std::string text = bindings::Write(l, {});
            const bindings::File f = bindings::Parse(std::vector<char>(text.begin(), text.end()));
            Ask(f.status == bindings::File::Ok && f.notes.empty() && f.kept.empty(), at + "its slot file does not read clean");
            Ask(f.layout.holdTime == l.holdTime && f.layout.doubleTime == l.doubleTime && f.layout.captureTime == l.captureTime && f.layout.copiedFrom == l.copiedFrom &&
                    !memcmp(f.layout.toggle, l.toggle, sizeof l.toggle), at + "an option or a toggle changed in its slot file");
            for (int s = 0; s < bindings::kSections; ++s)
            {
                const bindings::Binds &was = l.binds[s], &now = f.layout.binds[s];
                Ask(Same(was.table, now.table) && !memcmp(was.table.first, now.table.first, sizeof was.table.first), at + "section " + std::to_string(s) + " changed in its slot file");
                for (int a = 1; a < static_cast<int>(Action::COUNT); ++a)
                {
                    glyphs::Id btn = glyphs::COUNT;
                    int slot = -1;
                    bindings::Place first;
                    const bool found = presets::Find(was.table, static_cast<Action>(a), btn, slot);
                    Ask(bindings::FirstPlace(now, static_cast<Action>(a), first) == found && (!found || first == bindings::Place{btn, static_cast<bindings::Press>(slot)}),
                        at + "section " + std::to_string(s) + ": " + presets::ActionName(static_cast<Action>(a)) + " is found on another button");
                }
                Stream a, b;
                Played(was.table, toggles, 5, a), Played(now.table, toggles, 5, b);
                Ask(a.hash == b.hash && a.count == b.count, at + "section " + std::to_string(s) + " plays otherwise after its slot file");
            }
        }
    // Runs: every make of button, a held action, a one-shot or nothing in each of its places, pressed for each
    for (const Action tap : {Action::None, Action::Fire, Action::Cm})
        for (const Action hold : {Action::None, Action::Torpedo, Action::Hub})
            for (const Action dbl : {Action::None, Action::Reverse, Action::Mine})
            {
                presets::Table t;
                t.b[glyphs::A] = {tap, hold, dbl};
                for (int k = 0; k < bindings::kPresses; ++k)
                {
                    const bindings::Place p{glyphs::A, static_cast<bindings::Press>(k)};
                    const Action a = bindings::At(t, p);
                    if (a != Action::None)
                        Ask(bindings::Runs(t, p) == Fires(t, p.btn, p.press, a), std::string("Runs and the dispatcher disagree on tap ") + presets::ActionName(tap) + ", hold " +
                                                                                           presets::ActionName(hold) + ", double " + presets::ActionName(dbl) + ", press " + std::to_string(k));
                }
            }
}

// A slot file that is wrong, the rules of a bind, what a hand can reach, the write over an old file, the capture: each once,
// as the unit cases have them in full (tests\unit\bindings_test.cpp)
void Refusals()
{
    using namespace bindings;
    const auto read = [](const std::string& s) { return Parse(std::vector<char>(s.begin(), s.end())); };
    const std::string head = "[Bindings]\nversion = 1\n";
    Ask(read("").status == File::NoVersion && read("[Flight]\nfire = A.tap\n").status == File::NoVersion, "a file with no version is taken");
    Ask(read("[Bindings]\nversion = 2\n").status == File::OtherVersion, "a file of another version is taken");
    const File f = read(head + "hold_time = 9\ncopied_from = ACE\nnew_option = 1\n[Flight]\nfire = RT.tap, QQ.tap, LS.tap\nmissile = RT.tap, RB.tap\nfire = B.tap\n"
                               "cm = DL.tap, LB.tap\nnew_action = P1.tap\nkey.USER_RADIO = Y.double\n[Toggle]\nfire = 1\nturret = 1\n[Paddles]\np1 = fire\n");
    int kinds[Note::kKinds] = {};
    for (const Note& n : f.notes)
        ++kinds[n.kind];
    Ask(f.status == File::Ok && kinds[Note::UnknownLine] == 3 && kinds[Note::BadBind] == 1 && kinds[Note::Taken] == 1 && kinds[Note::NotAllowed] == 1 &&
            kinds[Note::Repeated] == 1 && kinds[Note::BadValue] == 2 && kinds[Note::NotInFile] > 0, "a file with one of each fault is not told so, fault by fault");
    const presets::Table& t = f.layout.binds[Flight].table;
    Place first;
    Ask(t.b[glyphs::RT].tap == Action::Fire && t.b[glyphs::RB].tap == Action::Missile && t.b[glyphs::LS].tap == Action::Steer && f.layout.holdTime == presets::kHoldSec &&
            f.layout.toggle[static_cast<int>(Action::Fire)], "the good lines beside the faults, or ACE's for the missing ones, do not stand");
    Ask(FirstPlace(f.layout.binds[Flight], Action::Cm, first) && first == Place{glyphs::DL, Press::Tap}, "the first bind of a line is not the action's first place");
    const std::string again = Write(f.layout, f.kept);
    const File g = read(again);
    Ask(f.kept.size() == 3 && Write(g.layout, g.kept) == again && again.find("new_action = P1.tap") != std::string::npos && again.find("p1 = fire") != std::string::npos &&
            again.find("key.user_radio = Y.double") != std::string::npos && At(g.layout.binds[Flight].table, {glyphs::Y, Press::Double}) == FromName("key.user_radio"),
        "what another build wrote, or a key command, is lost on the way back");

    // more key commands than a byte numbers, each its own; the dispatcher sends one as a tap and never latches it
    for (int i = 0; i < 400; ++i)
        KeyCommand("bench_" + std::to_string(i));
    const Action far = KeyCommand("BENCH_399");
    presets::Table keys;
    keys.b[glyphs::A].tap = far;
    presets::Dispatcher d;
    d.Unlatch(far);
    Ask(Name(far) == "key.bench_399" && Name(KeyCommand("bench_0")) == "key.bench_0" && Fires(keys, glyphs::A, Press::Tap, far) && !d.Held(far) && !d.Latched(far),
        "a key command past the 255th is another, or the dispatcher does not send it as a tap");

    // the disk (a folder of this run's own, its name in no code page): a missing file, a write over an old one, one that
    // cannot be replaced, and each kind of file that does not read put aside before the first write over it
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::wstring dir = temp + std::wstring(L"flbench_binds_\u0416_") + std::to_wstring(GetCurrentProcessId()) + L"\\", path = dir + L"FLBindings1.ini";
    Ask(CreateDirectoryW(dir.c_str(), nullptr) != 0, "no folder for the disk's checks");
    const auto bytes = [](const std::wstring& p)
    {
        std::ifstream in(p, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    std::string why, aside;
    const Layout fl = Flown(presets::FREELANCER, 1, false, false), ace = Flown(presets::ACE, 1, false, true);
    const auto isOnDisk = [&path](const Layout& l)
    {
        const File d = Load(path);
        return d.status == File::Ok && d.notes.empty() && Write(d.layout, d.kept) == Write(l, {});
    };
    Ask(Load(path).status == File::Missing, "a file that is not there is not missing");
    Ask(Save(path, fl, {}, why, aside) && isOnDisk(fl) && Save(path, ace, {}, why, aside) && isOnDisk(ace) && aside.empty(), "a layout is not on the disk as it was saved");
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY);
    Ask(!Save(path, fl, {}, why, aside) && !why.empty() && isOnDisk(ace), "a save that failed touched the old file"); // (its own left behind: the folder's end, below)
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    const std::string newer = "[Bindings]\nversion = 2\n";
    std::string utf16 = "\xFF\xFE";
    for (const char ch : head)
        utf16 += ch, utf16 += '\0';
    int n = 0;
    for (const std::string& text : {newer, std::string("[Bindings]\nversoin = 1\n"), utf16})
    {
        std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
        const std::string name = "FLBindings1.kept" + std::to_string(++n) + ".ini";
        Ask(Save(path, fl, {}, why, aside) && aside == name && bytes(dir + str::Widen(name)) == text && isOnDisk(fl), "a file that does not read is not put aside as " + name);
    }
    Ask(bytes(dir + L"FLBindings1.kept1.ini") == newer && Save(path, fl, {}, why, aside) && aside.empty(), "a file put aside was written over, or a good one put aside");
    std::ofstream(path, std::ios::binary | std::ios::trunc) << newer;
    const HANDLE open = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    const bool refused = Load(path).status == File::Unreadable && !Save(path, fl, {}, why, aside) && !why.empty();
    CloseHandle(open);
    Ask(refused && bytes(path) == newer, "a file held open elsewhere is written over");
    LoadSlots(dir);
    const bool unread = InSlot(0).status == File::OtherVersion && InSlot(1).status == File::Missing && !SaveSlot(dir, 0, why);
    SetSlot(0, fl);
    Ask(unread && SaveSlot(dir, 0, why) && InSlot(0).notes.size() == 1 && InSlot(0).notes[0].kind == Note::SetAside && InSlot(0).notes[0].text == "FLBindings1.kept4.ini",
        "the slot does not say where its old file went");
    const auto flies = [](int preset) { return Flying(preset, 1, false, false).binds[Flight].table; };
    SetSlot(0, ace);
    const bool slotFlown = Same(flies(presets::CUSTOM), ace.binds[Flight].table) && Same(flies(presets::CUSTOM + 1), fl.binds[Flight].table);
    SetSlot(0, fl);
    Ask(slotFlown && Same(flies(presets::CUSTOM), fl.binds[Flight].table), "a slot, or an edit of it, is not what the pad flies");
    for (const wchar_t* name : {L"FLBindings1.ini", L"FLBindings1.kept1.ini", L"FLBindings1.kept2.ini", L"FLBindings1.kept3.ini", L"FLBindings1.kept4.ini"})
        DeleteFileW((dir + name).c_str());
    Ask(RemoveDirectoryW(dir.c_str()) != 0, "a save left a file of its own");

    // the rules, and what a hand reaches
    const auto can = [](const Layout& l, Section s, glyphs::Id b, Press p, Action a) { return CanBind(l, s, {b, p}, a); };
    Ask(can(fl, Flight, glyphs::MENU, Press::Tap, Action::Fire) == Refused::No && can(fl, Flight, glyphs::LS, Press::Tap, Action::Fire) == Refused::StickMoves &&
            can(fl, FlightAp, glyphs::LS, Press::Tap, Action::Handback) == Refused::No && can(fl, Flight, glyphs::A, Press::Tap, Action::Steer) == Refused::NotAnAxis &&
            can(fl, Flight, glyphs::RT, Press::Tap, Action::Throttle) == Refused::No && can(fl, Layer, glyphs::RS, Press::Tap, Action::Steer) == Refused::AxisInLayer &&
            can(fl, Layer, glyphs::LB, Press::Tap, Action::Scan) == Refused::LayerButton, "a rule of a bind answers otherwise");
    Layout two = fl;
    Put(two.binds[Flight], {glyphs::L3, Press::Tap}, Action::ActionWheel);
    Ask(can(two, Layer, glyphs::LB, Press::Tap, Action::Scan) == Refused::No, "LB stays refused in the layer with a second button for it");
    const auto reach = [](const Layout& l, Action a, bool layerRuns) { return Reachable(a, l.binds[Flight].table, l.binds[Layer].table, layerRuns); };
    Ask(reach(ace, Action::Afterburner, false) && reach(ace, Action::Reverse, false) && reach(ace, Action::Throttle, false), "ACE's lever reads as out of reach");
    Ask(!reach(fl, Action::Hail, false) && reach(fl, Action::Hail, true) && !reach(ace, Action::Hail, true), "the layer's hail is reached otherwise");
    Layout noPause = ace;
    Put(noPause.binds[Flight], {glyphs::MENU, Press::Tap}, Action::None);
    Ask(reach(ace, Action::Pause, true) && !reach(noPause, Action::Pause, true), "pause with no button reads as reached");

    // the capture: the press that opened it is let go, a worn trigger and a stick are no button, MENU is taken on its release;
    // no pad, the count and a button that never comes up each end it
    using bindcapture::Capture;
    using bindcapture::State;
    uikit::Input::PadExtra pad;
    pad.connected = true, pad.lt = 0.45f;
    const auto run = [&pad](Capture& c, int frames)
    {
        for (int i = 0; i < frames; ++i)
            c.Update(1.0f / 60, pad);
        return c.Now();
    };
    Capture c;
    c.Start(bindcapture::Kind::Button, 5);
    pad.down[glyphs::A] = true;
    bool ok = run(c, 60) == State::Settling;
    pad.down[glyphs::A] = false, ok = ok && run(c, 30) == State::Counting;
    pad.lx = 1, ok = ok && run(c, 30) == State::Counting;
    pad.down[glyphs::MENU] = true, ok = ok && run(c, 600) == State::Held;
    pad.down[glyphs::MENU] = false, ok = ok && run(c, 1) == State::Taken && c.Button() == glyphs::MENU;
    Ask(ok, "a button is not captured as it should be");
    pad.lx = 0;
    c.Start(bindcapture::Kind::Throttle, 5);
    ok = run(c, 1) == State::Counting;
    pad.rt = 1, ok = ok && run(c, 4) == State::Counting && run(c, 6) == State::Held && c.Button() == glyphs::RT;
    pad.connected = false, ok = ok && run(c, 1) == State::Ended && c.Button() == glyphs::COUNT;
    Ask(ok, "RT is not captured for the throttle, or a lost pad does not end it");
    pad = {}, pad.connected = true;
    c.Start(bindcapture::Kind::Stick, 5);
    ok = run(c, 1) == State::Counting;
    pad.ry = -0.7f, ok = ok && run(c, 10) == State::Counting && run(c, 5) == State::Held;
    pad.ry = 0, ok = ok && run(c, 1) == State::Taken && c.Button() == glyphs::RS;
    c.Start(bindcapture::Kind::Button, 5);
    ok = ok && run(c, 280) == State::Counting && run(c, 30) == State::Ended;
    pad.down[glyphs::DU] = true;
    c.Start(bindcapture::Kind::Button, 5);
    Ask(ok && run(c, 280) == State::Settling && run(c, 30) == State::Ended, "a stick is not captured, or the capture does not end by itself");
}

std::map<std::string, std::string> Lines(const std::string& text)
{
    std::map<std::string, std::string> out;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);)
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty() || l[0] == '#')
            continue;
        const size_t tab = l.find('\t');
        out[l.substr(0, tab)] = tab == std::string::npos ? "" : l.substr(tab + 1);
    }
    return out;
}
} // namespace

// `root`: the FLvibed folder, with its trailing backslash
int Main(int argc, char** argv, const std::string& root)
{
    const std::string file = root + "tests\\unit\\fixtures\\binds\\held.txt";
    std::string show;
    bool write = false;
    for (int i = 2; i < argc; ++i)
    {
        if (!strcmp(argv[i], "--write"))
            write = true;
        else if (!strcmp(argv[i], "--show") && i + 1 < argc)
            show = argv[++i];
        else if (!strcmp(argv[i], "--file") && i + 1 < argc)
            return printf("%s", bindings::Write(bindings::Flown(atoi(argv[i + 1]), 1, false, false), {}).c_str()), 0;
        else
            return fprintf(stderr, "flbench binds [--write | --show <a line's name> | --file <0 | 1>], not '%s'\n", argv[i]), 2;
    }
    std::string shown;
    const std::string now = Account(show, &shown);
    if (!show.empty())
        return shown.empty() ? (fprintf(stderr, "flbench binds: no events named %s\n", show.c_str()), 2) : (printf("%s", shown.c_str()), 0);
    if (write)
    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << "# The pad's layouts as flown, and the dispatcher's events over them (flbench binds, tools\\bench\\binds.cpp): the\n"
               "# tables, the button an action is found on, the layout card's lines; events as their count and hash.\n"
            << now;
        if (!out.flush())
            return fprintf(stderr, "flbench binds: cannot write %s\n", file.c_str()), 2;
        printf("flbench binds: %s written, %zu lines\n", file.c_str(), Lines(now).size());
        return 0;
    }
    std::ifstream in(file, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    const std::map<std::string, std::string> held = Lines(text.str()), made = Lines(now);
    if (!in || held.empty())
        return fprintf(stderr, "flbench binds: cannot read %s\n", file.c_str()), 2;
    int differ = 0;
    for (const auto& h : held)
    {
        const auto m = made.find(h.first);
        if (m != made.end() && m->second == h.second)
            continue;
        if (++differ <= 20)
            printf("  %s\n    held %s\n    now  %s\n", h.first.c_str(), h.second.c_str(), m == made.end() ? "(no such line)" : m->second.c_str());
    }
    for (const auto& m : made)
        if (!held.count(m.first) && ++differ <= 20)
            printf("  %s\n    held (no such line)\n    now  %s\n", m.first.c_str(), m.second.c_str());
    Layouts();
    Refusals();
    printf("flbench binds: %zu lines held, %d differ; the player's layouts: %d checks, %d wrong\n", held.size(), differ, g_asked, g_wrong);
    return differ || g_wrong ? 4 : 0;
}
} // namespace benchbinds
