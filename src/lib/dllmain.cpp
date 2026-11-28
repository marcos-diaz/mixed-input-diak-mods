// Generic proxy DLL entry point.
// Shared core modules (reused across every game build):
//   - lib/hook.cpp         : Generic x64 PE scan and inline trampoline patching
//   - lib/directInput.cpp  : Generic DirectInput8 thumbstick polling & XInput filtering
// Per-proxy forwarding module (selected per game in Makefile):
//   - lib/proxyVersion.cpp + lib/version.def : forwards all 17 System32\version.dll exports
//   - lib/proxyDinput8.cpp + lib/dinput8.def : forwards all 6 System32\dinput8.dll exports
// Per-game module (linked one per build/<game>/<proxy>.dll):
//   - <game_name>.cpp implementing mod::game::Install()

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN

#include "../headers/game.h"

#include <windows.h>

// Standard DLL entry point invoked by the Windows loader when the proxy DLL loads.
// On DLL_PROCESS_ATTACH, disables unnecessary per-thread notifications and calls
// `mod::game::Install()` to patch the target game's input function.
// Always returns TRUE so the host process starts normally even if hooking fails.
BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
        mod::game::Install();
    }
    return TRUE;
}
