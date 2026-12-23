// The story's tutorial boxes: what is true now, read from the game and its modules (tutorial_screen.h).
#include "tutorial_screen.h"

#include "missionbox_screen.h"
#include "nnhelp_screen.h"
#include "unbroken.h"
#include "clock.h"
#include "flexe.h"
#include "game/fl.h"
#include "game/gamekeys.h"
#include "game/ini.h"
#include "game/room.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"
#include "ui/keycap_name.h"
#include "ui/lbmod.h"
#include "ui/ui.h"
#include "ui/uikit.h"
#include "ui/views.h"
#include "ui/winplates.h"

#include <windows.h>

#include <algorithm>
#include <map>
#include <sstream>

namespace tutorialscreen
{
namespace
{
constexpr DWORD kAskMs = 100, kKeysMs = 500; // how often what the player changes is asked again: what is true, the key map

// The table, out of this DLL (a development build's logic is a DLL of its own: the host's has it)
const tutorial::Book& TheBook()
{
    static const tutorial::Book book = [] {
        HMODULE m = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&kAskMs), &m);
        for (const HMODULE at : {m, GetModuleHandleW(L"FLvibed.dll")})
            if (const HRSRC r = at ? FindResourceW(at, L"TUTORIAL", MAKEINTRESOURCEW(10) /*RT_RCDATA*/) : nullptr)
                if (const HGLOBAL g = LoadResource(at, r))
                {
                    tutorial::Book b = tutorial::Parse(std::string(static_cast<const char*>(LockResource(g)), SizeofResource(at, r)));
                    if (!b.error.empty())
                        Log("tutorial: the words are refused, %s: the game's own stand", b.error.c_str());
                    return b;
                }
        Log("tutorial: no words in this DLL: the game's own stand");
        tutorial::Book none;
        none.error = "not in this DLL";
        return none;
    }();
    return book;
}

// ---- what is bound
// The command a key has by the install's key map, the first that names it: the one its texts mean (the player's own map is another file)
std::string CommandOfKey(int vk, unsigned mods)
{
    static const std::map<std::pair<int, unsigned>, std::string> of = [] {
        std::map<std::pair<int, unsigned>, std::string> all;
        for (const ini::Section& s : ini::Read(ini::DataPath("INTERFACE\\keymap.ini")))
        {
            const std::string *const name = s.Get("nickname"), *const key = s.Get("key");
            int code = 0;
            unsigned held = 0;
            if (s.type == "keycmd" && name && key && keycapname::KeyOfValue(*key, code, held))
                all.emplace(std::pair{code, held}, *name);
        }
        return all;
    }();
    const auto it = of.find({vk, mods});
    return it == of.end() ? std::string() : it->second;
}
bool Docked()
{
    u32 base = 0;
    return exe::DockedBaseId.ok() && safemem::Read(exe::DockedBaseId.get(), &base, 4) && base;
}
bool KeyWay(const std::string& name, tutorial::Press& out)
{
    const char* const command = name.rfind("USER_", 0) == 0 ? name.c_str() : presets::CommandOf(presets::ActionFromName(name.c_str()));
    const int cmd = command ? fl::CmdFromName(command) : -1;
    return cmd >= 0 && !(out.key = gamekeys::Of(cmd)).empty();
}

// ---- where things are on the game's own HUD: a control of each part's (hudspot.h kParts), the first there is
hudspot::Spot ClassicSpot(const std::string& part)
{
    const hudspot::Part* const of = hudspot::PartOf(part.c_str());
    if (!of)
        return {};
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    for (const bool shown : {true, false}) // (one that shows before one that does not now)
        for (const char* const name : of->controls)
        {
            const u32 ctl = !name ? 0 : shown ? uiclick::FindVisible(name) : uiclick::Find(name);
            ui::Item at;
            if (!ctl || !ui::ControlRect(ctl, at) || !(at.x > 0 && at.x < W && at.y > 0 && at.y < H))
                continue;
            hudspot::Spot s;
            s.seen = shown ? hudspot::Seen::Shown : hudspot::Seen::Rests, s.placed = true, s.x = at.x / W, s.y = at.y / H;
            return s;
        }
    return {};
}
// `inHand`: the device in use. The other one's HUD is not the one that stands: a part that has nothing to show for this device is taken as there
tutorial::World WorldNow(bool pad, bool inHand = true)
{
    tutorial::World w;
    w.pad = pad, w.hud2 = hud2.partAt != nullptr, w.docked = Docked();
    if (const bindings::Layout* const l = views::PadLayout())
        w.lever = presets::Lever(l->binds[bindings::Flight].table);
    w.way = [](const std::string& name, bool onPad, tutorial::Press& out) { 
        const bindings::Layout* const l = onPad ? views::PadLayout() : nullptr;
        return out = {}, !onPad ? KeyWay(name, out) : l && tutorial::PadWay(*l, Docked(), lbmod::ChordSetNow() != 0, name, out);
    };
    w.part = [at = hud2.partAt, inHand](const std::string& name) {
        hudspot::Spot s;
        if (!at)
            return ClassicSpot(name);
        (void)at(name.c_str(), s);
        if (!inHand && s.seen == hudspot::Seen::Empty)
            s.seen = hudspot::Seen::Rests;
        return s;
    };
    w.command = CommandOfKey;
    w.menu = [](int glyph) { return static_cast<int>(glyphs::Menu(static_cast<glyphs::Id>(glyph))); };
    return w;
}
void SayNow(const std::wstring& own, bool pad, std::vector<tutorial::Line>& out, bool inHand = true)
{
    const tutorial::World w = WorldNow(pad, inHand);
    const tutorial::Book& b = TheBook();
    if (!tutorial::Say(b, own, w, out))
        tutorial::General(b, own, w, out);
}

