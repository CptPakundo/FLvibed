// FLvibed design bench - the keyboard-and-mouse form's keycaps, a bench twin of the game's live keymap (U12a, the made
// set). The game names each K&M prompt by the key its command is bound to (modules\hud\src\hud2_data.cpp MakePrompt:
// hud2_simfill.h KeyCmdOf, KeyOf over RefreshKeys' map of the live keymap exe::KeyCommands, its first key per command named
// by keycap_name.h KeyName; the autopilot's own key from [Controller] autopilot_key). The bench has no game to read that list from, so it reads
// what the game builds it from: the install's DATA\INTERFACE\keymap.ini, every [KeyCmd] section's `nickname` and its
// first `key` (a virtual key as a number, the mouse's buttons -1 / -2 / -3, or a quoted letter or digit; then its
// modifiers SHIFT / control / ALT), with the player's own file over it (HD Edition keeps it in the install:
// SAVE\UserKeyMap.ini, the same form; a command it lists takes its key - the records of 29 Nov show its keys, e.g. free
// flight's 192 "~" that keymap.ini leaves unbound; the order of the game's own load not read in its code), named as the game
// names it (keycap_name.h KeyName, the one ladder), and the autopilot key's default "K" (core\ui_meta.h autopilot_key). Not
// read: a player's file outside the install (the original game's My Games folder) and a changed autopilot_key (`flbench
// agree` names a record whose keys differ).
// The command per action is the game's one list (hud2_simfill.h KeyCmdOf, by its name: KeyCmdName).
// Pure but for the two Windows calls of the ladder's end (tests\unit\bench_situation_test.cpp).
#pragma once
#include "../../modules/hud/src/hud2_simfill.h"
#include "../../core/ui/keycap_name.h"

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace kbmkeys
{
struct Keys
{
    std::map<std::string, std::wstring> of; // command nickname (USER_...) -> its first key's name ("" a key not named)
    std::wstring autopilot = L"K";           // [Controller] autopilot_key's default (core\ui_meta.h)
    int commands = 0;                        // keymap.ini's [KeyCmd] sections read
    int overridden = 0;                      // commands the player's file set again
};

// One keymap file's text: per [KeyCmd] its nickname's first key, named, into `of`; `listed` every command it names (with a
// key or none). Returns the [KeyCmd] sections read.
inline int ReadKeys(const std::string& text, std::map<std::string, std::wstring>& of, std::vector<std::string>* listed = nullptr)
{
    int commands = 0;
    std::string cmd;
    bool inCmd = false;
    size_t at = 0;
    while (at < text.size())
    {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        const size_t a = line.find_first_not_of(" \t\r"), b = line.find_last_not_of(" \t\r");
        if (a == std::string::npos || line[a] == ';')
            continue;
        line = line.substr(a, b - a + 1);
        if (line[0] == '[')
        {
            std::string sec = line;
            for (char& c : sec)
                c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            inCmd = sec == "[keycmd]", cmd.clear();
            commands += inCmd;
            continue;
        }
        const size_t eq = line.find('=');
        if (!inCmd || eq == std::string::npos)
            continue;
        std::string name = line.substr(0, eq), value = line.substr(eq + 1);
        name = name.substr(0, name.find_last_not_of(" \t") + 1);
        for (char& c : name)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        value = value.substr(value.find_first_not_of(" \t") == std::string::npos ? value.size() : value.find_first_not_of(" \t"));
        if (name == "nickname" && !value.empty())
        {
            cmd = value;
            if (listed)
                listed->push_back(cmd);
        }
        int vk = 0;
        unsigned mods = 0;
        if (name == "key" && !cmd.empty() && !of.count(cmd) && keycapname::KeyOfValue(value, vk, mods))
            of[cmd] = keycapname::KeyName(vk, mods);
    }
    return commands;
}

// The keymap as the game holds it: keymap.ini's text, then the player's own file over it (`user`: HD Edition's
// <install>\SAVE\UserKeyMap.ini, "" none), each command it lists taking that file's first key (or none). False: no
// [KeyCmd] in keymap.ini.
inline bool Parse(const std::string& keymap, Keys& k, const std::string& user = std::string())
{
    k = Keys();
    k.commands = ReadKeys(keymap, k.of);
    std::map<std::string, std::wstring> mine;
    std::vector<std::string> listed;
    ReadKeys(user, mine, &listed);
    for (const std::string& c : listed)
    {
        const auto it = mine.find(c);
        if (it != mine.end())
            k.of[c] = it->second;
        else
            k.of.erase(c);
        ++k.overridden;
    }
    return k.commands > 0;
}

// MakePrompt's keyboard half: the prompt's key (`p.label` set by the caller). False: the action has no key.
inline bool KeyPrompt(hud2::Prompt& p, presets::Action a, const Keys& k, bool dock = false, bool loot = false)
{
    if (a == presets::Action::Autopilot)
        p.key = k.autopilot;
    else if (a == presets::Action::GoalPanel) // (Shift + the autopilot key: the goal panel's keyboard twin)
        p.key = L"SHIFT+" + k.autopilot;
    else if (const char* cmd = hud2::KeyCmdName(hud2::KeyCmdOf(a, dock, loot))) // (the game's command of the action, by its name)
    {
        const auto it = k.of.find(cmd);
        p.key = it == k.of.end() ? std::wstring() : it->second;
    }
    return !p.key.empty();
}
} // namespace kbmkeys
