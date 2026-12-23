// The flight HUD's scene read from `flbench core`'s options (scene.h).
#include "scene.h"

#include "program.h"

#include "../../../modules/hud/src/h2/h2_house.h"
#include "../../../modules/hud/src/h2/h2_itemlook.h"
#include "../../../modules/hud/src/h2/h2_shipcell.h"
#include "../../../modules/hud/src/h2/h2_shiphouse.h"
#include "../../../modules/hud/src/h2/h2_shiphouse_table.h"
#include "../../../modules/hud/src/h2/h2_standin.h"
#include "../../../modules/hud/src/h2/h2_text.h"
#include "../backdrop_gate.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sstream>

namespace flight
{
namespace
{
std::vector<std::string> Split(const std::string& v, char by)
{
    std::vector<std::string> out;
    for (size_t s = 0;;)
    {
        const size_t p = v.find(by, s);
        out.push_back(v.substr(s, p == std::string::npos ? std::string::npos : p - s));
        if (p == std::string::npos)
            return out;
        s = p + 1;
    }
}
// the wash-out pass's parameters (h2_wash.h Wash): method=off|ceiling|navy (ceiling: the fallback, as a renderer without a copy draws it),colour=RRGGBB,ceiling=RRGGBB,outline=0|1,ref=<0..1>
bool WashSet(h2::Wash& w, const std::string& v, std::string& why)
{
    for (size_t at = 0; at < v.size();)
    {
        const size_t end = std::min(v.find(',', at), v.size()), eq = v.find('=', at);
        if (eq == std::string::npos || eq >= end)
            return why = "--wash key=value[,key=value]...", false;
        const std::string key = v.substr(at, eq - at), val = v.substr(eq + 1, end - eq - 1);
        static const char* const kMethods[] = {"off", "ceiling", "navy"}; // (h2::WashMethod's order)
        int m = 0;
        while (m < 3 && val != kMethods[m])
            ++m;
        if (key == "method" && m < 3)
            w.method = m;
        else if (key == "colour")
            w.colour = static_cast<uint32_t>(strtoul(val.c_str(), nullptr, 16)) & 0xFFFFFF;
        else if (key == "ceiling")
            w.ceiling = static_cast<uint32_t>(strtoul(val.c_str(), nullptr, 16)) & 0xFFFFFF;
        else if (key == "outline")
            w.outline = atoi(val.c_str()) != 0 ? 1 : 0;
        else if (key == "ref")
            w.ref = static_cast<float>(atof(val.c_str()));
        else
            return why = "--wash method=off|ceiling|navy,colour=RRGGBB, ceiling=RRGGBB, outline=0|1, ref=<0..1>", false;
        at = end + 1;
    }
    return true;
}
bool EquipSet(kitlist::LookAsk& e, const std::string& v, std::string& why)
{
    for (const std::string& w : Split(v, ','))
        if (w.compare(0, 7, "shield=") == 0)
            e.shield = w.substr(7);
        else if (w.compare(0, 5, "ship=") == 0)
            e.ship = w.substr(5);
        else if (w.size() == 1)
            e.look = w;
        else
            return why = "--equip <A..E | shield=<nickname> | ship=<nickname>[,...]>, not '" + w + "'", false;
    return true;
}
// The HUD's parts whose look is data, as the game draws them: each one's option (--<name>, --<name>-look,
// --without <name>) and its shipped file (modules\hud\data\looks\<file>.tsv, the one the game reads)
struct Part
{
    const char *name, *file;
    Ask::Look Ask::*ask;
};
constexpr Part kParts[] = {{"middle", "middle", &Ask::middle}, {"travel", "travel", &Ask::travel}, {"lb", "lb", &Ask::lb},
                           {"edges", "edges", &Ask::edges}, {"arch12", "arch", &Ask::arch12}, {"sphere", "sphere", &Ask::sphere},
                           {"windows", "windows", &Ask::windows}, {"damage", "damage", &Ask::damage}, {"layout", "layout", &Ask::layout}};
constexpr const char* kPatterns = "patterns"; // (--without's one name more: the meters' patterns, of the ship's equipment)
std::string PartNames()
{
    std::string all;
    for (const Part& p : kParts)
        all += std::string(p.name) + " | ";
    return all + kPatterns;
}
// a draft's folder (--draft <name>): tools\bench\drafts\<name>\, a name of letters, digits, '_' and '-'; "" none asked
std::string DraftDir(const Ask& a) { return a.draft.empty() ? std::string() : Root() + "tools\\bench\\drafts\\" + a.draft + "\\"; }
// a look read from its file, the draft's file of the same name laid under it when there is one (h2_lookfile.h's `draft` row:
// its lines over the file's), and said. `shipped`: the file is the shipped one (a draft stands over that alone)
template <class L>
bool LookRead(Scene& s, const char* what, const std::string& file, const std::string& key, L& to, std::string& why, bool shipped = true)
{
    std::string t, no, draft;
    if (!LookText(s.ask, file, shipped, t, draft, why))
        return false;
    if (!h2::ReadLook(t, key, to, no, !draft.empty() ? h2::Drafts::Read : h2::Drafts::Refused)) // (a draft row in the file itself: refused)
        return why = file + " refused: " + no, false;
    s.looksText += t + "\n";
    s.looksSaid += std::string(what) + ": look " + to.key + " (" + to.note + ")" + (!draft.empty() ? ", the draft " + draft + " over it" : "") + "\n";
    return true;
}
// a part's look read: the one asked, else the shipped one; taken away (--without): nothing
template <class L>
bool PartLook(Scene& s, const char* part, L& to, std::string& why)
{
    const Part& p = *std::find_if(std::begin(kParts), std::end(kParts), [&](const Part& k) { return k.name == std::string(part); });
    const Ask::Look& a = s.ask.*p.ask;
    const std::string name = std::string("--") + part;
    const bool asked = !a.file.empty() || !a.key.empty();
    if (s.ask.without.count(part))
        return !asked || (why = name + " and --without " + part + ": one or the other", false);
    if (!LookRead(s, part, a.file.empty() ? LookFile(p.file) : a.file, a.key, to, why, a.file.empty()))
        return why = name + " " + why, false;
    if (asked)
        s.notShipped += std::string(",") + part + "=" + to.key;
    return true;
}
// the house the game would pick for the ship (h2_shiphouse.h: the built-in table, a mod's rows over it, the setting over the
// pick), said as the game's `hud2 core status` says it
bool ShipHouse(Scene& s, std::string& why)
{
    const Ask& a = s.ask;
    if (!a.shipSet && a.shipHouses.empty() && a.hudHouse.empty())
        return true;
    if (a.houseSet)
        return why = "--house sets the house itself; --ship / --hud-house / --ship-houses pick it: one or the other", false;
    h2::ShipHouses t;
    h2::ShipHousesRead(h2::kShipHousesBuiltIn, "built-in", t);
    if (!a.shipHouses.empty())
    {
        std::string rows;
        if (!ReadText(a.shipHouses, rows))
            return why = "--ship-houses " + a.shipHouses + " does not read", false;
        h2::ShipHousesRead(rows, a.shipHouses, t);
    }
    const h2::ShipHousePick pick = a.shipSet ? h2::PickShipHouse(t, a.ship) : h2::ShipHousePick{"", "no --ship: the base"};
    std::string said, &house = s.model.given.house;
    house = h2::HouseChosen(a.hudHouse, pick, &said);
    s.shipSaid = "house: " + (house.empty() ? std::string("base") : house) + " (" + said + "); table " + std::to_string(t.rows) + " rows" +
                 (t.left ? ", " + std::to_string(t.left) + " lines left out:\n" + t.said : std::string("\n"));
    return true;
}
// a model's text: it states something (a line that is no comment), and what its header (the comment lines it starts with) says
struct Header
{
    bool nothing = false; // it draws nothing
    bool over = false;    // its facts stand in place of those of the models before it
};
bool States(const std::string& text, Header& h)
{
    bool states = false;
    std::istringstream lines(text);
    for (std::string l; std::getline(lines, l);)
    {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' '))
            l.pop_back();
        h.nothing |= !states && l == "# draws: nothing";
        h.over |= !states && l == "# over: its facts in place of the others'";
        states |= !l.empty() && l[0] != '#';
    }
    return states;
}
// the models' texts as one, into `s.text`; an exit code
int ModelText(Scene& s, std::string& why)
{
    std::vector<std::string> files = s.ask.models;
    if (!s.ask.given.empty())
        files.push_back(kGivenModel);
    for (const std::string& f : files)
    {
        std::string one, no;
        Header h;
        if (f == kGivenModel && !s.ask.given.empty())
            one = s.ask.given;
        else if (!ReadText(f, one))
            return why = "the model " + f + " does not read", 2;
        if (!States(one, h))
            return why = "the model " + f + " states nothing (an empty or cut file)", 2;
        s.nothing = h.nothing; // (the model laid last says it)
        h2text::Overlay over; // (its facts alone need not be a model: a row of a list it changes stands in the ones before it)
        if (!h2text::EachLine(one, no, [&](const std::string& key, const std::string& value, int) {
                s.situationSaid |= key == "given.situation";
                return over.facts.emplace(key, value).second || (no = "named twice", false);
            }))
            return why = "the model " + f + " refused: " + no, 2;
        if (!h.over)
        {
            s.text += one + "\n";
            continue;
        }
        h2::Model under;
        if (s.text.empty())
            no = "no model before it (its header: # over)";
        else if (h2text::Read(s.text, under, no) && h2text::LayOver(over, under, no))
        {
            s.text = h2text::Write(under);
            continue;
        }
        return why = "the model " + f + " refused over the ones before it: " + no, 2;
    }
    return 0;
}
bool TimelineRead(Scene& s, std::string& why)
{
    const Ask& a = s.ask;
    if (a.timeline.empty())
        return true;
    std::string tl, no;
    if (!ReadText(a.timeline, tl))
        return why = "--timeline " + a.timeline + " does not read", false;
    if (!benchtimeline::Read(tl, s.line, no))
        return why = "--timeline " + a.timeline + ", " + no, false;
    if (a.standIn || !a.before.empty())
        return why = kTimelineAlone, false;
    if (!(a.at >= 0) || a.at * s.line.fps > 2000)
        return why = "--timeline needs --at <s> (0 or more, at most 2000 frames in)", false;
    char buf[32];
    snprintf(buf, sizeof buf, "%.3f s", a.at);
    s.lineSaid = "timeline " + a.timeline + " at " + buf + "\n";
    return true;
}
} // namespace

