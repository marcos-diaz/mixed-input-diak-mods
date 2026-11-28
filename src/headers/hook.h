#pragma once

#include <cstddef>
#include <cstdint>

namespace mod::hook {

/// Return true if the current host process executable filename matches `exeName` (case-insensitive).
bool IsHostExecutable(const wchar_t* exeName);

/// Locate the `.text` section range of the host executable.
bool GetTextSection(uint8_t** outStart, size_t* outSize);

/// Scan `[start, start + size)` for exact byte pattern `pat` of length `patLen`.
uint8_t* FindPattern(uint8_t* start, size_t size, const uint8_t* pat, size_t patLen);

/// Install an x64 absolute trampoline hook overwriting `patchLen` bytes (>= 14) at `target`.
bool InstallInlineHook(uint8_t* target, size_t patchLen, void* detour, void** outTrampoline);

} // namespace mod::hook
