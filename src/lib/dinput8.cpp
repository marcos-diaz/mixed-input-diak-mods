// Transparent x86_64 forwarding stubs & lazy loader for all 6 Windows System32\dinput8.dll exports.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <cwchar>

namespace {

constexpr const char* kExportNames[6] = {
    "DirectInput8Create",
    "DllCanUnloadNow",
    "DllGetClassObject",
    "DllRegisterServer",
    "DllUnregisterServer",
    "GetdfDIJoystick"
};

volatile LONG g_realInitState = 0; // 0 = uninit, 1 = initializing, 2 = ready

} // namespace

extern "C" {

void* g_realDInput8Procs[6] = {};

// Thread-safely loads the real Windows System32\dinput8.dll once on first use.
void InitRealDInput8(void) {
    while (true) {
        if (g_realInitState == 2) return;
        if (InterlockedCompareExchange(&g_realInitState, 1, 0) == 0) break;
        YieldProcessor();
    }

    wchar_t sysDir[MAX_PATH] = {};
    const UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
    if (len > 0 && len + 13 < MAX_PATH) {
        std::wcscat(sysDir, L"\\dinput8.dll");
        HMODULE hReal = LoadLibraryW(sysDir);
        if (hReal) {
            for (int i = 0; i < 6; ++i) {
                g_realDInput8Procs[i] = reinterpret_cast<void*>(GetProcAddress(hReal, kExportNames[i]));
            }
        }
    }

    InterlockedExchange(&g_realInitState, 2);
}

} // extern "C"

// Emits an x86-64 forwarding stub for one System32\dinput8.dll export.
// On the fast path, tail-jumps directly to the cached target in `g_realDInput8Procs`.
// On first call, spills the four register arguments (rcx/rdx/r8/r9), invokes
// `InitRealDInput8`, restores the registers, and jumps to the resolved export (or returns 0).
#define DINPUT8_PROXY_STUB(byteOffset, name)                     \
    __asm__(                                                     \
        ".text\n"                                                \
        ".globl " #name "\n"                                     \
        ".def " #name "; .scl 2; .type 32; .endef\n"             \
        #name ":\n"                                              \
        "    movq g_realDInput8Procs+" #byteOffset "(%rip), %rax\n" \
        "    testq %rax, %rax\n"                                 \
        "    jz 1f\n"                                            \
        "    jmp *%rax\n"                                        \
        "1:\n"                                                   \
        "    subq $0x28, %rsp\n"                                 \
        "    movq %rcx, 0x30(%rsp)\n"                            \
        "    movq %rdx, 0x38(%rsp)\n"                            \
        "    movq %r8,  0x40(%rsp)\n"                            \
        "    movq %r9,  0x48(%rsp)\n"                            \
        "    call InitRealDInput8\n"                             \
        "    movq 0x30(%rsp), %rcx\n"                            \
        "    movq 0x38(%rsp), %rdx\n"                            \
        "    movq 0x40(%rsp), %r8\n"                             \
        "    movq 0x48(%rsp), %r9\n"                             \
        "    addq $0x28, %rsp\n"                                 \
        "    movq g_realDInput8Procs+" #byteOffset "(%rip), %rax\n" \
        "    testq %rax, %rax\n"                                 \
        "    jz 2f\n"                                            \
        "    jmp *%rax\n"                                        \
        "2:\n"                                                   \
        "    xorl %eax, %eax\n"                                  \
        "    ret\n"                                              \
    );

DINPUT8_PROXY_STUB(0,  DirectInput8Create)
DINPUT8_PROXY_STUB(8,  DllCanUnloadNow)
DINPUT8_PROXY_STUB(16, DllGetClassObject)
DINPUT8_PROXY_STUB(24, DllRegisterServer)
DINPUT8_PROXY_STUB(32, DllUnregisterServer)
DINPUT8_PROXY_STUB(40, GetdfDIJoystick)
