// What the story's tutorial boxes say (core\game\screens\tutorial_model.h) by the shipped table (modules\hud\data\tutorial.tsv): every mark says
// something on both devices, with the presets' own binds, with others and with none; the places by where the parts stand; the general rule for
// a text the table does not know; the game's own strings, out of the test install, all known to the table.
#include "../../core/game/screens/tutorial_model.h"
#include "../../core/ui/bindings.h"
#include "../../core/ui/presets.h"
#include "test.h"

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

using namespace tutorial;
namespace
{
std::string TableText()
{
    std::ifstream f(g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\tutorial.tsv", std::ios::binary);
    std::string s{std::istreambuf_iterator<char>(f), {}};
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}
// the keyboard's binds as the game holds them, a command's key by its name; the pad's by a preset
struct Hand
{
    std::map<std::string, std::wstring> keys = {{"USER_DISPLAY_LAST_OBJECTIVE", L"N"}, {"USER_STORY_STAR", L"F5"}, {"USER_PAUSE", L"F1"}, {"USER_NAV_MAP", L"F6"},
        {"USER_INVENTORY", L"F7"}, {"USER_PLAYER_STATS", L"F8"}, {"USER_HELP", L"F9"}, {"USER_TURN_SHIP", L"SPACE"}, {"USER_INC_THROTTLE", L"W"}, {"USER_DEC_THROTTLE", L"S"},
        {"USER_AFTERBURN", L"TAB"}, {"USER_FIRE_WEAPONS", L"RMB"}, {"USER_CLOSEST_ENEMY", L"R"}, {"USER_COLLECT_LOOT", L"B"}, {"USER_TRACTOR_BEAM", L"SHIFT+B"},
        {"USER_MANEUVER_DOCK", L"F3"}, {"USER_MANEUVER_FORMATION", L"F4"}, {"USER_REPAIR_SHIELD", L"F"}, {"USER_REPAIR_HEALTH", L"G"},
        {"USER_CRUISE", L"SHIFT+W"}, {"USER_SCAN_CARGO", L"O"}};
    bindings::Layout pad_ = bindings::Flown(presets::FREELANCER, 1, false, false);
    mutable bool docked_ = false;
    std::map<std::string, Part> parts;
    bool wheel = false; // (the classic HUD's)
    World Of(bool pad, bool hud2, bool docked = false) const
    {
        World w;
        w.pad = pad, w.hud2 = hud2, w.docked = docked, w.lever = presets::Lever(Flight()), docked_ = docked;
        w.way = [this](const std::string& name, bool onPad, Press& out) {
            out = {};
            const char* const command = name.rfind("USER_", 0) == 0 ? name.c_str() : presets::CommandOf(presets::ActionFromName(name.c_str()));
            if (!onPad)
            {
                const auto it = command ? keys.find(command) : keys.end();
                return it != keys.end() && (out.key = it->second, true);
            }
            return PadWay(pad_, docked_, !wheel, name, out);
        };
        w.part = [this](const std::string& name) {
            const auto it = parts.find(name);
            return it == parts.end() ? Part() : it->second;
        };
        w.command = [](int vk, unsigned mods) -> std::string {
            return vk == 'N' && !mods ? "USER_DISPLAY_LAST_OBJECTIVE" : vk == 0x74 ? "USER_STORY_STAR" : vk == 0x70 ? "USER_PAUSE" : vk == 'W' && mods == 1 ? "USER_CRUISE" : vk == 'B' ? "USER_COLLECT_LOOT" : "";
        };
        w.menu = [](int g) { return g; };
        return w;
    }
    presets::Table& Flight() { return pad_.binds[bindings::Flight].table; }
    const presets::Table& Flight() const { return pad_.binds[bindings::Flight].table; }
    void Places(hudspot::Seen seen, float x, float y)
    {
        for (const hudspot::Part& p : hudspot::kParts)
            parts[p.name] = {seen, seen != hudspot::Seen::None, x, y};
    }
};
std::wstring All(const Book& b, const std::vector<Line>& lines)
{
    std::wstring s;
    for (const Line& l : lines)
        s += Plain(b, l, "xbox") + L"\n";
    return s;
}
bool Has(const std::wstring& s, const wchar_t* is) { return s.find(is) != std::wstring::npos; }
// The words of a text, small, without marks, stops and signs: how the table's lines and the game's sentences are held against each other
std::vector<std::wstring> WordsOf(const std::wstring& s)
{
    std::vector<std::wstring> out;
    std::wstring word;
    bool mark = false;
    for (const wchar_t c : s + L" ")
    {
        if (!mark && iswalnum(c))
            word += static_cast<wchar_t>(towlower(c));
        else if (!word.empty() && c != L'\'' && c != 0x2019)
            out.push_back(word), word.clear();
        if (c == L'{') // (a mark parts the words before it from those after)
            out.push_back(L"");
        mark = c == L'{' || (mark && c != L'}');
    }
    return out;
}
// The longest run of words both hold
size_t Common(const std::vector<std::wstring>& a, const std::vector<std::wstring>& b)
{
    size_t most = 0;
    for (size_t i = 0; i < a.size(); ++i)
        for (size_t j = 0; j < b.size(); ++j)
        {
            size_t n = 0;
            while (i + n < a.size() && j + n < b.size() && !a[i + n].empty() && a[i + n] == b[j + n])
                ++n;
            most = std::max(most, n);
        }
    return most;
}
// Every paragraph a box can show, for who reads the wording (FLVIBED_TUTORIAL_WORDS: the file): its text id, how it came about, the words. First
// as the default keys and the FREELANCER layout say it on HUD 2, then what other binds, HUDs, places and states of the parts change in it
void WriteWords(const Book& b, HMODULE res, const char* path)
{
    using presets::Action;
    std::ofstream f(path, std::ios::binary);
    const auto row = [&](const std::string& id, const std::string& how, const std::wstring& s) {
        char u[8192] = {};
        WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, u, sizeof(u), nullptr, nullptr);
        f << id << "\t" << how << "\t" << u << "\n";
    };
    const std::map<std::string, std::pair<float, float>> stands = {{"targets", {0.1f, 0.9f}}, {"maneuvers", {0.5f, 0.1f}}, {"neuralnet", {0.9f, 0.1f}}, {"supplies", {0.9f, 0.9f}},
        {"objective", {0.5f, 0.1f}}, {"rooms", {0.9f, 0.1f}}, {"prompts", {0.5f, 0.9f}}, {"loot", {0.9f, 0.9f}}, {"cruise", {0.5f, 0.1f}}, {"scan", {0.1f, 0.9f}}};
    std::vector<std::pair<std::string, Hand>> hands(1, {"", Hand()});
    const auto hand = [&](const char* name, auto change) { hands.push_back({name, Hand()}), change(hands.back().second); };
    const auto unbind = [](Hand& h, Action a) {
        for (presets::Binding& x : h.Flight().b)
            for (Action* s : {&x.tap, &x.hold, &x.dbl})
                *s = *s == a ? Action::None : *s;
    };
    hand("the redisplay on a button", [](Hand& h) { h.Flight().b[glyphs::DU].dbl = bindings::KeyCommand("USER_DISPLAY_LAST_OBJECTIVE"); });
    hand("no smart target button", [&](Hand& h) { unbind(h, Action::TargetSmart), unbind(h, Action::Context); });
    hand("no target list button", [&](Hand& h) { unbind(h, Action::TargetPicker); });
    hand("neither of the two", [&](Hand& h) { unbind(h, Action::TargetSmart), unbind(h, Action::Context), unbind(h, Action::TargetPicker); });
    hand("throttle on a stick", [&](Hand& h) { unbind(h, Action::Throttle), unbind(h, Action::Afterburner), unbind(h, Action::StrafeUd), h.Flight().b[glyphs::RS] = {}, h.Flight().b[glyphs::RS].tap = Action::Throttle, h.Flight().b[glyphs::B] = {}, h.Flight().b[glyphs::B].hold = Action::Afterburner; });
    hand("the ACE layout", [](Hand& h) { h.pad_ = bindings::Flown(presets::ACE, 1, false, false); });
    hand("held buttons as toggles", [](Hand& h) { h.pad_ = bindings::Flown(presets::FREELANCER, 1, false, true); });
    hand("nothing bound", [](Hand& h) { h.keys.clear(), h.Flight() = {}; });
    for (const Box& x : b.boxes)
    {
        wchar_t s[4096] = {};
        LoadStringW(res, static_cast<UINT>(atoi(x.ids.c_str())), s, 4096);
        std::vector<std::wstring> seen;
        const auto say = [&](Hand h, const std::string& how, bool pad, bool hud2, Seen state, bool all) {
            for (const hudspot::Part& p : hudspot::kParts)
                if (const auto at = stands.find(p.name); at != stands.end())
                    h.parts[p.name] = {state, state != Seen::None, at->second.first, at->second.second};
                else
                    h.parts[p.name] = {state, false, 0, 0};
            std::vector<Line> said;
            h.wheel = !hud2;
            CHECK(Say(b, s, h.Of(pad, hud2, false), said));
            for (const Line& l : said)
                if (const std::wstring w = Plain(b, l, "xbox"); all || std::find(seen.begin(), seen.end(), w) == seen.end())
                    seen.push_back(w), row(x.ids, how, w);
        };
        say(hands[0].second, "keys", false, true, Seen::Shown, true), say(hands[0].second, "pad", true, true, Seen::Shown, true);
        for (const bool hud2 : {true, false})
            for (const auto& [state, word] : {std::pair<Seen, const char*>{Seen::Shown, "shown"}, {Seen::Rests, "hidden in calm"}, {Seen::Closed, "closed"}, {Seen::None, "turned off"}})
                for (const auto& [name, h] : hands)
                    for (const bool pad : {false, true})
                        say(h, std::string("+") + (pad ? "controller, " : "keyboard, ") + (hud2 ? "HUD 2" : "classic HUD") + ", the parts " + word + (name.empty() ? "" : ", ") + name, pad, hud2, state, false);
    }
}
bool Clean(const std::wstring& s) { return s.find_first_of(L"{}[]") == std::wstring::npos && !Has(s, L"  ") && !Has(s, L" .") && !Has(s, L" ,") && !Has(s, L"?") && !Has(s, L"( ") && !Has(s, L": or") && !Has(s, L")(") && !Has(s, L") ("); }
} // namespace

