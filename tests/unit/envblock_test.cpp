// The log's ENVIRONMENT lines (core\envblock.h): what they say, and that nothing private gets through (a path, text a player
// typed into a setting, a folder name).
#include "envblock.h"

#include "test.h"

#include <map>

void Test_envblock()
{
    using namespace envblock;
    CHECK(Plain("0.4.8") == "0.4.8");
    CHECK(Plain("9.0-rc2") == "9.0-rc2");
    CHECK(Plain("C:\\Users\\Pat\\x") == "<text>");
    CHECK(Plain("D:/x") == "<text>");
    CHECK(Plain("a very long word that a player typed") == "<text>");
    CHECK(BaseName("C:\\Users\\Pat\\Games\\FL\\EXE\\Freelancer.exe") == "Freelancer.exe");
    CHECK(BaseName("plain.dll") == "plain.dll");
    CHECK(InFolder("c:/games/fl/exe/d3d8.dll", "C:\\Games\\FL\\EXE\\"));
    CHECK(!InFolder("C:\\Games\\FL\\EXE2\\d3d8.dll", "C:\\Games\\FL\\EXE"));
    CHECK(!InFolder("C:\\Windows\\SysWOW64\\d3d8.dll", "C:\\Games\\FL\\EXE"));
    CHECK(!InFolder("C:\\x", ""));
    CHECK(Same("100", "100.0") && Same("ON", "on") && !Same("1", "0") && !Same("", "0"));

    // the changed settings: every default -> none; a changed one by its key; a path typed into one -> "<text>"
    std::map<std::string, std::string> ini;
    auto read = [&](const char* section, const char* key) {
        const auto it = ini.find(std::string(section) + "." + key);
        return it == ini.end() ? std::string() : it->second;
    };
    CHECK(ChangedSettings(read).empty());
    const uimeta::Row* size = uimeta::FindRow("hud_size");
    const uimeta::Row* text = uimeta::FindRow("text_size");
    CHECK(size && text);
    if (size && text)
    {
        ini[std::string(size->section) + "." + size->regKey] = size->def; // the default written out: not a change
        ini[std::string(text->section) + "." + text->regKey] = "120";
        std::vector<std::string> c = ChangedSettings(read);
        CHECK(c.size() == 1 && c[0] == std::string(text->regKey) + "=120");
        ini[std::string(text->section) + "." + text->regKey] = "C:\\Users\\Pat\\big";
        c = ChangedSettings(read);
        CHECK(c.size() == 1 && c[0] == std::string(text->regKey) + "=<text>");
    }

    // the start lines: no path, no folder, the exe by its file name
    StartFacts f;
    f.version = "0.4.8", f.exe = "Freelancer.exe", f.exeStamp = 0x3E9A1B2C;
    f.wine = "9.0", f.wineHost = "Linux", f.steam = true;
    std::vector<std::string> lines = StartLines(f);
    CHECK(lines.size() == 3);
    if (lines.size() == 3)
    {
        CHECK(lines[0] == "environment: FLvibed 0.4.8, exe Freelancer.exe stamp 0x3E9A1B2C");
        CHECK(lines[1] == "environment: system: Wine 9.0 on Linux, started by Steam (Proton)");
        CHECK(lines[2] == "environment: settings changed from the default: none");
    }
    f.wine.clear(), f.steam = false;
    lines = StartLines(f);
    CHECK(lines.size() == 3 && lines[1] == "environment: system: Windows");
    for (const std::string& l : lines)
        CHECK(l.find('\\') == std::string::npos && l.find("Pat") == std::string::npos);

    // the display line
    DisplayFacts d;
    d.width = 1280, d.height = 800;
    CHECK(DisplayLine(d) == "environment: display 1280x800, unknown; Direct3D: none loaded");
    d.window = true, d.coversMonitor = true, d.d3d = {"d3d8.dll (game folder)", "d3d9.dll (system)"};
    CHECK(DisplayLine(d) == "environment: display 1280x800, borderless or full screen; Direct3D: d3d8.dll (game folder), d3d9.dll (system)");
    d.caption = true;
    CHECK(std::string(WindowMode(d)) == "windowed");

    // a hand-edited settings file (ConfigLines, ConfigLog): a section's lines in, the log's lines out
    {
        int aim = 1;
        float smooth = 0.06f;
        bool invert = false;
        const settings::Def rows[] = {{"aim_mode", settings::Int, &aim, 0, 1, ""},
                                      {"aim_smooth", settings::Float, &smooth, 0, 1, ""},
                                      {"invert_y", settings::Bool, &invert, 0, 0, ""}};
        const auto find = [&](const std::string& k) { return settings::Find(rows, 3, k); };
        std::vector<std::string> p;
        // what is read as written: nothing to say (comments, blanks, a note after the value, quotes, the revision key)
        ConfigLines("FLController.ini", "Controller",
                    {"; help line = with an equals sign", "", "aim_mode = 0", "aim_smooth=0.5 ; mine", "invert_y = \"1\"",
                     "settings_rev=1", "pump_no_block=0"},
                    find, true, p);
        CHECK(p.empty());
        // the three failures, then a retired key
        ConfigLines("FLController.ini", "Controller", {"aim_mod = 1", "aim_mode = 9", "aim_smooth = fast", "deck_mode = 1", "invert_y"},
                    find, true, p);
        CHECK(p.size() == 5);
        if (p.size() == 5)
        {
            CHECK(p[0] == "config: FLController.ini [Controller] aim_mod is not a setting");
            CHECK(p[1] == "config: FLController.ini [Controller] aim_mode = 9: outside its range, read as 1");
            CHECK(p[2] == "config: FLController.ini [Controller] aim_smooth = fast: not a value it takes, kept 0.06");
            CHECK(p[3] == "config: FLController.ini [Controller] deck_mode is not a setting (retired in 0.4.0)");
            CHECK(p[4] == "config: FLController.ini [Controller] \"invert_y\" has no = sign: not read");
        }
        CHECK(aim == 1 && smooth == 0.06f); // the check changes no value
        p.clear(); // (HUD scale in percent, gone 19 Dec 2026: an older file's line is named, nothing else is)
        ConfigLines("FLController.ini", "Controller", {"hud_scale = 130", "aim_mode = 1"}, find, true, p);
        CHECK(p.size() == 1 && p[0].find("[Controller] hud_scale is not a setting (retired in ") != std::string::npos);
        // a section whose owning module is off: its unknown keys are not reported (another module may own them), its rows' values are
        p.clear();
        ConfigLines("FLController.ini", "Controller", {"aim_mod = 1", "aim_mode = 9"}, find, false, p);
        CHECK(p.size() == 1 && p[0].find("aim_mode = 9") != std::string::npos);
        // [Autopilot]: the personality overrides and the word keys are read elsewhere; a word it does not take is said
        p.clear();
        const auto none = [](const std::string&) { return static_cast<const settings::Def*>(nullptr); };
        ConfigLines("FLController.ini", "Autopilot", {"p.trail_distance = 200", "consumables = never", "knowledge = all", "extend = 1"},
                    none, true, p);
        CHECK(p.size() == 1 && p[0] == "config: FLController.ini [Autopilot] extend is not a setting (retired in 0.2.0)");
        p.clear();
        ConfigLines("FLController.ini", "Autopilot", {"consumables = always"}, none, true, p);
        CHECK(p.size() == 1 && p[0] == "config: FLController.ini [Autopilot] consumables = always: not a value it takes");
        // nothing private: a path typed as a value or a key is "<text>"
        p.clear();
        ConfigLines("FLSubtitles.ini", "Subtitles", {"C:\\Users\\Pat = 1", "aim_mode = C:\\Users\\Pat"}, find, true, p);
        CHECK(p.size() == 2);
        for (const std::string& l : p)
            CHECK(l.find("Pat") == std::string::npos && l.find("<text>") != std::string::npos);
        // the log's part: at most 20, then the rest's count; the environment line with the total
        CHECK(ConfigLog({}).size() == 1 && ConfigLog({})[0] == "environment: settings file lines not read as written: none");
        std::vector<std::string> many(23, "config: x");
        const std::vector<std::string> log = ConfigLog(many);
        CHECK(log.size() == 22 && log[20] == "config: ... and 3 more lines like these" &&
              log[21] == "environment: settings file lines not read as written: 23 (the config: lines above)");
    }

    // the file-only settings a player changed (FileOnlyChanged, FileOnlyLine): a row the options page has is left out (the
    // start's line has it), a default ("100" = "100.0") too, a path as "<text>"; at most 20, then the rest's count
    {
        const uimeta::Row* paged = uimeta::FindRow("text_size");
        CHECK(paged && paged->regKey);
        std::vector<RowValue> rows = {{"Autopilot", "dock_stage", "250", "150"},
                                      {"Autopilot", "lane_request_distance", "100.0", "100"},
                                      {"Autopilot", "follow_offset", "C:\\Users\\Pat\\x", "0, 0, 0"}};
        if (paged && paged->regKey)
            rows.push_back({paged->section, paged->regKey, "150", "100"});
        const std::vector<std::string> c = FileOnlyChanged(rows);
        CHECK(c.size() == 2 && c[0] == "dock_stage=250" && c[1] == "follow_offset=<text>");
        CHECK(FileOnlyLine(c) == "environment: file-only settings changed from the default: dock_stage=250, follow_offset=<text>");
        CHECK(FileOnlyLine({}) == "environment: file-only settings changed from the default: none");
        std::vector<std::string> many;
        for (int k = 0; k < 25; ++k)
            many.push_back("k" + std::to_string(k) + "=1");
        const std::string l = FileOnlyLine(many);
        CHECK(l.find("k19=1") != std::string::npos && l.find("k20=1") == std::string::npos && l.find(", ... (+5)") != std::string::npos);
    }

    // a long list is cut, with the count left out
    std::vector<std::string> many(200, "plugin_name.dll");
    const std::string j = Joined(many, "none", 100);
    CHECK(j.size() < 130 && j.find("... (+") != std::string::npos);
}
