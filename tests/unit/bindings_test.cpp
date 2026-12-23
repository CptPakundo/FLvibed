// The player's pad layouts (core\ui\bindings.h): the file's grammar and every way it can be wrong, the rules of a bind, what a
// hand can reach, first places, the write over an old file; and the capture of a button (core\ui\bindcapture.h). That the
// shipped layouts fly as ever, through the file too, is `flbench binds`' (tools\bench\binds.cpp).
#include "str.h"
#include "test.h"
#include "ui/bindcapture.h"
#include "ui/bindings.h"

#include <fstream>
#include <iterator>

namespace
{
using namespace bindings;

File Text(const std::string& s) { return Parse(std::vector<char>(s.begin(), s.end())); }
// a whole file with lines of its own under some headings: the shipped layout's lines for those actions go
std::string With(const std::string& flight, const std::string& layer = "", const std::string& ap = "", const std::string& options = "")
{
    return "[Bindings]\nversion = 1\n" + options + "[Flight]\n" + flight + "[Layer]\n" + layer + "[FlightAp]\n" + ap;
}
int Count(const File& f, Note::Kind k)
{
    int n = 0;
    for (const Note& x : f.notes)
        n += x.kind == k;
    return n;
}
const Note* Of(const File& f, Note::Kind k)
{
    for (const Note& x : f.notes)
        if (x.kind == k)
            return &x;
    return nullptr;
}
Action On(const File& f, Section s, glyphs::Id b, Press p) { return At(f.layout.binds[s].table, {b, p}); }
std::string Bytes(const std::wstring& path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void Status()
{
    CHECK(Text("").status == File::NoVersion);
    CHECK(Text("[Flight]\nfire = A.tap\n").status == File::NoVersion);
    CHECK(Text("[Bindings]\nversion = 2\n").status == File::OtherVersion);
    CHECK(Text("[Bindings]\nversion = 1x\n").status == File::OtherVersion);
    CHECK(Text("[Bindings]\nversion = 1\n").status == File::Ok);
    CHECK(Load(str::Widen(g_test.temp) + L"\\no_such.ini").status == File::Missing);
}

void Lines()
{
    // any number of binds on an action, the first one its first; a name in any case; a comment after a value
    File f = Text(With("cm = DL.tap, LB.tap, X.double ; three\nFIRE = rt.TAP\nhail = none\n"));
    CHECK(f.status == File::Ok);
    std::vector<Place> cm = Places(f.layout.binds[Flight], Action::Cm);
    CHECK(cm.size() == 3 && cm[0] == (Place{glyphs::DL, Press::Tap}));
    CHECK(On(f, Flight, glyphs::RT, Press::Tap) == Action::Fire && On(f, Flight, glyphs::X, Press::Double) == Action::Cm);
    // the lines it does not have come from the layout it was copied from, where the place is free: LB's tap is cm's now
    CHECK(On(f, Flight, glyphs::LB, Press::Hold) == Action::ActionWheel && Places(f.layout.binds[Flight], Action::TargetPicker).empty());
    CHECK(Count(f, Note::NotInFile) > 30);
    f = Text(With("fire = A.tap\n", "", "", "copied_from = ACE\n"));
    CHECK(f.layout.copiedFrom == presets::ACE && On(f, Flight, glyphs::LS, Press::Tap) == Action::Steer);

    // one bad bind goes, the rest of its line stands, and each is said
    f = Text(With("fire = RT.tap, RT, QQ.tap, A.long\nmissile = RT.tap, RB.tap\nfire = B.tap\ncruise =\n"));
    CHECK(Count(f, Note::BadBind) == 4 && Count(f, Note::Taken) == 1 && Count(f, Note::Repeated) == 1);
    CHECK(On(f, Flight, glyphs::RT, Press::Tap) == Action::Fire && On(f, Flight, glyphs::RB, Press::Tap) == Action::Missile);
    CHECK(Places(f.layout.binds[Flight], Action::Cruise).empty()); // (a line with nothing on it is no missing line)

    // what another build wrote goes back as it was read
    f = Text(With("new_action = P1.tap\n") + "[Paddles]\np1 = fire\n");
    CHECK(Count(f, Note::UnknownLine) == 2 && f.kept.size() == 2);
    const File again = Text(Write(f.layout, f.kept));
    CHECK(again.kept.size() == 2 && Count(again, Note::NotInFile) == 0 && Write(again.layout, again.kept) == Write(f.layout, f.kept));

    // the options: a value out of its range is its default, and said
    f = Text(With("", "", "", "hold_time = 0.6\ndouble_time = 9\ncapture_time = soon\ncopied_from = SHOULDERS\n") + "[Toggle]\nfire = 1\nturret = 1\n");
    CHECK_NEAR(f.layout.holdTime, 0.6f, 1e-6f);
    CHECK_NEAR(f.layout.doubleTime, presets::kDblSec, 1e-6f);
    CHECK_NEAR(f.layout.captureTime, kCaptureSec, 1e-6f);
    CHECK(Count(f, Note::BadValue) == 4 && f.layout.toggle[static_cast<int>(Action::Fire)] && !f.layout.toggle[static_cast<int>(Action::Turret)]);
}

void Rules()
{
    Layout l = Flown(presets::FREELANCER, 1, false, false);
    const auto can = [&l](Section s, glyphs::Id b, Press p, Action a) { return CanBind(l, s, {b, p}, a); };
    CHECK(can(Flight, glyphs::MENU, Press::Tap, Action::Fire) == Refused::No && can(Layer, glyphs::RT, Press::Double, Action::Pause) == Refused::No);
    CHECK(can(Flight, glyphs::LS, Press::Tap, Action::Fire) == Refused::StickMoves);
    CHECK(can(FlightAp, glyphs::LS, Press::Tap, Action::Handback) == Refused::No && can(Flight, glyphs::LS, Press::Tap, Action::Handback) == Refused::StickMoves);
    CHECK(can(Flight, glyphs::A, Press::Tap, Action::Steer) == Refused::NotAnAxis && can(Flight, glyphs::LS, Press::Hold, Action::Steer) == Refused::NotAnAxis);
    CHECK(can(Flight, glyphs::RT, Press::Tap, Action::Throttle) == Refused::No && can(Flight, glyphs::LT, Press::Tap, Action::Throttle) == Refused::NotAnAxis);
    CHECK(can(Layer, glyphs::RS, Press::Tap, Action::Steer) == Refused::AxisInLayer);
    CHECK(can(Layer, glyphs::LB, Press::Tap, Action::Scan) == Refused::LayerButton);
    // a second button for the layer lifts that for both; the file meets the same rule
    Put(l.binds[Flight], {glyphs::L3, Press::Tap}, Action::ActionWheel);
    CHECK(can(Layer, glyphs::LB, Press::Tap, Action::Scan) == Refused::No && can(Layer, glyphs::L3, Press::Tap, Action::Scan) == Refused::No);
    const File f = Text(With("", "scan = LB.tap, X.tap\n"));
    CHECK(Count(f, Note::NotAllowed) == 1 && Of(f, Note::NotAllowed)->why == Refused::LayerButton && On(f, Layer, glyphs::X, Press::Tap) == Action::Scan);
}

void Firsts()
{
    Binds b = MarkFirst(presets::Flight(presets::ACE));
    Place p;
    CHECK(FirstPlace(b, Action::Cm, p) && p == (Place{glyphs::LB, Press::Tap}));
    MakeFirst(b, {glyphs::DL, Press::Tap});
    CHECK(FirstPlace(b, Action::Cm, p) && p == (Place{glyphs::DL, Press::Tap}));
    Put(b, {glyphs::DL, Press::Tap}, Action::None); // (the next one takes over)
    CHECK(FirstPlace(b, Action::Cm, p) && p == (Place{glyphs::LB, Press::Tap}));
    Put(b, {glyphs::A, Press::Hold}, Action::Cm); // (an earlier button does not push in)
    CHECK(FirstPlace(b, Action::Cm, p) && p == (Place{glyphs::LB, Press::Tap}) && Places(b, Action::Cm).size() == 2);
    Swap(b, {glyphs::LB, Press::Tap}, {glyphs::A, Press::Tap});
    CHECK(At(b.table, {glyphs::A, Press::Tap}) == Action::Cm && At(b.table, {glyphs::LB, Press::Tap}) == Action::Fire);
    CHECK(FirstPlace(b, Action::Cm, p) && p == (Place{glyphs::A, Press::Tap}));
}

void Reach()
{
    const Layout fl = Flown(presets::FREELANCER, 1, false, false), ace = Flown(presets::ACE, 1, false, false);
    const auto reach = [](const Layout& l, Action a, bool layerRuns) { return Reachable(a, l.binds[Flight].table, l.binds[Layer].table, layerRuns); };
    CHECK(reach(fl, Action::Pause, false) && reach(ace, Action::Pause, false));
    // ACE's lever: the afterburner and reverse at full pull, the throttle itself
    for (const Action a : {Action::Afterburner, Action::Reverse, Action::Throttle})
        CHECK(reach(ace, a, false));
    // the weapon groups: FREELANCER's table says what the setting says
    for (int groups = 0; groups <= 2; ++groups)
        CHECK(WeaponGroups(Flown(presets::FREELANCER, groups, false, false).binds[Flight].table) == groups);
    // hail is the layer's alone; ACE has no button for the layer
    CHECK(!reach(fl, Action::Hail, false) && reach(fl, Action::Hail, true) && !reach(ace, Action::Hail, true));
    Layout l = ace;
    Put(l.binds[Flight], {glyphs::MENU, Press::Tap}, Action::None);
    CHECK(!reach(l, Action::Pause, true));
    Put(l.binds[Flight], {glyphs::LT, Press::Hold}, Action::Pause); // (the lever's trigger at full pull)
    CHECK(reach(l, Action::Pause, true));
    Put(l.binds[Flight], {glyphs::LT, Press::Hold}, Action::None);
    Put(l.binds[Flight], {glyphs::Y, Press::Double}, Action::Pause);
    CHECK(reach(l, Action::Pause, true));
    Put(l.binds[Flight], {glyphs::Y, Press::Double}, Action::None);
    Put(l.binds[Flight], {glyphs::A, Press::Double}, Action::Pause); // (beside fire, a held action)
    CHECK(reach(l, Action::Pause, true));
}

void Commands()
{
    const Action a = KeyCommand("USER_RADIO");
    CHECK(IsKeyCommand(a) && KeyCommand("user_radio") == a && Name(a) == "key.user_radio" && FromName("key.USER_RADIO") == a);
    CHECK(KeyCommand("") == Action::None && KeyCommand("two words") == Action::None);
    // as many as an install has (more than a byte's), each its own; the dispatcher sends one as a tap and never latches it
    for (int i = 0; i < 400; ++i)
        CHECK(Name(KeyCommand("MOD_" + std::to_string(i))) == "key.mod_" + std::to_string(i));
    const Action far = KeyCommand("mod_399");
    presets::Table t;
    t.b[glyphs::A].tap = far;
    presets::Dispatcher d;
    bool down[glyphs::kAllCount] = {};
    std::vector<presets::Event> ev;
    down[glyphs::A] = true, d.Update(0.1f, t, down, ev);
    CHECK(!d.Held(far) && !d.Latched(far));
    d.Unlatch(far);
    down[glyphs::A] = false, d.Update(0.1f, t, down, ev);
    CHECK(ev.size() == 1 && ev[0].action == far && ev[0].phase == presets::Phase::Tap);
    const File f = Text(With("key.USER_RADIO = Y.double\n"));
    CHECK(On(f, Flight, glyphs::Y, Press::Double) == a && Write(f.layout, f.kept).find("key.user_radio = Y.double") != std::string::npos);
}

void Disk()
{
    const std::wstring dir = str::Widen(g_test.temp) + L"\\binds \u0416\\"; // (a folder no code page need hold)
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring path = dir + str::Widen(FileName(0));
    std::string why, aside;
    const Layout l = Flown(presets::ACE, 1, false, true);
    CHECK(Save(path, l, {}, why, aside) && Bytes(path) == Write(l, {}) && Load(path).status == File::Ok && Load(path).notes.empty());
    CHECK(Save(path, Flown(presets::FREELANCER, 1, false, false), {}, why, aside) && aside.empty()); // (over the old one)
    const std::string was = Bytes(path);
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY); // (a file that cannot be replaced stays whole, nothing left beside it)
    CHECK(!Save(path, l, {}, why, aside) && !why.empty() && Bytes(path) == was);
    WIN32_FIND_DATAW left;
    CHECK(FindFirstFileW((path + L".*tmp").c_str(), &left) == INVALID_HANDLE_VALUE); // (a draft carries its thread's number)
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);

