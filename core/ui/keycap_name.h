// The name a punctuation key's keycap shows in the keyboard-and-mouse form (KeyName below): the character the key
// types on the player's DEFAULT input layout, never the layout the game's thread holds at that moment. The game's own
// names (its controls screen, Freelancer-Decomp menu_keymap.cpp KeyMapFormatBindingName = 0x577F50) take
// MapVirtualKey + GetKeyNameText, which follow the thread's current layout: with two layouts installed (here English US
// and Hebrew) the same VK_OEM_3 (192, the game's free flight) read "`" in one start and ";" in another, and the maneuver
// row's first cap and the lists under it moved between starts (audit 75_ item 2, 133_ item 8). Only the OEM keys
// (VK_OEM_1..8, VK_OEM_102, the plus / comma / minus / period keys) type a different character per layout; letters,
// digits and named keys are named as before. Win32 only, no game: tests\unit\keycap_name_test.cpp.
#pragma once
#include "str.h"

#include <windows.h>
#include <cstdlib>
#include <string>

namespace keycapname
{
// The player's default input layout (Settings > Time & language > the first language); the thread's own when unread.
inline HKL DefaultLayout()
{
    HKL h = nullptr;
    if (SystemParametersInfoW(SPI_GETDEFAULTINPUTLANG, 0, &h, 0) && h)
        return h;
    return GetKeyboardLayout(0);
}

inline bool IsOemKey(int vk) { return (vk >= 0xBA && vk <= 0xC0) || (vk >= 0xDB && vk <= 0xDF) || vk == 0xE2; }

// A key whose name is a lone small mark reads as an EMPTY keycap at the HUD's size: the game's free flight
// (USER_MANEUVER_FREE_FLIGHT, key 192 = VK_OEM_3 in SAVE\UserKeyMap.ini) is "`" on a US layout - ABORT DOCK / STOP / the
// K&M maneuver row's first key showed a ~0.004 H tick in an empty cap (the maintainer's frames, 31 Oct 2026). The grave key
// shows its larger mark "~" (the same 1-character cap: "TILDE" widened LEAVE FORMATION's pill to 0.28 H, past the K&M
// loadout's edge - the context line fell back above the panels into zone S1); the rarer marks get their word; nullptr:
// the character stands as it is (a letter-like one, a German layout's "\x00D6", in capitals).
inline const wchar_t* MarkWord(wchar_t c)
{
    switch (c)
    {
    case L'`':
    case L'~': return L"~";
    case 0x00B4: return L"ACUTE";
    case L'^': return L"CARET";
    case L'\'': return L"QUOTE";
    case L',': return L"COMMA";
    case L'.': return L"PERIOD";
    case L'-': return L"MINUS";
    case 0x00A8: return L"DIAERESIS";
    default: return nullptr;
    }
}

// An OEM key's cap by the layout given: its unshifted character (a dead key's too) as MarkWord spells it, else in
// capitals; "" when the layout types nothing on it (the caller names it the old way).
inline std::wstring OemName(int vk, HKL layout)
{
    if (!IsOemKey(vk) || !layout)
        return L"";
    const wchar_t c = static_cast<wchar_t>(MapVirtualKeyExW(static_cast<UINT>(vk), MAPVK_VK_TO_CHAR, layout) & 0xFFFF);
    if (c <= L' ')
        return L"";
    if (const wchar_t* w = MarkWord(c))
        return w;
    wchar_t s[2] = {c, 0};
    CharUpperBuffW(s, 1);
    return s;
}

// A keymap key's name on the keycap, ONE ladder for the game (hud2_data.cpp RefreshKeys' map of the live keymap, KeyWord) and
// the bench (tools\bench\kbm_keys.h, the install's keymap files): a virtual key (the mouse's -1 / -2 / -3) and its modifiers
// (4 CTRL, 0x10 ALT, 1 SHIFT); "" a key Windows names not.
inline std::wstring KeyName(int vk, unsigned mods)
{
    std::wstring s;
    if (mods & 4)
        s += L"CTRL+";
    if (mods & 0x10)
        s += L"ALT+";
    if (mods & 1)
        s += L"SHIFT+";
    if (vk == -1)
        return s + L"LMB";
    if (vk == -2)
        return s + L"RMB";
    if (vk == -3)
        return s + L"MMB";
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        return s + static_cast<wchar_t>(vk);
    if (vk >= VK_F1 && vk <= VK_F24)
        return s + L"F" + std::to_wstring(vk - VK_F1 + 1);
    switch (vk)
    {
    case VK_SPACE: return s + L"SPACE";
    case VK_TAB: return s + L"TAB";
    case VK_RETURN: return s + L"ENTER";
    case VK_BACK: return s + L"BKSP";
    case VK_ESCAPE: return s + L"ESC";
    case VK_SHIFT: return s + L"SHIFT";
    case VK_CONTROL: return s + L"CTRL";
    case VK_MENU: return s + L"ALT";
    case VK_UP: return s + L"UP";
    case VK_DOWN: return s + L"DOWN";
    case VK_LEFT: return s + L"LEFT";
    case VK_RIGHT: return s + L"RIGHT";
    case VK_PRIOR: return s + L"PAGE UP"; // (by its scan code alone the number pad's: "NUM 9")
    case VK_NEXT: return s + L"PAGE DOWN";
    default: break;
    }
    // a punctuation key by the player's default layout, the same in every start (above: by the thread's layout the game's
    // free flight read "~" in one start and ";" in another)
    const std::wstring oem = OemName(vk, DefaultLayout());
    if (!oem.empty())
        return s + oem;
    wchar_t name[32] = {};
    const UINT sc = MapVirtualKeyW(static_cast<UINT>(vk), 0 /*MAPVK_VK_TO_VSC*/);
    if (sc && GetKeyNameTextW(static_cast<LONG>(sc << 16), name, 32) > 0)
    {
        // (a lone small mark reads as an empty keycap: its word, MarkWord)
        if (!name[1])
            if (const wchar_t* w = MarkWord(name[0]))
                return s + w;
        return s + str::Upper(name);
    }
    return L"";
}
// One `key = ...` value of a key map file (keymap.ini, UserKeyMap.ini): the virtual key and the modifiers as the game's live map holds them. A
// character in quotes is that key; a number is the key's code, of one digit too (9 is Tab, "9" the nine). False: not a key
inline bool KeyOfValue(const std::string& value, int& vk, unsigned& mods)
{
    vk = 0, mods = 0;
    const size_t comma = value.find(',');
    std::string key = value.substr(0, comma), rest = comma == std::string::npos ? "" : value.substr(comma + 1);
    auto trim = [](std::string t) {
        const size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
    };
    key = trim(key);
    if (key.size() == 3 && key[0] == '"' && key[2] == '"')
        vk = toupper(static_cast<unsigned char>(key[1]));
    else if (!key.empty() && (isdigit(static_cast<unsigned char>(key[0])) || key[0] == '-'))
    {
        char* end = nullptr;
        vk = static_cast<int>(strtol(key.c_str(), &end, 10));
        if (!end || *end)
            return false;
    }
    else
        return false; // (a command's name: a [KeyMap] list, not a key)
    for (char& c : rest)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (rest.find("shift") != std::string::npos)
        mods |= 1;
    if (rest.find("control") != std::string::npos || rest.find("ctrl") != std::string::npos)
        mods |= 4;
    if (rest.find("alt") != std::string::npos)
        mods |= 0x10;
    return vk != 0;
}
} // namespace keycapname
