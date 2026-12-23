// FLvibed's start line (audit 164_ bundle 9 idea 5; core\log.h startclock): the parts summed per name, the "of which" parts
// not summed again, the time since the load, nothing taken after the line, bounded output.
#include "test.h"
#include "common.h"
#include "log.h"

#include <string>

void Test_startline()
{
    char line[512];
    startclock::Reset();
    CHECK(startclock::Line(line, sizeof(line), 1.0) > 0 && strstr(line, "nothing timed") != nullptr);

    startclock::Reset();
    startclock::Begin();
    const double t0 = perf::Now();
    startclock::Add("host", 0.030);
    startclock::Add("subtitles", 0.008);
    startclock::Add("display", 0.001);
    startclock::Add("display", 0.002); // the same name: summed
    startclock::AddWithin("symbol scans", 0.012);
    startclock::Add("subtitles logic", 0.040);
    const int n = startclock::Line(line, sizeof(line), t0 + 6.25);
    const std::string s = line;
    CHECK(n == static_cast<int>(s.size()));
    CHECK(s.find("FLvibed start: 81.0 ms of its own") == 0); // 30 + 8 + 3 + 40: the symbol scans lie inside the parts
    CHECK(s.find("(host 30.0, subtitles 8.0, display 3.0, subtitles logic 40.0; of which symbol scans 12.0)") != std::string::npos);
    CHECK(s.find("the first frame 6.2 s after its load") != std::string::npos || s.find("6.3 s") != std::string::npos);
    CHECK(s.find('\\') == std::string::npos); // no path

    // after the line nothing is taken (a dev reload's logic init is not the start)
    startclock::Add("core logic", 1.0);
    startclock::Line(line, sizeof(line), t0 + 7);
    CHECK(strstr(line, "core logic") == nullptr && strstr(line, "81.0 ms") != nullptr);

    // more than 16 names fold into "other"; a small buffer is cut, never overrun
    startclock::Reset();
    static const char* const names[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r"};
    for (const char* nm : names)
        startclock::Add(nm, 0.001);
    startclock::Line(line, sizeof(line), 0);
    CHECK(strstr(line, "18.0 ms") != nullptr && strstr(line, "other 3.0") != nullptr && strstr(line, " q ") == nullptr);
    char tiny[24];
    CHECK(startclock::Line(tiny, sizeof(tiny), 0) == static_cast<int>(sizeof(tiny)) - 1 && tiny[sizeof(tiny) - 1] == 0);
    startclock::Reset();
}
