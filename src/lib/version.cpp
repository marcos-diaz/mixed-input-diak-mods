// Transparent x86_64 forwarding stubs & lazy loader for all 17 Windows System32\version.dll exports.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <cwchar>

namespace {

constexpr const char* kExportNames[17] = {
    "GetFileVersionInfoA",
    "GetFileVersionInfoByHandle",
    "GetFileVersionInfoExA",
    "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA",
    "GetFileVersionInfoSizeExA",
    "GetFileVersionInfoSizeExW",
    "GetFileVersionInfoSizeW",
    "GetFileVersionInfoW",
    "VerFindFileA",
    "VerFindFileW",
    "VerInstallFileA",
    "VerInstallFileW",
    "VerLanguageNameA",
    "VerLanguageNameW",
    "VerQueryValueA",
    "VerQueryValueW"
};

volatile LONG g_realInitState = 0; // 0 = uninit, 1 = initializing, 2 = ready

} // namespace

extern "C" {

void* g_realVersionProcs[17] = {};

// Thread-safely loads the real Windows System32\version.dll once on first use.
void InitRealVersion(void) {
    while (true) {
        if (g_realInitState == 2) return;
        if (InterlockedCompareExchange(&g_realInitState, 1, 0) == 0) break;
        YieldProcessor();
    }

    wchar_t sysDir[MAX_PATH] = {};
    const UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
    if (len > 0 && len + 13 < MAX_PATH) {
        std::wcscat(sysDir, L"\\version.dll");
        HMODULE hReal = LoadLibraryW(sysDir);
        if (hReal) {
            for (int i = 0; i < 17; ++i) {
                g_realVersionProcs[i] = reinterpret_cast<void*>(GetProcAddress(hReal, kExportNames[i]));
            }
        }
    }

    InterlockedExchange(&g_realInitState, 2);
}

} // extern "C"

// Emits an x86-64 forwarding stub for one System32\version.dll export.
// On the fast path, tail-jumps directly to the cached target in `g_realVersionProcs`.
// On first call, spills the four register arguments (rcx/rdx/r8/r9), invokes
// `InitRealVersion`, restores the registers, and jumps to the resolved export (or returns 0).
#define VERSION_PROXY_STUB(byteOffset, name)                     \
    __asm__(                                                     \
        ".text\n"                                                \
        ".globl " #name "\n"                                     \
        ".def " #name "; .scl 2; .type 32; .endef\n"             \
        #name ":\n"                                              \
        "    movq g_realVersionProcs+" #byteOffset "(%rip), %rax\n" \
        "    testq %rax, %rax\n"                                 \
        "    jz 1f\n"                                            \
        "    jmp *%rax\n"                                        \
        "1:\n"                                                   \
        "    subq $0x28, %rsp\n"                                 \
        "    movq %rcx, 0x30(%rsp)\n"                            \
        "    movq %rdx, 0x38(%rsp)\n"                            \
        "    movq %r8,  0x40(%rsp)\n"                            \
        "    movq %r9,  0x48(%rsp)\n"                            \
        "    call InitRealVersion\n"                             \
        "    movq 0x30(%rsp), %rcx\n"                            \
        "    movq 0x38(%rsp), %rdx\n"                            \
        "    movq 0x40(%rsp), %r8\n"                             \
        "    movq 0x48(%rsp), %r9\n"                             \
        "    addq $0x28, %rsp\n"                                 \
        "    movq g_realVersionProcs+" #byteOffset "(%rip), %rax\n" \
        "    testq %rax, %rax\n"                                 \
        "    jz 2f\n"                                            \
        "    jmp *%rax\n"                                        \
        "2:\n"                                                   \
        "    xorl %eax, %eax\n"                                  \
        "    ret\n"                                              \
    );

VERSION_PROXY_STUB(0,   GetFileVersionInfoA)
VERSION_PROXY_STUB(8,   GetFileVersionInfoByHandle)
VERSION_PROXY_STUB(16,  GetFileVersionInfoExA)
VERSION_PROXY_STUB(24,  GetFileVersionInfoExW)
VERSION_PROXY_STUB(32,  GetFileVersionInfoSizeA)
VERSION_PROXY_STUB(40,  GetFileVersionInfoSizeExA)
VERSION_PROXY_STUB(48,  GetFileVersionInfoSizeExW)
VERSION_PROXY_STUB(56,  GetFileVersionInfoSizeW)
VERSION_PROXY_STUB(64,  GetFileVersionInfoW)
VERSION_PROXY_STUB(72,  VerFindFileA)
VERSION_PROXY_STUB(80,  VerFindFileW)
VERSION_PROXY_STUB(88,  VerInstallFileA)
VERSION_PROXY_STUB(96,  VerInstallFileW)
VERSION_PROXY_STUB(104, VerLanguageNameA)
VERSION_PROXY_STUB(112, VerLanguageNameW)
VERSION_PROXY_STUB(120, VerQueryValueA)
VERSION_PROXY_STUB(128, VerQueryValueW)