struct State
{
    Said said;
    bool pad = false;
    u32 at = 0;
    // the game's own window: the box written, and its words as they stand there
    u32 box = 0;
    std::vector<std::wstring> put;
} g;
bool g_own = false; // (Report)

// ---- the game's own window
u32 StandingBox()
{
    for (const uintptr_t r : ui::VisibleRoots())
    {
        u32 vt = 0;
        const u32 root = static_cast<u32>(r);
        if (winplates::R32(root, vt) && exe::VtMissionMessage.is(vt) && missionboxscreen::IsBox(root))
            return root;
    }
    return 0;
}
} // namespace

const Said* Now(bool pad)
{
    if (g_own)
        return nullptr;
    const u32 now = flclock::WallMs();
    std::wstring own; // (read each time: another box asks anew at once)
    if (!missionboxscreen::ReadText(own))
        return g.said = {}, nullptr;
    if (own == g.said.own && pad == g.pad && now - g.at < kAskMs)
        return &g.said;
    gamekeys::Fresh(kKeysMs);
    static u32 seq = 0;
    Said said;
    said.own = own;
    SayNow(own, pad, said.lines);
    if (views::PadLayout())
        SayNow(own, !pad, said.other, false);
    said.seq = said.lines == g.said.lines && said.other == g.said.other && own == g.said.own ? g.said.seq : ++seq;
    g.at = now, g.pad = pad, g.said = std::move(said);
    return &g.said;
}

std::wstring Journal(const std::wstring& text, bool pad)
{
    std::wstring out;
    std::vector<tutorial::Line> lines;
    for (const std::wstring& s : screens::LinesOf(text))
    {
        std::wstring is = s;
        if (!s.empty() && tutorial::Find(TheBook(), s) && tutorial::Say(TheBook(), s, WorldNow(pad), lines))
        {
            is.clear();
            for (const tutorial::Line& l : lines)
                is += (is.empty() ? L"" : L"\n") + tutorial::Plain(TheBook(), l, glyphs::FamilyName(glyphs::Current()));
        }
        out += is + L'\n';
    }
    out.pop_back();
    return out;
}
u32 JournalStamp(bool pad) { return gamekeys::Changed() * 2 + (pad ? 1 : 0); }

void Frame(bool pad)
{
    u8 busy = 0;
    static u32 asked = 0;
    if (!exe::UiBusy.ok() || !safemem::Read(exe::UiBusy.get(), &busy, 1) || !busy) // (the box's own flag, as long as it stands)
    {
        if (g.box || !g.said.own.empty())
            g = {};
        return;
    }
    const u32 now = flclock::WallMs();
    static bool askedPad = false;
    if (now - asked < kAskMs && pad == askedPad) // (the flag stands under other windows too: no walk of them each frame)
        return;
    asked = now, askedPad = pad;
    const u32 box = StandingBox();
    if (box != g.box)
        g = {}, g.box = box;
    if (!box || (hud2.draws && hud2.draws())) // (h2_ask.cpp)
        return;
    const Said* const s = Now(pad);
    if (!s)
        return;
    std::vector<std::wstring> words;
    for (const tutorial::Line& l : s->lines)
        words.push_back(tutorial::Plain(TheBook(), l, glyphs::FamilyName(glyphs::Current())));
    if (g.put.empty()) // (as the game wrote it: left alone where nothing in it is another now)
        g.put = screens::Unbroken(screens::LinesOf(s->own));
    if (words != g.put && infobody::WriteText(winplates::Child(box, "MissionMessageText"), words))
        g.put = words;
}

std::string Report(const std::string& how)
{
    if (how == "own" || how == "told")
        g_own = how == "own", g = {};
    std::wstring own;
    if (!missionboxscreen::ReadText(own))
        return "no box's words can be read";
    std::ostringstream o;
    char h[20];
    sprintf_s(h, "%016llx", static_cast<unsigned long long>(tutorial::Hash(own)));
    const tutorial::Box* const x = tutorial::Find(TheBook(), own);
    o << "fingerprint " << h << (x ? " box " + x->ids : std::string(" not in the table")) << (TheBook().error.empty() ? "" : " (" + TheBook().error + ")") << "\n";
    for (const bool pad : {false, true})
    {
        std::vector<tutorial::Line> lines;
        SayNow(own, pad, lines);
        o << (pad ? "-- pad\n" : "-- keys\n");
        for (const tutorial::Line& l : lines)
            o << uikit::Narrow(tutorial::Plain(TheBook(), l, glyphs::FamilyName(glyphs::Current()))) << "\n";
    }
    for (const hudspot::Part& p : hudspot::kParts)
    {
        const hudspot::Spot s = WorldNow(false).part(p.name);
        char b[96];
        sprintf_s(b, "part %s seen=%d %s %.2f %.2f\n", p.name, static_cast<int>(s.seen), s.placed ? "at" : "-", s.x, s.y);
        o << b;
    }
    return o.str();
}
} // namespace tutorialscreen
