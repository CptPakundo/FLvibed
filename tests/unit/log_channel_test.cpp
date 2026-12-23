// The log's channels (core\log.cpp, core\logic\module_log.h): one logic, each module's lines in its own file. What goes
// wrong without them is silent: a line in the wrong log, or none.
#include "log.h"
#include "log_scrub.h"

#include "test.h"

#include <cstdarg>

static std::string g_a, g_b;
static void SinkA(const char* line) { g_a += std::string(line) + ";"; }
static void SinkB(const char* line) { g_b += std::string(line) + ";"; }

static void Say(int channel, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    LogV(channel, fmt, args);
    va_end(args);
}

void Test_log_channel()
{
    // the path scrub of every file line (core\log_scrub.h): game folder first, then the profile, any case, at a boundary
    {
        using logscrub::Scrub;
        const std::string game = "C:\\Home\\Pat\\Games\\Freelancer HD Edition\\", prof = "C:\\Home\\Pat";
        std::string s = "config: loaded c:\\home\\pat\\games\\freelancer hd edition\\EXE\\FLController.ini";
        Scrub(s, game, prof);
        CHECK(s == "config: loaded <game>\\EXE\\FLController.ini");
        s = "saves in C:\\Home\\Pat\\Documents\\My Games\\Freelancer and C:\\Home\\Pat";
        Scrub(s, game, prof);
        CHECK(s == "saves in %USERPROFILE%\\Documents\\My Games\\Freelancer and %USERPROFILE%");
        s = "C:\\Home\\Patrick\\x and C:\\Home\\Pat2"; // another folder that only starts the same: kept
        Scrub(s, game, prof);
        CHECK(s == "C:\\Home\\Patrick\\x and C:\\Home\\Pat2");
        s = "D:\\FL\\EXE";
        Scrub(s, "", "C:\\");                        // empty / root-only values rewrite nothing
        CHECK(s == "D:\\FL\\EXE");
        s = "D:/Home/Pat/AppData";                   // forward slashes after the match count as a boundary
        Scrub(s, "", "D:/Home/Pat");
        CHECK(s == "%USERPROFILE%/AppData");
        // (165_ advisory A) a path printed with '/' where the profile has '\'; the 8.3 form; the user name as a folder elsewhere
        s = "C:/Home/Pat/Documents and C:\\HOME\\PATRIC~1\\x and D:\\Users\\Pat\\Documents\\My Games and D:\\Users\\Pat";
        Scrub(s, game, prof, "C:\\Home\\PATRIC~1", "Pat");
        CHECK(s == "%USERPROFILE%/Documents and %USERPROFILE%\\x and D:\\Users\\%USERNAME%\\Documents\\My Games and "
                   "D:\\Users\\%USERNAME%");
        s = "D:\\Patterns\\x D:\\Pat2\\y Pat\\z";            // inside a longer part, or no folder before it: kept
        Scrub(s, game, prof, "", "Pat");
        CHECK(s == "D:\\Patterns\\x D:\\Pat2\\y Pat\\z");
        s = "D:\\Al\\x";
        Scrub(s, game, prof, "", "Al");                       // a name under 3 characters: never rewritten
        CHECK(s == "D:\\Al\\x");
    }

    const int a = LogAttach(SinkA, "C:\\dir\\");
    CHECK(DllDir() == "C:\\dir\\"); // ai.cpp and the data readers take the game's folder from here
    Log("core %d", 1);              // one module attached: core\game's lines go to it
    CHECK(g_a == "core 1;");

    const int b = LogAttach(SinkB, "C:\\dir\\");
    CHECK(a != b);
    Say(a, "subtitles %s", "line");
    Say(b, "controller %s", "line");
    Log("core %d", 2); // the channel attached last
    CHECK(g_a == "core 1;subtitles line;");
    CHECK(g_b == "controller line;core 2;");

    // a reload attaches again: the same channels, nothing grows
    CHECK(LogAttach(SinkA, "C:\\dir\\") == a);
    CHECK(LogAttach(SinkB, "C:\\dir\\") == b);
    g_a.clear(), g_b.clear();
    Say(a, "after");
    CHECK(g_a == "after;");
    CHECK(g_b.empty());

    // claimed: a later attach keeps its own channel but takes no plain Log() (a game with no startup movie starts both logics in either order)
    LogClaimPlain(SinkA);
    CHECK(LogAttach(SinkB, "C:\\dir\\") == b);
    g_a.clear(), g_b.clear();
    Log("core %d", 3);
    Say(b, "own");
    CHECK(g_a == "core 3;");
    CHECK(g_b == "own;");
}
