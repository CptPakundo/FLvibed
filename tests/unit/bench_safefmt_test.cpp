// The bench's string-returning printf (tools\bench\safefmt.h): a message with data in it of any length. The same text in a
// fixed buffer with sprintf_s ended the process on 27 Nov 2026 (PackFrames, a long folder).
#include "test.h"

#include "../../tools/bench/safefmt.h"

void Test_bench_safefmt()
{
    CHECK(benchfmt::Fmt("%d rich font slots from %s", 3, "a.ini") == "3 rich font slots from a.ini");
    CHECK(benchfmt::Fmt("").empty());
    CHECK(benchfmt::Fmt("%08X %.3f", 0xABCu, 1.5) == "00000ABC 1.500");
    const std::string longPath(5000, 'p');
    const std::string s = benchfmt::Fmt("caps %ux%u from %s", 2048u, 2048u, longPath.c_str());
    const std::string head = "caps 2048x2048 from ";
    CHECK(s == head + longPath);
}
