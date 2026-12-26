#pragma once
#include <3ds.h>
#include <cstdint>

namespace mkw {
// libctru2.7 maps the HID block read-only and dereferences it unconditionally
// in hidScanInput/hidGyroRead. Dump83 faults at shared+0x10 after that page
// became unmapped. Keep the existing mapping/handle ownership with libctru.
inline bool scanInput() {
    constexpr u32 HidBytes = 0x2b0;
    const auto address = static_cast<u32>(reinterpret_cast<std::uintptr_t>(hidSharedMem));
    MemInfo region{};
    PageInfo page{};
    const auto readable = [&]() {
        return region.state == MEMSTATE_SHARED && (region.perm & MEMPERM_READ) &&
               region.base_addr <= address && region.size >= HidBytes &&
               address - region.base_addr <= region.size - HidBytes;
    };
    if (address < 0x10000000 || address >= 0x14000000 || (address & 0xfff) ||
        R_FAILED(svcQueryMemory(&region, &page, address))) {
        gspWaitForVBlank();
        return false;
    }
    if (!readable()) {
        // Never replace another mapping or release service handles here.
        // Retry only our now-free address with libctru's original permissions.
        if (region.state != MEMSTATE_FREE || !hidMemHandle ||
            R_FAILED(svcMapMemoryBlock(hidMemHandle, address, MEMPERM_READ, MEMPERM_DONTCARE)) ||
            R_FAILED(svcQueryMemory(&region, &page, address)) || !readable()) {
            gspWaitForVBlank();
            return false;
        }
    }
    hidScanInput();
    return true;
}
}