    // a file that does not read is put aside before the first write over it, never over one put aside before
    const auto put = [&path](const std::string& s) { std::ofstream(path, std::ios::binary | std::ios::trunc) << s; };
    const std::string newer = "[Bindings]\nversion = 2\n", typo = "[Bindings]\nversoin = 1\n[Flight]\nfire = A.tap\n";
    std::string utf16 = "\xFF\xFE";
    for (const char c : std::string("[Bindings]\nversion = 1\n"))
        utf16 += c, utf16 += '\0';
    int n = 0;
    for (const std::string& text : {newer, typo, utf16})
    {
        put(text);
        const std::string name = "FLBindings1.kept" + std::to_string(++n) + ".ini";
        CHECK(Save(path, l, {}, why, aside) && aside == name && Bytes(dir + str::Widen(name)) == text && Bytes(path) == Write(l, {}));
        CHECK(Save(path, l, {}, why, aside) && aside.empty()); // (the file there reads now)
    }
    CHECK(Bytes(dir + L"FLBindings1.kept1.ini") == newer);
    // one held open elsewhere can be neither read nor moved: nothing is written
    put(newer);
    const HANDLE held = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(Load(path).status == File::Unreadable && !Save(path, l, {}, why, aside) && !why.empty() && aside.empty());
    CloseHandle(held);
    CHECK(Bytes(path) == newer);
    // the slot's note
    LoadSlots(dir);
    CHECK(InSlot(0).status == File::OtherVersion && InSlot(1).status == File::Missing && !SaveSlot(dir, 0, why));
    // the player is told of a file that flies something else than it says; not of one that is not there, nor of a whole one
    CHECK(SlotTrouble(0).find("FLBindings1.ini is from another FLvibed version") == 0 && SlotTrouble(1).empty() && SlotTrouble(-1).empty());
    put("no layout at all\n"), LoadSlots(dir);
    CHECK(SlotTrouble(0).find("FLBindings1.ini cannot be read") == 0);
    put("[Bindings]\nversion = 1\ncopied_from = FREELANCER\nno_such_option = 1\n[Flight]\nfire = NOBUTTON.tap\n"), LoadSlots(dir);
    CHECK(InSlot(0).status == File::Ok && SlotTrouble(0).find("FLBindings1.ini: 2 lines skipped") == 0);
    put(Write(l, {})), LoadSlots(dir);
    CHECK(InSlot(0).status == File::Ok && SlotTrouble(0).empty());
    put(newer), LoadSlots(dir);
    SetSlot(0, l);
    CHECK(SaveSlot(dir, 0, why) && Of(InSlot(0), Note::SetAside) && Of(InSlot(0), Note::SetAside)->text == "FLBindings1.kept4.ini");
    // the pad flies the slot and every edit of it, FREELANCER while there is none
    const auto fires = [](int preset) { return Flying(preset, 1, false, false).binds[Flight].table.b[glyphs::A].tap; };
    Layout mine = l;
    Put(mine.binds[Flight], {glyphs::A, Press::Tap}, Action::Mine);
    CHECK(fires(presets::CUSTOM) == Action::Fire && fires(presets::CUSTOM + 1) == Action::Context && fires(presets::ACE) == Action::Fire);
    SetSlot(0, mine);
    CHECK(fires(presets::CUSTOM) == Action::Mine);
    LoadSlots(str::Widen(g_test.temp) + L"\\no_such\\"); // (the slots as they were)
    CHECK(fires(presets::CUSTOM) == Action::Context);
}

