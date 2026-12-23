"""nvdrs_read.py - READ ONLY: the NVIDIA driver's settings database (DRS) through NVAPI, for the question "does the driver
treat the game's process and the bench's process differently?" (audit 341_ C6c). For each exe name given: the application
profile the driver matches it to (or none: the global profile applies) and every setting that profile holds; then the
current global profile and the base profile. With --who 0xID[,0xID..]: which of the database's profiles hold that setting,
by value, and how many of them also hold an SLI predefined mode.

Never calls a Set / Delete / Save function: nothing is written (a session's changes are not persisted without
NvAPI_DRS_SaveSettings, which this file never asks for). Driver and system settings are the maintainer's.

usage: nvdrs_read.py freelancer.exe flbench.exe [--who 0x1095DEF8]
Exit 0; 1 when NVAPI is missing or refuses (no NVIDIA driver, another card). Run with the repository's Python (-I).
"""
import ctypes
import sys

H = ctypes.c_void_p
U = ctypes.c_uint16 * 2048  # NvAPI_UnicodeString


class APP(ctypes.Structure):  # NVDRS_APPLICATION_V1
    _fields_ = [("version", ctypes.c_uint32), ("isPredefined", ctypes.c_uint32), ("appName", U),
                ("userFriendlyName", U), ("launcher", U)]


class PROF(ctypes.Structure):  # NVDRS_PROFILE_V1
    _fields_ = [("version", ctypes.c_uint32), ("profileName", U), ("gpuSupport", ctypes.c_uint32),
                ("isPredefined", ctypes.c_uint32), ("numOfApps", ctypes.c_uint32), ("numOfSettings", ctypes.c_uint32)]


class VAL(ctypes.Union):
    _fields_ = [("u32", ctypes.c_uint32), ("bin", ctypes.c_uint8 * 4100), ("wsz", U)]


class SET(ctypes.Structure):  # NVDRS_SETTING_V1
    _fields_ = [("version", ctypes.c_uint32), ("settingName", U), ("settingId", ctypes.c_uint32),
                ("settingType", ctypes.c_uint32), ("settingLocation", ctypes.c_uint32), ("isCurrentPredefined", ctypes.c_uint32),
                ("isPredefinedValid", ctypes.c_uint32), ("predefined", VAL), ("current", VAL)]


def ver(cls, v):
    return ctypes.sizeof(cls) | (v << 16)


def text(u):
    return ctypes.wstring_at(ctypes.addressof(u))


