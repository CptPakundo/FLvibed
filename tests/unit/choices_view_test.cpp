// Which file for this name, and which line of dacom.ini [Libraries] is read as another (core\game\choices\view.h): what is not
// recognised changes nothing.
#include "test.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "game/choices/choices.h"
#include "game/choices/view.h"

void Test_choices_view()
{
    using namespace choices;
    const View v = Parse("# a comment\r\n"
                         "file\tDATA\\MISSIONS\\M13\\m13.ini\tDATA/MISSIONS/M13/m13_opensp.ini\r\n"
                         "file\tDATA\\missions\\m13\\M13.INI\tDATA\\x.ini\r\n" // the same file twice
                         "file\t..\\..\\a.ini\tDATA\\a.ini\r\n"
                         "file\tDATA\\a.ini\tC:\\a.ini\r\n"
                         "file\tDATA\\a.ini\r\n"
                         "off\tHUDless.dll\r\n"
                         "as\tMPRep.dll\tMPRep_no_level_reqs.dll\r\n"
                         "after\tFLSharp.dll\tcyrillic_chat.dll\r\n"
                         "off\tFLvibed.dll\r\n"
                         "as\tZone.dll\t[System]\r\n"
                         "swap\tZone.dll\tx.dll\r\n",
                         "C:\\Games\\FL\\");
    CHECK(v.files.size() == 1 && v.lines.size() == 3 && v.refused.size() == 7);
    CHECK(Other(v, "c:\\games\\fl\\data\\Missions\\m13\\m13.ini") == "C:\\Games\\FL\\DATA\\MISSIONS\\M13\\m13_opensp.ini");
    CHECK(Other(v, "C:\\Games\\FL\\DATA\\MISSIONS\\M13\\m13_opensp.ini").empty());
    CHECK(Other(v, "C:\\Games\\FLX\\DATA\\MISSIONS\\M13\\m13.ini").empty() && Other(v, "C:\\").empty());

    std::vector<std::string> after;
    CHECK(LineFor(v, "HUDless.dll", after) == ";hudless.dll" && after.empty());
    CHECK(LineFor(v, ".\\mprep.DLL", after) == "MPRep_no_level_reqs.dll" && after.empty());
    CHECK(LineFor(v, "Zone.dll upper", after) == "Zone.dll upper" && after.empty()); // its arguments stay
    CHECK(LineFor(v, "FLSharp.dll", after) == "FLSharp.dll" && after.size() == 1 && after[0] == "cyrillic_chat.dll");
    CHECK(LibraryOf("TurretZoom.dll inverse max=1000") == "turretzoom.dll" && LibraryOf("  ; x.dll").empty());
    // a line as HD Edition ships it, to its file name alone: a folder never reaches the log
    const char* const named[][2] = {{"  jflp.dll   ; Jason's patch", "jflp.dll"}, {"ReadFile.dll\t;comment", "ReadFile.dll"}, {"TurretZoom.dll=1,2", "TurretZoom.dll"},
                                    {"C:\\My Games\\FL\\EXE\\x.dll ; c", "x.dll"}, {"..\\mods/fluf/FLUF.dll", "FLUF.dll"}, {"D:Hook.dll", "Hook.dll"},
                                    {"x.dll c:\\some\\where", "x.dll"}, {"@INCLUDE C:\\x\\more.ini", "@include more.ini"}, {"C:\\folder\\", ""}, {"", ""}};
    for (const auto& [line, file] : named)
        CHECK(LibraryFile(line) == file);
    CHECK(LibraryOf("@include FL_DevOnlyLibs.ini").empty());
    const View b = Parse("bytes\trp8.dll\t01A5B8\t01\t10\n"
                         "bytes\tFreelancer.exe\tE15D3\tFF050000\t26 00 07 00\n"
                         "bytes\trp8.dll\t01A5B8\t01\t1000\n" // not as long
                         "bytes\trp8.dll\t01A5B8\t0\t1\n",
                         "C:\\G\\");
    CHECK(b.bytes.size() == 2 && b.refused.size() == 2 && b.bytes[0].at == 0x1A5B8 && b.bytes[1].now[2] == 7);
    CHECK(Parse("", "C:\\G\\").Any() == false);

    // what the main menu asks or says (choices.h NextWord): the notice of an earlier picture stands from the menu's start, the question
    // about the new one comes up some seconds later and takes its place; nothing goes over another question
    CHECK(NextWord("", "", false, false) == Word::None);
    CHECK(NextWord("", "back", false, false) == Word::Notice);
    CHECK(NextWord("", "back", true, false) == Word::None); // (it stands)
    CHECK(NextWord("new", "back", true, false) == Word::Picture);
    CHECK(NextWord("new", "back", false, false) == Word::Picture);
    CHECK(NextWord("new", "", false, false) == Word::Picture);
    // (... nor before the first start's card: due from the start, it opens once the menu has come in, then nothing is due and it is asked)
    for (const bool cardDue : {true, true, false})
        CHECK(NextWord("new", "", false, cardDue) == (cardDue ? Word::None : Word::Picture));
    CHECK(NextWord("new", "back", false, true) == Word::None && NextWord("", "back", false, true) == Word::None);
}