void Captured()
{
    using bindcapture::Capture;
    using bindcapture::Kind;
    using bindcapture::State;
    static constexpr float kDt = 1.0f / 60;
    uikit::Input::PadExtra pad;
    pad.connected = true;
    const auto run = [&pad](Capture& c, int frames)
    {
        for (int i = 0; i < frames; ++i)
            c.Update(kDt, pad);
    };
    Capture c;
    c.Start(Kind::Button, 10);
    pad.down[glyphs::A] = true; // the press that opened it
    run(c, 60);
    CHECK(c.Now() == State::Settling && c.Left() == 10);
    pad.down[glyphs::A] = false;
    run(c, 61);
    CHECK(c.Now() == State::Counting && c.Left() < 9.1f);
    pad.lx = 1; // (a stick is no button)
    run(c, 30);
    CHECK(c.Now() == State::Counting);
    pad.lx = 0, pad.down[glyphs::MENU] = true;
    run(c, 1);
    CHECK(c.Now() == State::Held && c.Button() == glyphs::MENU);
    pad.down[glyphs::X] = true; // (a second button changes nothing)
    run(c, 900);
    CHECK(c.Now() == State::Held);
    pad.down[glyphs::MENU] = false;
    run(c, 1);
    CHECK(c.Now() == State::Taken && c.Button() == glyphs::MENU);

    // a trigger: past a half for a tenth of a second
    pad = {}, pad.connected = true;
    c.Start(Kind::Button, 10);
    pad.lt = 0.45f; // (worn: it never comes to rest, and holds nothing up)
    run(c, 60);
    CHECK(c.Now() == State::Counting);
    pad.rt = 0.8f;
    run(c, 4);
    CHECK(c.Now() == State::Counting);
    run(c, 4);
    CHECK(c.Now() == State::Held && c.Button() == glyphs::RT);

    // a stick for an axis; the throttle takes RT too
    pad = {}, pad.connected = true;
    c.Start(Kind::Stick, 10);
    run(c, 1);
    pad.rt = 1, pad.ry = -0.7f;
    run(c, 11);
    CHECK(c.Now() == State::Counting);
    run(c, 4);
    CHECK(c.Now() == State::Held && c.Button() == glyphs::RS);
    pad.ry = -0.4f;
    run(c, 1);
    CHECK(c.Now() == State::Held);
    pad.ry = 0;
    run(c, 1);
    CHECK(c.Now() == State::Taken);
    pad = {}, pad.connected = true;
    c.Start(Kind::Throttle, 10);
    run(c, 1);
    pad.rt = 1;
    run(c, 10);
    CHECK(c.Now() == State::Held && c.Button() == glyphs::RT);

    // it always ends: the count, a button that never comes up, a pad that goes while one is held
    pad = {}, pad.connected = true;
    c.Start(Kind::Button, 5);
    run(c, 310);
    CHECK(c.Now() == State::Ended);
    pad.down[glyphs::DU] = true;
    c.Start(Kind::Button, 5);
    run(c, 310);
    CHECK(c.Now() == State::Ended && c.Button() == glyphs::COUNT);
    pad = {}, pad.connected = true;
    c.Start(Kind::Button, 5);
    run(c, 1);
    pad.down[glyphs::B] = true;
    run(c, 1);
    CHECK(c.Now() == State::Held);
    pad = {};
    run(c, 1);
    CHECK(c.Now() == State::Ended && c.Button() == glyphs::COUNT);
}
} // namespace

void Test_bindings()
{
    Status();
    Lines();
    Rules();
    Firsts();
    Reach();
    Commands();
    Disk();
    Captured();
}
