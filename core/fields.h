// FLvibed - a struct's member count, read by the compiler, for the pins that hold a field list to its struct (audit 296_ RF1:
// moved here from modules\hud\src\hud2_state_io.h so the screens' models, core\game\screens\model_fields.h, pin theirs too).
// A field list (`Fields(v, x)`: one call v("name", member) per member) is written once beside its struct; a pin
// (FLV_FIELDS_PIN) fails the build when the struct's size or member count changes and its pin does not, so a member added to
// the struct cannot be forgotten in its list. No game header, no state.
#pragma once
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

namespace fields
{
// The most values `T{...}` takes (each fixed array counts its elements, as the lists do: a member struct counts one; a base
// class counts one). 0 for a class that is not an aggregate (private members): its sizeof pin holds it alone.
struct AnyField
{
    template <class U> operator U() const; // (declared only: used in unevaluated braces)
};
template <class T, class Seq, class = void> struct BracesTake : std::false_type
{
};
template <class T, size_t... I> struct BracesTake<T, std::index_sequence<I...>, std::void_t<decltype(T{(void(I), AnyField{})...})>> : std::true_type
{
};
template <class T, size_t N = 0> constexpr size_t MemberCount()
{
    if constexpr (!std::is_aggregate_v<T>)
        return 0;
    else if constexpr (BracesTake<T, std::make_index_sequence<N + 1>>::value)
        return MemberCount<T, N + 1>();
    else
        return N;
}
// A list's member that a record may lack: every visitor sees it; the one that writes a record overloads these to leave it out
// at its default (modules\hud\src\hud2_state_io.h), so a record made before it reads whole. `atDefault`: it is at rest now.
template <class V, class T> void OptionalMember(V& v, const char* k, std::vector<T>& x) { v(k, x); }
template <class V, class T> void OptionalValue(V& v, const char* k, T& x, bool /*atDefault*/) { v(k, x); }
} // namespace fields

// MSVC /O2 /MT: x86 (every shipped build of this project) and x64 (the unit build test64 alone, for REM's 64-bit engine:
// build.cmd). A pin that fails: a member was added, removed or changed in that struct - list it in its Fields function (or
// take it out), then set the pin (the owning test prints them all, each for the architecture it was built for).
// FLV_ARCH_SIZE(x86, x64): a struct whose size differs on x64 (a std::string 24 -> 32 bytes, a vector or a pointer 4 -> 8)
// carries both sizes in its one pin; the x86 value is the shipped DLL's.
#ifdef _WIN64
#define FLV_ARCH_SIZE(x86, x64) (x64)
#else
#define FLV_ARCH_SIZE(x86, x64) (x86)
#endif
#define FLV_FIELDS_PIN(T, size, members)                                                                                       \
    static_assert(sizeof(T) == (size) && fields::MemberCount<T>() == (members), #T " changed: list its members in its Fields, then set its pin")
