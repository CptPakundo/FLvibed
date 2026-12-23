// Guarded reads of game memory: a copy under SEH that answers false instead of crashing on an unreadable address (a
// control freed in the same frame, a pointer of another build). Header only, in core (it was
// core\game\debugverbs.cpp's SafeRead, which release UI code included debug.h for: SWEEP_2026-10-29 #4).
#pragma once
#include "common.h"

#include <cstring>

namespace safemem
{
// Copies `len` bytes at `addr` into `out`; false when the memory cannot be read (`out` may then be partly written).
inline bool Read(uintptr_t addr, void* out, size_t len)
{
    __try
    {
        memcpy(out, reinterpret_cast<const void*>(addr), len);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
// One byte, or one word, into `addr`; false when the memory cannot be written.
template <class T> inline bool WriteAs(uintptr_t addr, T value)
{
    __try
    {
        *reinterpret_cast<volatile T*>(addr) = value;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
inline bool Write(uintptr_t addr, u8 value) { return WriteAs<u8>(addr, value); }
} // namespace safemem
