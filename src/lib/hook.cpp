// Reusable x64 PE `.text` scanning and inline trampoline hooking.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN

#include "../headers/hook.h"

#include <windows.h>
#include <cstring>
#include <cwchar>

namespace mod::hook {

// Checks whether the current process executable matches `exeName`.
// Queries the full module path with GetModuleFileNameW, extracts the filename
// after the final backslash, and compares it case-insensitively so the proxy
// DLL only installs game-specific hooks inside the intended executable.
bool IsHostExecutable(const wchar_t* exeName) {
    if (!exeName) return false;

    wchar_t path[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;

    const wchar_t* slash = std::wcsrchr(path, L'\\');
    return _wcsicmp(slash ? slash + 1 : path, exeName) == 0;
}

// Locates the executable `.text` section of the main host process image.
// Validates the DOS ("MZ") and PE64 ("PE\0\0") headers from the base module,
// then walks the section table to output the in-memory start pointer and
// virtual byte size used as the bounds for signature scanning.
bool GetTextSection(uint8_t** outStart, size_t* outSize) {
    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    if (!base) return false;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 5) == 0 && sec[i].Misc.VirtualSize != 0) {
            *outStart = base + sec[i].VirtualAddress;
            *outSize = sec[i].Misc.VirtualSize;
            return true;
        }
    }
    return false;
}

// Searches `[start, start + size)` for the first exact match of `pat`.
// Performs a straightforward byte-by-byte linear scan via `std::memcmp` and
// returns a pointer to the matched address, or `nullptr` if the inputs are
// invalid or the signature does not appear in the scanned memory region.
uint8_t* FindPattern(uint8_t* start, size_t size, const uint8_t* pat, size_t patLen) {
    if (!start || !pat || patLen == 0 || size < patLen) return nullptr;

    for (size_t i = 0; i <= size - patLen; ++i) {
        if (std::memcmp(start + i, pat, patLen) == 0) return start + i;
    }
    return nullptr;
}

// Installs an x64 inline trampoline hook at `target` redirecting to `detour`.
// Allocates RWX trampoline memory containing the original `patchLen` prologue
// bytes followed by an absolute jump back to `target + patchLen`, then patches
// `target` with a 14-byte `jmp [rip+0]` (+ NOPs) and flushes the instruction cache.
bool InstallInlineHook(uint8_t* target, size_t patchLen, void* detour, void** outTrampoline) {
    if (!target || !detour || !outTrampoline || patchLen < 14 || patchLen > 48) return false;

    auto* tramp = static_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!tramp) return false;

    auto writeAbsJmp = [](uint8_t* dst, const void* addr) {
        dst[0] = 0xFF;
        dst[1] = 0x25;
        std::memset(dst + 2, 0, 4);
        const uint64_t a = reinterpret_cast<uint64_t>(addr);
        std::memcpy(dst + 6, &a, sizeof(a));
    };

    std::memcpy(tramp, target, patchLen);
    writeAbsJmp(tramp + patchLen, target + patchLen);

    DWORD oldProt = 0;
    if (!VirtualProtect(target, patchLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        return false;
    }

    writeAbsJmp(target, detour);
    if (patchLen > 14) {
        std::memset(target + 14, 0x90, patchLen - 14);
    }

    DWORD unusedProt = 0;
    VirtualProtect(target, patchLen, oldProt, &unusedProt);
    FlushInstructionCache(GetCurrentProcess(), target, patchLen);

    *outTrampoline = tramp;
    return true;
}

} // namespace mod::hook