void Test_tutorial()
{
    using hudspot::Seen;
    const std::string text = TableText();
    const Book b = Parse(text);
    if (!b.error.empty())
        fprintf(stderr, "tutorial.tsv: %s\n", b.error.c_str());
    CHECK(!text.empty() && b.error.empty() && b.boxes.size() == 15);

    // ---- the file fails closed: one slip, and none of it stands
    CHECK(!Parse(text + "line\t-\tpress {USER_CRUISE\n").error.empty() && Parse(text + "line\t-\tpress {USER_CRUISE\n").boxes.empty());
    CHECK(!Parse(text + "line\t-\t{at:nowhere}\n").error.empty() && !Parse(text + "line\tsometimes\tx\n").error.empty() && !Parse(text + "line\t-\ta [b\n").error.empty() && !Parse("say\thold\thold\n").error.empty());

    // ---- places by where a part stands, whatever put it there
    CHECK(PlaceOf(0.1f, 0.9f) == "bottom_left" && PlaceOf(0.9f, 0.05f) == "top_right" && PlaceOf(0.5f, 0.05f) == "top" && PlaceOf(0.5f, 0.5f) == "middle" && PlaceOf(0.95f, 0.5f) == "right");

    // ---- a box of our own through a table of our own
    const std::wstring own = L"Go there.  Then on.\n\nTO DO:\n+ N key - say it again\n+ look about";
    char print[20];
    sprintf_s(print, "%016llx", static_cast<unsigned long long>(Hash(own)));
    std::string mine;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);)
        if (l.rfind("say", 0) == 0)
            mine += l + "\n";
    mine += std::string("box\t1\t") + print + "\nline\t-\t{own:1.1} {own:2}\nline\tkeys\t{USER_DISPLAY_LAST_OBJECTIVE} says it.\nline\tshown:targets\tIn TARGETS {at:targets}.\nline\telse rests:targets\tHidden {at:targets}.\n"
            "line\telse -\tNo TARGETS {at:targets}.\nline\tpad\tThen {press:USER_MANEUVER_FORMATION} or {press:USER_SCAN_CARGO}.\nline\t-\t{own:-1}\n";
    const Book o = Parse(mine);
    CHECK(o.error.empty() && Hash(L"Go there. Then on. TO DO:\n+ N key - say it\n   again + look about") == Hash(own));
    Hand h;
    std::vector<Line> said;
    h.Places(Seen::Shown, 0.1f, 0.9f);
    CHECK(Say(o, own, h.Of(false, true), said) && said.size() == 4 && All(o, said) == L"Go there. TO DO:\nN says it.\nIn TARGETS at the bottom left.\n\x2022 look about\n");
    CHECK(said[1][0].key == L"N" && said[1][0].Press());
    h.keys["USER_DISPLAY_LAST_OBJECTIVE"] = L"J", h.Places(Seen::Rests, 0.9f, 0.1f); // (another key bound, the part gone elsewhere and out of sight, while the box stands)
    CHECK(Say(o, own, h.Of(false, true), said) && Has(All(o, said), L"J says it.\nHidden at the top right."));
    h.keys.erase("USER_DISPLAY_LAST_OBJECTIVE"), h.Places(Seen::None, 0, 0);
    CHECK(Say(o, own, h.Of(false, true), said) && Has(All(o, said), L"No key yet (Options, Controls): says it.\nNo TARGETS.\n"));
    CHECK(Say(o, own, h.Of(true, true), said) && Has(All(o, said), L"Then hold A or hold LB and press X.\n"));
    h.wheel = true;
    CHECK(Say(o, own, h.Of(true, false), said) && Has(All(o, said), L"Then hold A or hold LB and choose SCAN CARGO.\n"));
    h.Flight().b[glyphs::A].hold = presets::Action::None, h.Flight().b[glyphs::LB] = {}, h.Flight().b[glyphs::Y].dbl = presets::Action::Formation;
    CHECK(Say(o, own, h.Of(true, true), said) && Has(All(o, said), L"Then double tap Y or set a button for it (Options, Controller).\n"));
    CHECK(!Say(o, own + L"!", h.Of(true, true), said)); // (one letter more: another text)
    CHECK(!Say(Parse(mine + "line\t-\t{own:9}\n"), own, h.Of(true, true), said)); // (a paragraph the box does not have)

    // ---- each press in the form its place in the sentence asks for (a stick pressed, not pushed; the game's "key" and "click" only where they are true)
    Hand f;
    f.Flight().b[glyphs::R3].tap = presets::Action::TargetSmart, f.Flight().b[glyphs::Y] = {}, f.Flight().b[glyphs::Y].hold = presets::Action::Cruise, f.Flight().b[glyphs::X] = {};
    f.parts["targets"] = {Seen::Shown, true, 0.1f, 0.9f};
    const auto one = [&](const char* line, bool pad) {
        const Book k = Parse(mine.substr(0, mine.find("line\t")) + "line\t-\t" + line + "\n");
        std::vector<Line> l;
        return Say(k, own, f.Of(pad, true), l) && l.size() == 1 ? Plain(k, l[0], "xbox") : L"(refused)";
    };
    CHECK(one("Turn and {press:target_smart}, or", true) == L"Turn and press the right stick in, or" && one("{does:target_smart} selects it.", true) == L"The right stick (pressed in) selects it.");
    CHECK(one("Then {does:USER_CRUISE} key flies.", true) == L"Then Y (held down) flies." && one("Then {does:USER_CRUISE} key flies.", false) == L"Then SHIFT+W key flies.");
    CHECK(one("Then {USER_FIRE_WEAPONS} key fires; {USER_FIRE_WEAPONS} click fires.", false) == L"Then right mouse button fires; right mouse click fires.");
    CHECK(one("Look[ {at:targets} of it] now, [ {at:maneuvers} so]then.", false) == L"Look at the bottom left of it now, then.");
    f.keys["USER_FIRE_WEAPONS"] = L"F";
    CHECK(one("Then {USER_FIRE_WEAPONS} key fires; {USER_FIRE_WEAPONS} click fires.", false) == L"Then F key fires; F fires.");
    f.keys.erase("USER_FIRE_WEAPONS");
    CHECK(one("{USER_FIRE_WEAPONS} key \xE2\x80\x93 fire (your key is {USER_FIRE_WEAPONS}).", false) == L"No key yet (Options, Controls) \x2013 fire (your key is not set yet: Options, Controls).");
    CHECK(one("{own:2/1:}, {own:3/:2}, {own:3/-3:-1}, {tail:3}", false) == L"DO:, N key, say it, - say it again" && one("{own:2/1:9}", false) == L"(refused)");

    // ---- the pad's way, in the layout flown: the lever's full pull, the layer with its hints and as the wheel, a room's own buttons, none
    Press way;
    const bindings::Layout flown = bindings::Flown(presets::FREELANCER, 1, false, false);
    CHECK(PadWay(bindings::Flown(presets::ACE, 1, false, false), false, true, "afterburner", way) && way.glyph == glyphs::RT && way.how == kPulled);
    CHECK(PadWay(flown, false, true, "afterburner", way) && way.glyph == glyphs::LT && way.how == 0 && !way.toggles);
    CHECK(PadWay(bindings::Flown(presets::FREELANCER, 1, false, true), false, true, "afterburner", way) && way.toggles);
    CHECK(PadWay(flown, true, true, "hub", way) && way.glyph == glyphs::VIEW && PadWay(flown, true, true, "pause", way) && way.glyph == glyphs::MENU);
    CHECK(PadWay(flown, false, true, "USER_SCAN_CARGO", way) && way.layer >= 0 && way.glyph >= 0 && way.pick.empty());
    CHECK(PadWay(flown, false, false, "USER_SCAN_CARGO", way) && way.layer >= 0 && !way.pick.empty());
    CHECK(!PadWay(flown, false, true, "USER_DISPLAY_LAST_OBJECTIVE", way) && way.glyph < 0);
    bindings::Layout own1 = flown;
    own1.binds[bindings::Flight].table.b[glyphs::DU].hold = bindings::KeyCommand("USER_DISPLAY_LAST_OBJECTIVE");
    CHECK(PadWay(own1, false, true, "USER_DISPLAY_LAST_OBJECTIVE", way) && way.glyph == glyphs::DU && way.how == 1 && !way.toggles); // (a command of the game's own, bound on the layout screen)

    // ---- the general rule: a mod's box
    const Hand d;
    const std::wstring mod = L"Welcome, pilot. A key person waits.\n\n\x2022 N key \x2013 repeat.\n\x2022 Shift-W or the icon \x2013 cruise.\nPress F1, then F5. The Z key is free. Class F fighters, B sides.";
    General(b, mod, d.Of(false, true), said);
    CHECK(All(b, said) == mod.substr(0, mod.find(L"Shift-W")) + L"SHIFT+W" + mod.substr(mod.find(L"Shift-W") + 7) + L"\n");
    CHECK(said.size() == 5 && said[2].size() == 3 && said[2][1].key == L"N" && said[3][1].key == L"SHIFT+W" && said[4][1].key == L"F1" && said[4].size() == 3);
    General(b, mod, d.Of(true, true), said);
    CHECK(Has(All(b, said), L"\x2022 N key") && Has(All(b, said), L"\x2022 Y (held down) or the icon") && Has(All(b, said), L"Press Menu, then F5."));
    Hand moved;
    moved.keys["USER_PAUSE"] = L"P", moved.keys.erase("USER_DISPLAY_LAST_OBJECTIVE");
    General(b, mod, moved.Of(false, true), said);
    CHECK(Has(All(b, said), L"Press P, then") && Has(All(b, said), L"N key (not set now: Options, Controls)"));
    General(b, L"Dr\x00FC" L"cken Sie F5, um fortzufahren.", d.Of(false, true), said); // (another language: word for word)
    CHECK(All(b, said) == L"Dr\x00FC" L"cken Sie F5, um fortzufahren.\n");

    // ---- the game's own boxes: each known, and each of its marks said, for every hand, HUD and place
    if (!NeedInstall("tutorial: the game's own boxes"))
        return;
    const HMODULE res = LoadLibraryExA((g_test.install + "\\EXE\\resources.dll").c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    CHECK(res != nullptr);
    Hand changed, bare;
    for (auto& [name, key] : changed.keys)
        key = L"CTRL+" + key;
    changed.pad_ = bindings::Flown(presets::ACE, 1, false, false), bare.keys.clear(), bare.Flight() = {};
    for (const Box& x : b.boxes)
    {
        wchar_t s[4096] = {};
        LoadStringW(res, static_cast<UINT>(atoi(x.ids.c_str())), s, 4096);
        CHECK(Find(b, s) == &x);
        for (Hand hand : {Hand(), changed, bare})
            for (const Seen seen : {Seen::None, Seen::Empty, Seen::Closed, Seen::Rests, Seen::Shown})
                for (const auto& [px, py] : {std::pair{0.1f, 0.1f}, {0.9f, 0.1f}, {0.1f, 0.9f}, {0.9f, 0.9f}})
                    for (int k = 0; k < 8; ++k)
                    {
                        hand.Places(seen, px, py);
                        const bool ok = Say(b, s, hand.Of(k & 1, k & 2, k & 4), said);
                        const std::wstring all = All(b, said);
                        CHECK(ok && Clean(all));
                        if (!ok || !Clean(all))
                            fprintf(stderr, "box %s hand %d%d%d seen %d:\n%ls\n", x.ids.c_str(), k & 1, k >> 1 & 1, k >> 2, static_cast<int>(seen), all.c_str());
                    }
    }
    char path[MAX_PATH] = {};
    if (GetEnvironmentVariableA("FLVIBED_TUTORIAL_WORDS", path, sizeof(path)))
        WriteWords(b, res, path);
    // ---- the game's sentences are the box's, never the table's: no six of their words in a row stand in it
    std::istringstream lines(text);
    std::vector<std::wstring> game;
    for (std::string l; std::getline(lines, l);)
    {
        if (l.rfind("box\t", 0) == 0)
        {
            wchar_t s[4096] = {};
            LoadStringW(res, static_cast<UINT>(atoi(l.c_str() + 4)), s, 4096);
            game = WordsOf(s);
        }
        else if (l.rfind("line\t", 0) == 0)
        {
            const size_t n = Common(WordsOf(std::wstring(l.begin(), l.end())), game);
            CHECK(n < 6);
            if (n >= 6)
                fprintf(stderr, "%zu of the game's words in a row: %s\n", n, l.c_str());
        }
    }
    FreeLibrary(res);
}