std::string LookFile(const std::string& name) { return Root() + "modules\\hud\\data\\looks\\" + name + ".tsv"; }
bool LookText(const Ask& a, const std::string& file, bool shipped, std::string& text, std::string& draft, std::string& why)
{
    if (!ReadText(file, text))
        return why = file + " refused: cannot read it", false;
    if (!h2::lookfile::NoQuestion(text, why))
        return why = file + " refused: " + why, false;
    draft.clear();
    if (a.draft.empty())
        return true;
    const std::string own = file.substr(file.find_last_of('\\') + 1);
    const auto tried = a.lookDrafts.find(own.substr(0, own.rfind('.')));
    const std::string from = tried != a.lookDrafts.end() ? tried->second : DraftDir(a) + own;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(from, ec))
        return true;
    if (!shipped)
        return why = file + ": another file than the shipped one, and the draft " + from + " of it: one or the other", false;
    std::string d;
    if (!ReadText(from, d))
        return why = from + " refused: cannot read it", false;
    if (!h2::lookfile::NoQuestion(d, why))
        return why = from + " refused: " + why, false;
    text += "\ndraft\t" + from + "\n" + (d.compare(0, 3, "\xEF\xBB\xBF") == 0 ? d.substr(3) : d);
    return draft = from, true;
}

