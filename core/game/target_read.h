// FLvibed - an object's target and how it feels towards another, read from the game's own interface (fl::TargetAttitude, fl::TargetKinematics).
// The band is attitude.h's.
#pragma once
#include "fldll.h"

namespace targetread
{
inline void* Target(void* iobj) // what it has targeted, null = nothing or unread
{
    const auto getTarget = dll::ObjGetTarget.get<dll::ObjGetObjFn>(iobj);
    if (!getTarget)
        return nullptr;
    __try
    {
        void* target = nullptr;
        getTarget(iobj, &target);
        return target;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}
inline bool Attitude(void* from, const void* to, float& out)
{
    const auto attitude = dll::ObjGetAttitudeTowards.get<dll::ObjAttitudeFn>(from);
    if (!attitude)
        return false;
    __try
    {
        out = 0;
        attitude(from, &out, to);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
} // namespace targetread
