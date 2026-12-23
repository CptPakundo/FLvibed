// FLvibed - which handler each pad press reached (inputtrace.h; TEST ONLY). One line per pad frame that has a press or a new owner:
//   I <pad frame> <owner> <pressed, hex> <the window manager's open command, hex> <its slide 0/1> <mode>
// kept in memory while armed, written whole by `inputtrace stop <file>` (a bare name in EXE\).
#include "inputtrace.h"

#include "log.h"

#include <cstdio>

namespace inputtrace
{
static bool g_on = false;
static std::string* g_buf = nullptr;
static u32 g_frames = 0, g_lines = 0, g_presses = 0;
static int g_lastOwner = -1;

static const char* Name(int o)
{
    static const char* const names[] = {"none", "fluf", "menus", "screens", "flight", "flight-held", "view", "cutscene"};
    return o >= 0 && o <= kCutscene ? names[o] : "?";
}

bool Armed() { return g_on; }

void Record(int owner, u32 pressed, int nnOpen, bool nnBusy, const char* mode)
{
    if (!g_on || !g_buf)
        return;
    ++g_frames;
    if (!pressed && owner == g_lastOwner)
        return;
    g_lastOwner = owner;
    g_presses += pressed != 0;
    char b[128];
    sprintf_s(b, "I %u %s %X %X %d %s\n", g_frames, Name(owner), pressed, static_cast<u32>(nnOpen), nnBusy ? 1 : 0, mode ? mode : "?");
    if (g_buf->size() < (64u << 20))
        *g_buf += b, ++g_lines;
}

std::string Command(std::istream& in)
{
    std::string what, file;
    in >> what >> file;
    char b[160];
    if (what == "on")
    {
        if (!TestSwitch())
            return "inputtrace: refused (the test switch is off)";
        if (!g_buf)
            g_buf = new std::string();
        g_buf->clear();
        g_frames = g_lines = g_presses = 0, g_lastOwner = -1, g_on = true;
        return "inputtrace: on";
    }
    if (what == "stop")
    {
        if (!g_on || !g_buf)
            return "inputtrace: off";
        if (file.empty() || file.find_first_of("\\/:") != std::string::npos)
            return "inputtrace: stop <file name in EXE\\>";
        g_on = false;
        FILE* f = nullptr;
        const std::string path = DllDir() + file;
        if (fopen_s(&f, path.c_str(), "wb") || !f)
            return "inputtrace: cannot write " + path;
        fprintf(f, "inputtrace 1 frames=%u presses=%u\n", g_frames, g_presses);
        fwrite(g_buf->data(), 1, g_buf->size(), f);
        fclose(f);
        delete g_buf, g_buf = nullptr;
        sprintf_s(b, "inputtrace: %u lines, %u presses in %u pad frames -> ", g_lines, g_presses, g_frames);
        return b + path;
    }
    sprintf_s(b, "inputtrace: %s, %u lines, %u presses in %u pad frames", g_on ? "on" : "off", g_lines, g_presses, g_frames);
    return b;
}
} // namespace inputtrace
