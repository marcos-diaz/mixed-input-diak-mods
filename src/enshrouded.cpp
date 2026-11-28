// Enshrouded (enshrouded.exe) MKB movement-stick input hook.
// Hooks FUN_140245540 and injects DirectInput left-stick X/Y floats into the
// returned packed Vec2f without switching the game out of KeyboardMouse mode.

#include "headers/game.h"
#include "headers/directInput.h"
#include "headers/hook.h"

#include <cstdint>
#include <cstring>

namespace mod::game {
namespace {

// Return value is a packed Vec2f in RAX: low 32 bits = X (+Right), high 32 bits = Y (+Forward).
using MoveStickFn = uint64_t(__fastcall*)(
    uint8_t* outInputMode,
    void* inputMapper,
    void* motionConfig,
    int64_t deltaTimeNs,
    uint8_t flag25);

MoveStickFn g_origMoveStick = nullptr;

// Unique 31-byte prologue of FUN_140245540 in enshrouded.exe (.text RVA 0x245540).
// First 4 instructions (15 bytes) contain no RIP-relative operands:
//   48 8B C4           mov rax, rsp
//   48 89 58 10        mov [rax+0x10], rbx
//   48 89 70 18        mov [rax+0x18], rsi
//   48 89 78 20        mov [rax+0x20], rdi
constexpr uint8_t kMoveStickSig[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48,
    0x89, 0x70, 0x18, 0x48, 0x89, 0x78, 0x20, 0x41,
    0x56, 0x48, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00,
    0x0F, 0x29, 0x70, 0xE8, 0x49, 0x8B, 0xD9
};

// Detour for Enshrouded's movement-stick evaluator (FUN_140245540).
// Calls the original function first so keyboard/mouse state and InputMode stay intact,
// then polls the DirectInput left stick and returns packed `(stickX, stickY)` floats
// (with `*outInputMode = 0`) whenever stick deflection is non-zero.
uint64_t __fastcall HookMoveStick(
    uint8_t* outInputMode,
    void* inputMapper,
    void* motionConfig,
    int64_t deltaTimeNs,
    uint8_t flag25) {
    uint64_t ret = g_origMoveStick(outInputMode, inputMapper, motionConfig, deltaTimeNs, flag25);

    float stickX = 0.0f, stickY = 0.0f;
    if (directinput::PollLeftStick(stickX, stickY)) {
        if (outInputMode) {
            *outInputMode = 0;
        }
        const float xy[2] = { stickX, stickY };
        std::memcpy(&ret, xy, sizeof(ret));
    }

    return ret;
}

} // namespace

// Installs the Enshrouded MKB movement-stick hook during DLL startup.
// Verifies the host executable is `enshrouded.exe`, locates its `.text` section,
// scans for the unique 31-byte prologue of FUN_140245540, and installs a 15-byte
// inline trampoline detouring execution to `HookMoveStick`.
bool Install() {
    if (!hook::IsHostExecutable(L"enshrouded.exe")) {
        return false;
    }

    uint8_t* textStart = nullptr;
    size_t textSize = 0;
    if (!hook::GetTextSection(&textStart, &textSize)) {
        return false;
    }

    uint8_t* target = hook::FindPattern(textStart, textSize, kMoveStickSig, sizeof(kMoveStickSig));
    if (!target) {
        return false;
    }

    void* tramp = nullptr;
    if (!hook::InstallInlineHook(target, 15, reinterpret_cast<void*>(&HookMoveStick), &tramp)) {
        return false;
    }

    g_origMoveStick = reinterpret_cast<MoveStickFn>(tramp);
    return true;
}

} // namespace mod::game
