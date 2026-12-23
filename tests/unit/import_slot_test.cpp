// hk::ImportSlot (core\hook.cpp) over made-up module images: it finds a by-name import in a sound table, and a table that
// points outside its image or into memory that is not there gives null, never a fault (3 Dec 2026, lane dgvcrash: dgVoodoo's
// d3d8.dll has such a table; the focus guard's walk over every module read it and a background test start died).
#include "hook.h"

#include "test.h"

namespace
{
const DWORD kSize = 0x1000; // the image's declared size (SizeOfImage); one committed page, the rest of the reservation is not

struct Fake
{
    u8* base = nullptr;
    Fake()
    {
        base = static_cast<u8*>(VirtualAlloc(nullptr, 0x10000, MEM_RESERVE, PAGE_NOACCESS));
        if (base)
            VirtualAlloc(base, kSize, MEM_COMMIT, PAGE_READWRITE);
    }
    ~Fake()
    {
        if (base)
            VirtualFree(base, 0, MEM_RELEASE);
    }
    template <class T> T* At(DWORD rva) { return reinterpret_cast<T*>(base + rva); }
    HMODULE Module() const { return reinterpret_cast<HMODULE>(base); }
    IMAGE_NT_HEADERS32* Nt() { return At<IMAGE_NT_HEADERS32>(0x40); }
    IMAGE_IMPORT_DESCRIPTOR* Desc() { return At<IMAGE_IMPORT_DESCRIPTOR>(0x200); }
    IMAGE_THUNK_DATA32* Names() { return At<IMAGE_THUNK_DATA32>(0x300); }
    IMAGE_THUNK_DATA32* Iat() { return At<IMAGE_THUNK_DATA32>(0x340); }

    // A sound image: user32.dll imported, an ordinal first (skipped), then ShowWindow by name.
    void Sound()
    {
        memset(base, 0, kSize);
        At<IMAGE_DOS_HEADER>(0)->e_magic = IMAGE_DOS_SIGNATURE;
        At<IMAGE_DOS_HEADER>(0)->e_lfanew = 0x40;
        IMAGE_NT_HEADERS32* nt = Nt();
        nt->Signature = IMAGE_NT_SIGNATURE;
        nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR32_MAGIC;
        nt->OptionalHeader.SizeOfImage = kSize;
        nt->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT] = {0x200, 2 * sizeof(IMAGE_IMPORT_DESCRIPTOR)};
        Desc()->OriginalFirstThunk = 0x300;
        Desc()->Name = 0x280;
        Desc()->FirstThunk = 0x340;
        strcpy_s(At<char>(0x280), 32, "user32.dll");
        Names()[0].u1.Ordinal = IMAGE_ORDINAL_FLAG32 | 7;
        Names()[1].u1.AddressOfData = 0x380;
        Iat()[0].u1.Function = 0x11111111;
        Iat()[1].u1.Function = 0x22222222;
        strcpy_s(reinterpret_cast<char*>(At<IMAGE_IMPORT_BY_NAME>(0x380)->Name), 32, "ShowWindow");
    }
};
} // namespace

void Test_import_slot()
{
    Fake f;
    CHECK(f.base != nullptr);
    if (!f.base)
        return;

    // the sound table: found (any case of the DLL's name), the slot is the IAT entry beside the name; absent names are null
    f.Sound();
    CHECK(hk::ImportSlot(f.Module(), "USER32.dll", "ShowWindow") == reinterpret_cast<void**>(&f.Iat()[1].u1.Function));
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "SetWindowPos") == nullptr);
    CHECK(hk::ImportSlot(f.Module(), "kernel32.dll", "ShowWindow") == nullptr);
    CHECK(hk::ImportSlot(nullptr, "user32.dll", "ShowWindow") == nullptr);

    // a DLL name far outside the image (dgVoodoo's d3d8.dll: a read at 0xEF27B3D2)
    f.Sound();
    f.Desc()->Name = 0xEF27B000;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);

    // the descriptor array runs past the image's end
    f.Sound();
    f.Nt()->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress = kSize - 8;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);

    // the name thunks, the IAT or an import-by-name outside
    f.Sound();
    f.Desc()->OriginalFirstThunk = kSize - 2;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);
    f.Sound();
    f.Desc()->FirstThunk = 0x7FFF0000;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);
    f.Sound();
    f.Names()[1].u1.AddressOfData = 0x7FFFF000;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);

    // not a PE image at all
    f.Sound();
    f.At<IMAGE_DOS_HEADER>(0)->e_lfanew = 0x7FFFFFF0;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);
    f.Sound();
    f.Nt()->Signature = 0;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);

    // inside the declared size but not committed: the read faults and is caught (SizeOfImage lies)
    f.Sound();
    f.Nt()->OptionalHeader.SizeOfImage = 0x10000;
    f.Desc()->Name = 0x3000;
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") == nullptr);

    // and the sound table still works after all of them (nothing cached)
    f.Sound();
    CHECK(hk::ImportSlot(f.Module(), "user32.dll", "ShowWindow") != nullptr);
}