Took SceneOption(Scene& s, const std::string& o, const std::function<std::string()>& next, std::string& why)
{
    Ask& a = s.ask;
    const auto refused = [&](std::string w) { return why = std::move(w), Took::Refused; };
    struct Text
    {
        const char* name;
        std::string* to;
    };
    for (const Text& t : {Text{"--before", &a.before}, {"--timeline", &a.timeline}, {"--backdrop", &a.backdrop}, {"--reference", &a.reference},
                          {"--hud-house", &a.hudHouse}, {"--ship-houses", &a.shipHouses}, {"--motif", &a.motif}, {"--draft", &a.draft}})
        if (o == t.name)
            return *t.to = next(), Took::Yes;
    if (o == "--look-draft")
    {
        const std::string v = next();
        const size_t eq = v.find('=');
        if (eq == std::string::npos || !eq || eq + 1 == v.size())
            return refused("--look-draft <look file's name>=<file>");
        return a.lookDrafts[v.substr(0, eq)] = v.substr(eq + 1), Took::Yes;
    }
    for (const Part& p : kParts)
        if (const bool key = o == std::string("--") + p.name + "-look"; key || o == std::string("--") + p.name)
        {
            std::string& to = key ? (a.*p.ask).key : (a.*p.ask).file;
            return (to = next()).empty() ? refused(o + (key ? " <a look of its file>" : " <look.tsv>")) : Took::Yes;
        }
    if (o == "--without")
    {
        for (const std::string& w : Split(next(), ','))
            if (w == kPatterns || std::any_of(std::begin(kParts), std::end(kParts), [&](const Part& p) { return w == p.name; }))
                a.without.insert(w);
            else
                return refused("--without " + PartNames() + "[,...], not '" + w + "'");
    }
    else if (o == "--model") // (more than one, or a+b: their texts one after the other)
        for (const std::string& f : Split(next(), '+'))
            a.models.push_back(f);
    else if (o == "--picture")
    {
        const std::string v = next();
        const size_t eq = v.find('=');
        const int id = eq == std::string::npos ? 0 : atoi(v.substr(0, eq).c_str());
        if (id < h2::kPicHost.first || id > h2::kPicHost.last || eq + 1 >= v.size())
            return refused("--picture " + std::to_string(h2::PicId(h2::kPicHost)) + "=<png> (the host's own texture, the speaker's head)");
        a.pictures.push_back({id, v.substr(eq + 1)});
    }
    else if (o == "--at")
        a.at = static_cast<float>(atof(next().c_str()));
    else if (o == "--equip")
        return EquipSet(a.equip, next(), why) ? Took::Yes : Took::Refused;
    else if (o == "--fail")
        a.fail.push_back(next());
    else if (o == "--pad")
    {
        for (const std::string& w : Split(next(), ','))
            if (w == "up" || w == "down" || w == "select")
                a.pad.push_back(w == "up" ? h2::PadCommand::Up : w == "down" ? h2::PadCommand::Down : h2::PadCommand::Select);
            else
                return refused("--pad up|down|select[,...]");
    }
    else if (o == "--house")
        a.house = next(), a.houseSet = true;
    else if (o == "--ship")
        a.ship = next(), a.shipSet = true;
    else if (o == "--situation") // (its name, h2_house.h SitName, or its number)
    {
        const std::string v = next();
        for (int k = 0; k < h2::kSits; ++k)
            if (v == h2::SitName(k) || v == std::to_string(k))
                a.situation = k;
        if (a.situation < 0)
            return refused("--situation calm | travel | scanned | danger | combat | damage | good | news");
    }
    else if (o == "--role")
    {
        const std::string v = next();
        const size_t eq = v.rfind('=');
        if (eq == std::string::npos || eq == 0)
            return refused("--role \"<role name>=<voice>\"");
        a.roles.push_back({v.substr(0, eq), v.substr(eq + 1)});
    }
    else if (o == "--wash")
        return WashSet(s.look.wash, next(), why) ? Took::Yes : Took::Refused;
    else if (o == "--standin") // (its numbers: h2_standin.h StandSet)
    {
        std::string no;
        if (!h2::StandSet(s.standIn, next(), no))
            return refused("--standin " + no);
        a.standIn = true;
    }
    else if (o == "--line-ahead")
    {
        a.lineAhead = static_cast<float>(atof(next().c_str()));
        if (!(a.lineAhead >= 100 && a.lineAhead <= 200000))
            return refused("--line-ahead <m, 100 to 200000>");
    }
    else if (o == "--standin-at")
        a.standAt = static_cast<float>(atof(next().c_str()));
    else
        return Took::NotMine;
    return Took::Yes;
}