def main(argv):
    try:
        nv = ctypes.CDLL("nvapi64.dll" if ctypes.sizeof(ctypes.c_void_p) == 8 else "nvapi.dll")
    except OSError as e:
        print(f"no NVAPI here: {e}")
        return 1
    qi = nv.nvapi_QueryInterface
    qi.restype, qi.argtypes = ctypes.c_void_p, [ctypes.c_uint32]

    def fn(iid, *argt):  # NVAPI's interface ids (nvapi_interface.h); a missing one fails closed
        p = qi(iid)
        if not p:
            raise SystemExit(f"NVAPI interface 0x{iid:08X} not found")
        return ctypes.CFUNCTYPE(ctypes.c_int, *argt)(p)

    initialize = fn(0x0150E828)
    create_session = fn(0x0694D52E, ctypes.POINTER(H))
    load_settings = fn(0x375DBD6B, H)
    find_app = fn(0xEEE566B2, H, ctypes.c_wchar_p, ctypes.POINTER(H), ctypes.POINTER(APP))
    get_global = fn(0x617BFF9F, H, ctypes.POINTER(H))
    get_base = fn(0xDA8466A0, H, ctypes.POINTER(H))
    profile_info = fn(0x61CD6FD6, H, H, ctypes.POINTER(PROF))
    enum_settings = fn(0xAE3039DA, H, H, ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint32), ctypes.POINTER(SET))
    get_setting = fn(0x73BF8338, H, H, ctypes.c_uint32, ctypes.POINTER(SET))
    num_profiles = fn(0x1DAE4FBC, H, ctypes.POINTER(ctypes.c_uint32))
    enum_profiles = fn(0xBC371EE0, H, ctypes.c_uint32, ctypes.POINTER(H))
    destroy_session = fn(0xDAD9CFF8, H)

    def ok(r, what):
        if r != 0:
            raise SystemExit(f"{what}: NvAPI status {r}")

    ok(initialize(), "Initialize")
    sess = H()
    ok(create_session(ctypes.byref(sess)), "CreateSession")
    ok(load_settings(sess), "LoadSettings")

    def dump(h, title):
        pi = PROF()
        pi.version = ver(PROF, 1)
        ok(profile_info(sess, h, ctypes.byref(pi)), "GetProfileInfo")
        print(f'== {title}: profile "{text(pi.profileName)}" predefined {pi.isPredefined}, {pi.numOfSettings} settings')
        if not pi.numOfSettings:
            return
        arr = (SET * pi.numOfSettings)()
        for e in arr:
            e.version = ver(SET, 1)
        n = ctypes.c_uint32(pi.numOfSettings)
        ok(enum_settings(sess, h, 0, ctypes.byref(n), arr), "EnumSettings")
        for e in arr[:n.value]:
            cur = f"0x{e.current.u32:08X}" if e.settingType == 0 else repr(text(e.current.wsz)) if e.settingType == 3 else "binary"
            print(f"  0x{e.settingId:08X} = {cur} {'predefined' if e.isCurrentPredefined else 'USER'} {text(e.settingName)!r}")

    who = []
    names = []
    i = 1
    while i < len(argv):
        if argv[i] == "--who" and i + 1 < len(argv):
            who = [int(x, 16) for x in argv[i + 1].split(",") if x]
            i += 2
            continue
        names.append(argv[i])
        i += 1
    for exe in names:
        h, a = H(), APP()
        a.version = ver(APP, 1)
        r = find_app(sess, exe, ctypes.byref(h), ctypes.byref(a))
        if r != 0:
            print(f"== {exe}: no application profile (NvAPI status {r}): the global profile applies")
            continue
        dump(h, f'{exe} (application "{text(a.appName)}")')
    g, b = H(), H()
    ok(get_global(sess, ctypes.byref(g)), "GetCurrentGlobalProfile")
    dump(g, "current global profile")
    ok(get_base(sess, ctypes.byref(b)), "GetBaseProfile")
    dump(b, "base profile")
    for sid in who:
        n = ctypes.c_uint32()
        ok(num_profiles(sess, ctypes.byref(n)), "GetNumProfiles")
        vals, with_sli = {}, 0
        for k in range(n.value):
            h = H()
            if enum_profiles(sess, k, ctypes.byref(h)) != 0:
                continue
            e = SET()
            e.version = ver(SET, 1)
            if get_setting(sess, h, sid, ctypes.byref(e)) != 0 or e.settingLocation != 0:  # 0: the profile's own value
                continue
            e2 = SET()
            e2.version = ver(SET, 1)
            if any(get_setting(sess, h, s, ctypes.byref(e2)) == 0 and e2.settingLocation == 0 for s in (0x1033CEC1, 0x1033CEC2)):
                with_sli += 1  # the profile holds an SLI predefined mode (DX9 / DX10+) too
            pi = PROF()
            pi.version = ver(PROF, 1)
            profile_info(sess, h, ctypes.byref(pi))
            vals.setdefault(e.current.u32, []).append(text(pi.profileName))
        held = sum(len(v) for v in vals.values())
        print(f"== who holds 0x{sid:08X}: {held} of {n.value} profiles, {with_sli} of them with an SLI predefined mode")
        for v, ps in sorted(vals.items(), key=lambda kv: -len(kv[1]))[:5]:
            print(f"  0x{v:08X}: {len(ps)}, e.g. {ps[:6]}")
    destroy_session(sess)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
