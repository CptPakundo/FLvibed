// A printf that returns a std::string of any length: for a message with a path, a name or a game string in it.
// sprintf_s into a fixed buffer ends the process (invalid-parameter fast fail 0xC0000409) when the text is longer
// than the buffer: the bench's PackFrames did so on a long folder, 29 crashes on 27 Nov 2026. For a number alone
// in a small buffer (%08X, %.3f) the fixed buffer stays; a %s of data goes through this.
#pragma once

#include <cstdarg>
#include <cstdio>
#include <string>

namespace benchfmt
{
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
inline std::string Fmt(const char* format, ...)
{
    va_list a, b;
    va_start(a, format);
    va_copy(b, a);
    const int n = vsnprintf(nullptr, 0, format, a);
    va_end(a);
    std::string s;
    if (n > 0)
    {
        s.resize(static_cast<size_t>(n) + 1);
        vsnprintf(&s[0], s.size(), format, b);
        s.resize(static_cast<size_t>(n));
    }
    va_end(b);
    return s;
}
} // namespace benchfmt
