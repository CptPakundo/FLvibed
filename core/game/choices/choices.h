// FLvibed - the running game's choices (table.h) for everyone who is not their one instance (core\host\chosen.cpp): which file
// to open for a name, and what an options page shows and changes. Found by FLvibed.dll's export, so every part of FLvibed, and the
// logic's own library in a development build, sees the same; where FLvibed.dll is not loaded (the bench's tools) all is as installed.
#pragma once
#include "common.h"

namespace choices
{
// One struct of plain functions (no C++ across the library's border). Values count from 0; -1 = as installed (a pick), not known (a state).
struct Live
{
    u32 version; // 6
    // The file to open for `name` as the game gives it; false: the file itself.
    bool (*FileFor)(const char* name, char* out, int size);
    int (*Count)();
    const char* (*Id)(int choice); // also its key in the settings bus' section "Choices"
    const char* (*Name)(int choice);
    const char* (*Help)(int choice);
    char (*When)(int choice); // 'n' at once, 'r' the next room or the next way into space, 's' the next start of the game
    int (*Values)(int choice);
    const char* (*ValueName)(int choice, int value);
    bool (*Offered)(int choice, int value); // value -1: the row at all (the install has two values of it or more)
    int (*Installed)(int choice);           // what stands without a pick: what HD Edition's setup left (another install: table.h `without`)
    int (*Standard)(int choice);            // what its setup proposes
    int (*Picked)(int choice);              // the player's pick, -1 = as installed
    int (*Running)(int choice);             // what the game runs with now
    // 0: not possible here; 1: in force at once (or at the next room, as When says); 2: from the next start.
    int (*Set)(int choice, int value);
    bool (*Waiting)(int choice); // a pick that the next start brings
    // A choice that could stop the game from starting did: what was gone back to, in plain words ("" = nothing to say).
    const char* (*Notice)();
    void (*NoticeSeen)();
    // The player's word that the new picture is not right (NewPicture): back to the last that was, at once or from the next start.
    void (*Revert)();
    const char* (*Mod)(int choice); // whose setting it is, for the player: the installed mod's name, else "FLvibed"
    // The first start with another picture (table.h `asks`), and the player has not said whether it is right: what is new, in words; ""
    // nothing to ask, or asked. KeepPicture: it is. Revert: it is not. PictureLeft: the seconds his word is waited for, running since
    // PictureAsked whatever is on the screen; then, and when the game ends before it, it goes back by itself.
    const char* (*NewPicture)();
    float (*PictureLeft)();
    void (*PictureAsked)();
    void (*KeepPicture)();
    // A new game is about to start: the file it starts from made ready for the campaign picked. False: it could not be, the new game
    // starts as before, and Picked says with what.
    bool (*NewGame)();
    // Why this choice is not offered although the install has it: FLvibed started after the libraries it is about; "" it is, or another reason.
    const char* (*Late)(int choice);
    const char* (*State)(int choice); // a word to put beside the row, "" none: what keeps a value of it from being had here
    // Where the choices stand: the heads in their order, each on a page ("general", "performance", "audio", "hud", "new game").
    int (*Heads)();
    const char* (*HeadPage)(int head);
    const char* (*HeadName)(int head);
    int (*HeadOf)(int choice);
};

// What a page over the main menu has to ask or say now (NewPicture, Notice): whether a new picture is right goes before what became of an
// earlier one, and takes that notice's place where it stands already: the question comes up only once the game has run for a while, its time
// runs, and with no answer the picture goes back. Anything else that asks there, or is due before it (the first start's card), is answered
// first (`otherStands`).
enum class Word : int
{
    None,
    Picture,
    Notice
};
inline Word NextWord(const char* newPicture, const char* notice, bool noticeStands, bool otherStands)
{
    return otherStands ? Word::None : *newPicture ? Word::Picture : *notice && !noticeStands ? Word::Notice : Word::None;
}

inline const Live* Instance()
{
    static const Live* const live = [] {
        const HMODULE m = GetModuleHandleA("FLvibed.dll");
        typedef const Live*(__cdecl * Fn)();
        const Fn fn = m ? reinterpret_cast<Fn>(GetProcAddress(m, "flv_choices")) : nullptr;
        const Live* const l = fn ? fn() : nullptr;
        return l && l->version == 6 ? l : nullptr;
    }();
    return live;
}

// "" = as installed (no row, or the other file is not there).
inline std::string FileFor(const char* name)
{
    char out[MAX_PATH] = {};
    return Instance() && Instance()->FileFor(name, out, sizeof(out)) ? out : "";
}
// The file a reader of FLvibed's opens for one of the game's.
inline std::string FileOr(const std::string& name)
{
    const std::string other = FileFor(name.c_str());
    return other.empty() ? name : other;
}
inline std::wstring FileOr(const std::wstring& name)
{
    char narrow[MAX_PATH] = {};
    wchar_t wide[MAX_PATH] = {};
    BOOL lost = FALSE;
    if (!Instance() || !WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, name.c_str(), -1, narrow, MAX_PATH, nullptr, &lost) || lost)
        return name; // (no path of the game's own letters)
    const std::string other = FileFor(narrow);
    return !other.empty() && MultiByteToWideChar(CP_ACP, 0, other.c_str(), -1, wide, MAX_PATH) ? wide : name;
}
} // namespace choices