// a navigation line of `metres`, straight ahead from behind and over the camera, seen end-on: a point every 30 m, each off its place by what single floats
// make of it 100 km from the system's middle (a few mm)
std::string LineAhead(float metres)
{
    std::string text;
    char line[160];
    unsigned seed = 11;
    const auto off = [&] { return 0.008f * (static_cast<float>((seed = seed * 1103515245 + 12345) >> 16 & 1023) / 1023 - 0.5f); };
    for (int i = 0; 30.0f * static_cast<float>(i) <= metres; ++i)
    {
        const float z = 30.0f * static_cast<float>(i) - 12;
        const float at[7] = {0.01f * z + off(), -3 - 0.0001f * z + off(), z + off(), 1, 0, 0, 0};
        const char* const names[7] = {"x", "y", "z", "rx", "ry", "rz", "bend"};
        for (int k = 0; k < 7; ++k)
            snprintf(line, sizeof line, "travel.line.points[%d].%s = %.9g\n", i, names[k], at[k]), text += line;
    }
    return text;
}
int ReadScene(Scene& s, std::string& why)
{
    Ask& a = s.ask;
    std::string path, no;
    no = backdropgate::Check(a.backdrop, a.reference, path, s.behindSaid); // (black, or a stored picture named as a reference)
    if (!no.empty())
        return why = no, 1;
    if (!s.behindSaid.empty())
        s.behindSaid += "\n";
    if (const int refused = ModelText(s, why))
        return refused;
    if (a.lineAhead > 0)
        s.text += "\n" + LineAhead(a.lineAhead);
    std::vector<std::string> missing;
    if (!h2text::Read(s.text, s.model, no, &missing))
        return why = "the model " + ModelName(a) + " refused: " + (no.empty() ? "does not read" : no), 2;
    s.unknown = missing.size();
    if (!a.before.empty())
    {
        std::string one;
        if (!ReadText(a.before, one) || !h2text::Read(one, s.before, no))
            return why = "--before " + a.before + " refused: " + (no.empty() ? "does not read" : no), 2;
    }
    if (!a.draft.empty())
    {
        std::error_code ec;
        if (a.draft.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos)
            return why = "--draft <name>: letters, digits, _ and - (a folder of tools\\bench\\drafts\\), not '" + a.draft + "'", 1;
        if (!std::filesystem::is_directory(DraftDir(a), ec))
            return why = "--draft " + a.draft + ": no folder " + DraftDir(a), 1;
        s.notShipped += ",draft=" + a.draft;
    }
    if (!a.lookDrafts.empty() && a.draft.empty())
        return why = "--look-draft <name>=<file> stands in for a draft's own file: with --draft <name>", 1;
    if (a.without.count(kPatterns) && (a.equip.Any() || !a.motif.empty()))
        return why = std::string("--equip and --motif are tries of the meters' patterns: not --without ") + kPatterns, 1;
    if (!PartLook(s, "middle", s.middle, why) || !PartLook(s, "travel", s.travel, why) || !PartLook(s, "lb", s.lb, why) ||
        !PartLook(s, "edges", s.edges, why) || !PartLook(s, "arch12", s.arch12, why) || !PartLook(s, "sphere", s.sphere, why) ||
        !PartLook(s, "windows", s.windows, why) || !PartLook(s, "damage", s.damage, why) || !PartLook(s, "layout", s.layout, why))
        return 1;
    for (const std::string& w : a.without)
        s.notShipped += (w == *a.without.begin() ? ",without=" : "+") + w;
    // (the items' pictures: no part of the HUD of its own but how one is drawn, the shipped file's numbers in the look as the
    // game puts them into its own)
    h2::ItemLook items;
    if (!LookRead(s, "items", LookFile("items"), "", items, why))
        return 1;
    // (the ships' live pictures: the game's own renderer draws them, no picture here shows one - a draft's file of theirs is
    // read all the same, and said)
    const auto tried = a.lookDrafts.find("ships");
    if (std::error_code ec; !a.draft.empty() && std::filesystem::is_regular_file(tried != a.lookDrafts.end() ? tried->second : DraftDir(a) + "ships.tsv", ec))
    {
        h2::ShipLook ships;
        if (!LookRead(s, "ships (drawn in the game, not here)", LookFile("ships"), "", ships, why))
            return 1;
    }
    if (!a.draft.empty()) // (a draft's file that is no look file read here would be dropped unseen: refused)
    {
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(DraftDir(a), ec))
        {
            const std::string name = e.path().filename().string();
            bool known = name == "items.tsv" || name == "ships.tsv";
            for (const Part& p : kParts)
                known = known || name == std::string(p.file) + ".tsv";
            if (!known)
                return why = "--draft " + a.draft + ": " + name + " is no look file the HUD reads (" + PartNames() + ", items, ships: <part file>.tsv)", 1;
        }
    }
    s.look.item = items.pic;
    if (a.houseSet)
        s.model.given.house = a.house;
    if (!ShipHouse(s, why))
        return 1;
    if (!TimelineRead(s, why))
        return 1;
    if (a.situation >= 0)
        s.model.given.situation = a.situation;
    s.situationSaid |= a.situation >= 0 ||
                       std::any_of(s.line.keys.begin(), s.line.keys.end(), [](const benchtimeline::Key& k) { return k.path == "given.situation"; });
    h2::RulesCarry first; // (the game's own rules where the model does not say it: one frame, a fresh carry)
    h2::RulesFill(s.model, first, h2::SaidOf(s.model, s.situationSaid));
    return 0;
}
} // namespace flight
