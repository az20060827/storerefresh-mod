// storerefresh.dll - Insaniquarium / 怪怪水族箱  STORE REFRESH MOD
// ============================================================================
// A "refresh the Fish Emporium" button: pay 100 shells, the store re-rolls
// every slot (sold-out flags included) on the spot.
//
// HOW IT WORKS  (all addresses measured on the live exes, 2026-11-21)
//
// WinFishApp fields (thiscall ecx = app):
//   CN : mBoard 0x830  mStoreScreen 0x930  mCurrentProfile 0x9D8
//   EN : mBoard 0x730  mStoreScreen 0x810  mCurrentProfile 0x8B8
//   both: WidgetManager* at app+0x320;  UserProfile::mShells at +0x48
//
// v1.2 NOTE: there are TWO store screens in the real game.  The class at
// ctor CN 0x48C8C0 / EN 0x52DAD0 (vtable CN 0x68229C / EN 0x5A1FC4, object
// 0x1A4/0x18C, stored at app+0x938/0x818 by SwitchToStoreScreen CN
// 0x4B5910 / EN 0x54BF60) is NOT the virtual-tank Fish Emporium -- on the
// live CN exe that slot stayed NULL while the mermaid store was on screen.
// The VT store is a second, bigger class:
//   ctor          CN 0x487880 (prologue 55 8B EC 6A FF)  EN 0x52B2D0
//   vtable        CN 0x682004                            EN 0x5A1654
//   mApp          CN +0xA4                               EN +0x8C
//   object size   CN 0xCC8                               EN 0xBB0
//   app slot      CN 0x930 (`mov [esi+0x930],eax` @0x4B56D7)
//                 EN 0x810 (`mov [esi+0x810],eax` @0x54BD27)
//   stored by     CN SwitchToStoreScreen 0x4B5650        EN 0x54BCA0
//   (identified live: the only 640x480 screen alive with the mermaid store
//    open lived in app+0x930; ctor writes layout consts 192/111 from the
//    decompiled StoreScreen source)
//
// The refresh itself is ONE game function -- VT StoreScreen::
// InitializeStoreButtons(int theSeed), thiscall (seed on stack):
//   CN 0x48FE40   (vtbl[20] AddedToManager -> `push 0; call` @0x48FF35)
//   EN 0x52FEA0   (same structure)
// Its address is DISCOVERED AT RUNTIME from the live object's own vtable,
// no hard-coded VA: WM(app+0x320) -> vtable+0xC AddWidget -> its virtual
// call slots -> AddedToManager of the live store class -> push0+call
// target -> validated by ShapeOk (reads mCurrentProfile).  Verified body:
// RNG reseed (profile+0x98 + mDaysSinceLastRun + seed), UpdateStoreData
// (clears mStoreScreenBought[8] on seed change), then refills all 8 slots
// from profile flags.  It never touches AddWidget, so re-invoking it on a
// live store cannot duplicate widgets.
//
// STORE OPEN/CLOSE DETECTION (v1.1): the runtime [app+mStoreScreen] read
// proved unreliable on the live CN build (stayed 0 while the store was on
// screen), so the primary signal is now a pair of 5-byte trampoline
// detours, same technique BetterVirtualTank already uses on this exe:
//   StoreScreen::StoreScreen(app)     CN 0x48C8C0 / EN 0x52DAD0
//       -> captures ecx (this) into g_storeLive
//   WinFishApp::RemoveStoreScreen()   CN 0x4B4E70 / EN 0x54B4C0
//       -> clears g_storeLive
// Both prologues are exactly 5 bytes with no relative references
// (55 8B EC 6A FF / 56 6A FF 8B F1) and are byte-verified before patching.
// The offset read stays as a fallback and is logged on every visibility
// change so a disagreement shows up in the log immediately.
//
// The refresh itself is ONE game function:
//   StoreScreen::InitializeStoreButtons(int theSeed)  -- thiscall
// It rebuilds every product slot and, because UserProfile::UpdateStoreData
// clears the mStoreScreenBought[] flags whenever the seed differs, a NEW
// seed re-rolls the whole store including "SOLD" slots.  No game patching.
//
// Its address is DISCOVERED AT RUNTIME, no hard-coded VA:
//   app+0x320 -> WidgetManager;  its vtable+0xC = WidgetManager::AddWidget
//   (both builds: `mov eax,[ecx]; mov eax,[eax+0xC]; push widget; call eax`
//    inside SwitchToStoreScreen).  AddWidget virtually calls
//   widget->AddedToManager(this); scanning AddWidget's bytes for
//   `call dword ptr [reg+disp]` yields the vtable slot of AddedToManager,
//   and StoreScreen::AddedToManager contains `push 0` + `call
//   InitializeStoreButtons`.  So: slot -> vtable -> candidate fn -> the call.
//
// THREADING: game functions are only ever touched on the game's main
// thread.  The button thread PostMessage()s the game window; a
// WH_GETMESSAGE hook installed on the game thread performs the refresh
// inside the game's own message pump.  No window subclassing at all --
// this mod coexists with BetterVirtualTank (which subclasses the game
// window) without the USER32 crash two subclassors once produced.
// ============================================================================
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include "storebtn_dib.h" // game-style purple pill plate (normal/hover/pressed)
#include "shell_dib.h"   // the game's own images/storeshell.gif (golden shell)
// button plates cut from the game's DialogButton2.gif (purple pill):
// g_btnNormal / g_btnHover (gold recolour) / g_btnPress (darkened)

// TransparentBlt lives in msimg32; resolve dynamically, no import lib needed
typedef BOOL(WINAPI *TB_t)(HDC, int, int, int, int, HDC, int, int, int, int, UINT);
typedef BOOL(WINAPI *GF_t)(HDC, void*, ULONG, void*, ULONG, ULONG);
static TB_t pTB = 0;
static GF_t pGF = 0;
static void InitTB(void) {
    HMODULE m = GetModuleHandleA("msimg32.dll");
    if (!m) m = LoadLibraryA("msimg32.dll");
    if (m) {
        pTB = (TB_t)GetProcAddress(m, "TransparentBlt");
        pGF = (GF_t)GetProcAddress(m, "GradientFill");
    }
}

// ---------------- log ----------------
static char g_logpath[MAX_PATH];
static void LOG(const char* fmt, ...) {
    char buf[1024];
    SYSTEMTIME st; GetLocalTime(&st);
    int n = _snprintf_s(buf, sizeof(buf), _TRUNCATE,
                        "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute,
                        st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt);
    vsnprintf_s(buf + n, sizeof(buf) - n, _TRUNCATE, fmt, ap); va_end(ap);
    HANDLE f = CreateFileA(g_logpath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        SetFilePointer(f, 0, NULL, FILE_END);
        DWORD w; WriteFile(f, buf, (DWORD)strlen(buf), &w, NULL); CloseHandle(f);
    }
}
static void OpenLog(void) {
    char dir[MAX_PATH], base[MAX_PATH];
    GetModuleFileNameA(NULL, base, MAX_PATH);
    char* s = strrchr(base, '\\'); if (s) *(s + 1) = 0;
    strcpy_s(dir, MAX_PATH, base); strcat_s(dir, MAX_PATH, "logs");
    CreateDirectoryA(dir, NULL);
    strcpy_s(g_logpath, MAX_PATH, dir); strcat_s(g_logpath, MAX_PATH, "\\storerefresh_1.txt");
}

// ---------------- safe memory ----------------
static BOOL SRead32(DWORD a, DWORD* o) {
    __try { *o = *(volatile DWORD*)a; return TRUE; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return FALSE; }
}
static DWORD g_imgBase = 0, g_imgSize = 0;
static BOOL InImg(DWORD p) {
    return p >= g_imgBase + 0x1000 && p < g_imgBase + g_imgSize;
}
static BOOL HeapPtr(DWORD p) {
    return p >= 0x10000 && p < 0x7FFF0000 && !InImg(p);
}
static BOOL MemReadable(const void* p, SIZE_T len) {
    if (!p || (DWORD)p < 0x10000) return FALSE;
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery(p, &mi, sizeof(mi)) != sizeof(mi)) return FALSE;
    if (mi.State != MEM_COMMIT) return FALSE;
    if (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return FALSE;
    DWORD end = (DWORD)p + (DWORD)len;
    DWORD regEnd = (DWORD)mi.BaseAddress + (DWORD)mi.RegionSize;
    return end <= regEnd;
}

// ---------------- version / offsets ----------------
static int   g_en = -1;              // -1 unknown, 0 CN, 1 EN
static DWORD g_offStore = 0;         // WinFishApp::mStoreScreen
static DWORD g_offProf  = 0;         // WinFishApp::mCurrentProfile
static DWORD g_ssMApp   = 0;         // StoreScreen::mApp offset
static DWORD g_ssSize   = 0;         // StoreScreen object size (for scans)
static DWORD g_offBoard = 0;         // WinFishApp::mBoard
static DWORD g_offTitle = 0;         // WinFishApp::mTitleScreen
static DWORD g_ctorVa  = 0;          // StoreScreen::StoreScreen
static DWORD g_rmVa    = 0;          // WinFishApp::RemoveStoreScreen
static DWORD g_updVa   = 0;          // StoreScreen::Update (vtbl[22], per-frame)
static BYTE  g_updExp[5] = {0};      // its first five bytes (prologue check)
static int   g_updCopy = 0;          // trampoline copy length (instr boundary)
static DWORD g_updTramp = 0;
static DWORD g_updThis = 0;          // ecx captured by UpdStub
static void  StoreUpdTick(void);     // fwd: defined after DoRefresh
static DWORD g_vtVtRva = 0;          // VT StoreScreen vtable RVA (image-relative)
static DWORD g_isbVa   = 0;          // VT StoreScreen::InitializeStoreButtons
static DWORD g_addShVa = 0;          // UserProfile::AddShells (thiscall)
static const int REFRESH_COST = 100;

// CN defaults first: the static-slot probe validates with them.
static void SetCN(void) {
    g_en = 0;
    g_offStore = 0x930; g_offProf = 0x9D8;
    g_ssMApp = 0xA4;    g_ssSize = 0xCC8;
    g_offBoard = 0x830; g_offTitle = 0x834;
    g_ctorVa = 0x487880; g_rmVa = 0x4B4E70;
    g_vtVtRva = 0x282004;               // vtable CN 0x682004 - 0x400000
    g_isbVa = 0x48FE40;                 // vtbl[20] AddedToManager -> push0+call
    g_addShVa = 0x431F70;               // add [ecx+0x48], clamp 0..9999999
    g_updVa = 0x464F50;                 // vtbl[22] StoreScreen::Update (per frame)
    // 56 | 8B F1 | FF 8E E4 02 00 00   push esi; mov esi,ecx; dec [esi+0x2E4]
    memcpy(g_updExp, "\x56\x8B\xF1\xFF\x8E", 5); g_updCopy = 9;
    LOG("version: Chinese build (static app slot)\n");
}
static void SetEN(void) {
    g_en = 1;
    g_offStore = 0x810; g_offProf = 0x8B8;
    g_ssMApp = 0x8C;    g_ssSize = 0xBB0;
    g_offBoard = 0x730; g_offTitle = 0x734;
    g_ctorVa = 0x52B2D0; g_rmVa = 0x54B4C0;
    g_vtVtRva = 0x1A1654;               // vtable EN 0x5A1654 - 0x400000
    g_isbVa = 0x52FEA0;                 // same structure, verified offline
    g_addShVa = 0x501200;
    g_updVa = 0x51A1B0;                 // vtbl[22] StoreScreen::Update (per frame)
    // 56 | 8B F1 | 83 86 CC 01 00 00 FF   push esi; mov esi,ecx; add [esi+0x1CC],-1
    memcpy(g_updExp, "\x56\x8B\xF1\x83\x86", 5); g_updCopy = 10;
    LOG("version: English build (.data scan)\n");
}

// ---------------- app pointer acquisition ----------------
// IMPORTANT (v1.15): the EN build has NO global app slot.  The decompiled
// source (Window.cpp) shows `Sexy::WinFishApp app;` as a STACK LOCAL of
// main() -- every .data scan only ever finds table garbage (the root cause
// of the EN refresh failure and the loader's mb=ffffffff logs).  Instead the
// app is taken from the game's own hand-off: the VT Store ctor stores
// WinFishApp* at this+0x8C (verified: `mov [esi+0x8C],eax` @0x52B333, EN) and
// our ctor/Update trampolines hand us the live store object.  CN keeps its
// fixed .data slot probe, which does work there.
static DWORD g_appSlot = 0;          // CN only: address of the gSexyAppBase slot
static DWORD g_app = 0;

static BOOL AppLooksValidCN(DWORD p) {          // title-menu state check
    if (!HeapPtr(p)) return FALSE;
    DWORD vt, mb, ts;
    if (!SRead32(p, &vt) || !InImg(vt)) return FALSE;
    if (!SRead32(p + g_offBoard, &mb) || mb != 0) return FALSE;
    if (!SRead32(p + g_offTitle, &ts) || !HeapPtr(ts)) return FALSE;
    return TRUE;
}
// EN: app must have an in-image vtable and a live WidgetManager at +0x320
static BOOL AppLooksValidEN(DWORD p) {
    if (!HeapPtr(p)) return FALSE;
    DWORD vt, wm, wmv;
    if (!SRead32(p, &vt) || !InImg(vt)) return FALSE;
    if (!SRead32(p + 0x320, &wm) || !HeapPtr(wm)) return FALSE;
    if (!SRead32(wm, &wmv) || !InImg(wmv)) return FALSE;
    return TRUE;
}

static BOOL FindAppCN(void) {
    DWORD slot = g_imgBase + (0x71A65C - 0x400000);
    for (int i = 0; i < 40; i++) {             // ~6 s at startup
        DWORD p1 = 0, p2 = 0;
        if (SRead32(slot, &p1) && AppLooksValidCN(p1)) {
            Sleep(150);
            SRead32(slot, &p2);
            if (p2 == p1 && AppLooksValidCN(p2)) {
                g_appSlot = slot; g_app = p1;
                LOG("app: CN slot %08X app %08X\n", slot, p1);
                return TRUE;
            }
        }
        Sleep(150);
    }
    return FALSE;
}

static BOOL StoreValid(DWORD p);        // fwd: defined with the store hooks
static volatile DWORD g_storeLive = 0;  // live StoreScreen*, 0 = closed
                                        // (captured by the ctor/Update stubs)

// fish refresh persistence (2026-11-21): the store does NOT store its rolled
// fish -- UserProfile::UpdateStoreData only keeps the seed time (m0xa0) and
// the bought flags; StoreScreen re-creates everything deterministically from
// SRand(m0x98 + gUnkInt01 + mDaysSinceLastRun + theSeed) every time
// InitializeStoreButtons runs.  Re-entering the store therefore re-rolls the
// ORIGINAL set from InitializeStoreButtons(0).  Fix: remember the last
// refresh seed and re-run ISB(savedSeed) once on the first Update frame of
// every store open, so the refreshed fish survive re-entry.
static volatile DWORD g_savedSeed  = 0;   // last refresh seed (0 = never)
static volatile LONG  g_needReseed = 0;   // ctor of a store + savedSeed != 0

// EN: the build DOES have a fixed global slot.  Verified live + statically
// (2026-11-21): main() does `mov [0x5E8F28],eax` right after constructing
// WinFishApp (push 0x8C0; call new; call ctor; Init; Start).  Try the fixed
// slot first; the store-object capture below stays as a fallback.
static void FindAppEN(void) {
    DWORD slot = g_imgBase + (0x5E8F28 - 0x400000);
    while (1) {
        DWORD p = 0;
        if (SRead32(slot, &p) && AppLooksValidEN(p)) {
            Sleep(150);
            DWORD p2 = 0;
            SRead32(slot, &p2);
            if (p2 == p && AppLooksValidEN(p2)) {
                g_appSlot = slot; g_app = p;
                LOG("app: EN fixed slot %08X app %08X\n", slot, p);
                return;
            }
        }
        // fallback: capture from a live store object (ctor/Update trampolines)
        DWORD live = g_storeLive;
        if (live && StoreValid(live)) {
            DWORD a = 0;
            if (SRead32(live + g_ssMApp, &a) && AppLooksValidEN(a)) {
                g_app = a;
                LOG("app: EN app %08X captured from store object (mApp @ +%X)\n",
                    a, g_ssMApp);
                return;
            }
        }
        Sleep(200);
    }
}

// version detection without any app state: match the Update prologue at the
// static VA of whichever build we are running on
static void DetectVersion(void) {
    static const BYTE EN_P[] = { 0x56, 0x8B, 0xF1, 0x83, 0x86 };
    static const BYTE CN_P[] = { 0x56, 0x8B, 0xF1, 0xFF, 0x8E };
    BYTE b[5] = { 0 };
    DWORD va = g_imgBase + (0x51A1B0 - 0x400000);          // EN StoreScreen::Update
    if (MemReadable((void*)va, 5)) { memcpy(b, (void*)va, 5);
        if (memcmp(b, EN_P, 5) == 0) { SetEN(); return; } }
    va = g_imgBase + (0x464F50 - 0x400000);                // CN StoreScreen::Update
    if (MemReadable((void*)va, 5)) { memcpy(b, (void*)va, 5);
        if (memcmp(b, CN_P, 5) == 0) { SetCN(); return; } }
    LOG("version: neither prologue matched, assuming EN\n");
    SetEN();
}

// ---------------- store screen access ----------------
// PRIMARY SIGNAL: 5-byte trampoline detours on StoreScreen::StoreScreen
// (captures ecx = the new object) and WinFishApp::RemoveStoreScreen
// (clears it).  Both prologues are 5 complete bytes with no relative
// references and are byte-verified before anything is overwritten.
// (g_storeLive is defined with the app-acquisition section above)
static DWORD g_ctorTramp = 0, g_rmTramp = 0;

// these must be visible to the game-thread stubs below
static HWND g_ov = 0;                    // overlay window (created by OverlayThread)
static volatile LONG g_storeOpen = 0;    // 1 while the store screen exists
#define WM_SR_VIS (WM_APP + 7)           // overlay show/hide posted from game thread

// Called from the ctor/rm stubs running on the GAME thread.  The game switches
// screens within one frame, so an event-driven show/hide is instant -- the same
// behaviour as the game's own buttons, which are painted by the render loop.
// The heartbeat watcher below stays only as a safety net.
static void NotifyStoreVisible(BOOL vis) {
    InterlockedExchange(&g_storeOpen, vis ? 1 : 0);
    if (g_ov) PostMessageA(g_ov, WM_SR_VIS, (WPARAM)vis, 0);
}

__declspec(naked) static void CtorStub(void) {
    __asm {
        pushad
        mov  eax, ecx
        mov  g_storeLive, eax
        mov  eax, g_savedSeed
        test eax, eax
        je   no_reseed
        mov  g_needReseed, 1
    no_reseed:
        push 1
        call NotifyStoreVisible
        add  esp, 4
        popad
        jmp  [g_ctorTramp]
    }
}
__declspec(naked) static void RmStub(void) {
    __asm {
        push eax
        xor  eax, eax
        mov  g_storeLive, eax
        pop  eax
        pushad
        push 0
        call NotifyStoreVisible
        add  esp, 4
        popad
        jmp  [g_rmTramp]
    }
}

// executor #4 -- the guaranteed one: StoreScreen::Update runs EVERY FRAME on
// the game thread, it is the game's own code, and no message-hook hijack can
// touch it.  ecx is the live store screen, so this also restores detection
// when the game boots straight into the store (ctor missed).
__declspec(naked) static void UpdStub(void) {
    __asm {
        pushfd
        pushad
        mov  g_updThis, ecx
        call StoreUpdTick
        popad
        popfd
        jmp  [g_updTramp]
    }
}

// allocate executable memory within rel32 range of the target
static void* AllocNear(DWORD target) {
    DWORD a = (target - 0x1000000) & 0xFFFF0000;
    for (int i = 0; i < 4096; i++, a -= 0x10000) {
        if (a < 0x10000) break;
        void* p = VirtualAlloc((void*)a, 32, MEM_COMMIT | MEM_RESERVE,
                               PAGE_EXECUTE_READWRITE);
        if (p) return p;
    }
    return VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE,
                        PAGE_EXECUTE_READWRITE);
}

static BOOL InstallDetourN(DWORD target, const BYTE* expect, int nExpect,
                           int copyLen, void* stub, DWORD* trampOut);

static BOOL InstallDetour(DWORD target, const BYTE* expect, void* stub,
                          DWORD* trampOut) {
    return InstallDetourN(target, expect, 5, 5, stub, trampOut);
}

// General form: the patched window is 5 bytes (E9 rel32), but the bytes
// copied to the trampoline must end on an instruction boundary -- copyLen
// may exceed 5 when the 5-byte window cuts an instruction in half.
static BOOL InstallDetourN(DWORD target, const BYTE* expect, int nExpect,
                           int copyLen, void* stub, DWORD* trampOut) {
    BYTE* t = (BYTE*)target;
    if (!MemReadable(t, nExpect) || memcmp(t, expect, nExpect) != 0) {
        LOG("detour %08X: prologue mismatch (%02X %02X %02X %02X %02X), skipped\n",
            target, t[0], t[1], t[2], t[3], t[4]);
        return FALSE;
    }
    BYTE* tramp = (BYTE*)AllocNear(target);
    if (!tramp) { LOG("detour %08X: no tramp mem\n", target); return FALSE; }
    memcpy(tramp, t, copyLen);
    tramp[copyLen] = 0xE9;
    *(DWORD*)(tramp + copyLen + 1) = (DWORD)(t + copyLen) - (DWORD)(tramp + copyLen + 5);
    DWORD old;
    if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    t[0] = 0xE9;
    *(DWORD*)(t + 1) = (DWORD)stub - ((DWORD)t + 5);
    FlushInstructionCache(GetCurrentProcess(), t, 5);
    VirtualProtect(t, 5, old, &old);
    *trampOut = (DWORD)tramp;
    LOG("detour %08X installed (tramp %08X, copy %d)\n", target, (DWORD)tramp, copyLen);
    return TRUE;
}

static void InstallStoreHooks(void) {
    static const BYTE CTOR_P[] = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF };  // push ebp; mov ebp,esp; push -1
    static const BYTE RM_P[]   = { 0x56, 0x6A, 0xFF, 0x8B, 0xF1 };  // push esi; push -1; mov esi,ecx
    BOOL a = InstallDetour(g_ctorVa, CTOR_P, (void*)CtorStub, &g_ctorTramp);
    BOOL b = InstallDetour(g_rmVa, RM_P, (void*)RmStub, &g_rmTramp);
    BOOL c = InstallDetourN(g_updVa, g_updExp, 5, g_updCopy,
                            (void*)UpdStub, &g_updTramp);
    if (!a || !b) LOG("store hooks incomplete: ctor=%d rm=%d (offset fallback stays active)\n", a, b);
    LOG("update-frame executor: %s (upd=%d)\n", c ? "armed" : "FAILED", c);
}

// a store candidate is REAL only if its vtable is exactly the VT StoreScreen
// vtable.  This kills two observed failure modes: the EN app slot held
// uninitialised garbage (0x45454545 -> false "shown" at boot) and a closed
// store leaves a dangling g_storeLive (vtable check fails -> clear it).
static BOOL StoreValid(DWORD p) {
    if (!p || !HeapPtr(p) || !MemReadable((void*)p, 4)) return FALSE;
    DWORD vt = 0;
    if (!SRead32(p, &vt)) return FALSE;
    return vt == g_imgBase + g_vtVtRva;
}

static DWORD GetStoreScreen(void) {
    DWORD live = g_storeLive;
    if (live) {
        if (StoreValid(live)) return live;
        g_storeLive = 0;                  // stale pointer from a closed store
    }
    if (!g_app) return 0;
    DWORD ss = 0;
    SRead32(g_app + g_offStore, &ss);
    if (StoreValid(ss)) return ss;
    return 0;
}

// ---------------- InitializeStoreButtons discovery ----------------
static DWORD g_isb = 0;              // InitializeStoreButtons (thiscall)
static volatile LONG g_isbTried = 0;

// tiny scanner: find `FF 5x disp8` / `FF 9x disp32` virtual-call slots
static int ScanVcallSlots(const BYTE* code, int len, int* slots, int max) {
    int n = 0;
    for (int i = 0; i + 3 <= len && n < max; i++) {
        if (code[i] == 0xFF && (code[i+1] & 0xF8) == 0x50) {          // call [reg+disp8]
            slots[n++] = (signed char)code[i+2];
            i += 2;
        } else if (code[i] == 0xFF && (code[i+1] & 0xF8) == 0x90) {   // call [reg+disp32]
            if (i + 6 <= len) {
                slots[n++] = (int)(signed char)code[i+5];
                i += 5;
            }
        }
    }
    return n;
}

// does fn contain `push 0` (6A 00) followed shortly by an E8 call?
// Returns every such call target -- the first match is not necessarily
// InitializeStoreButtons, so ShapeOk gets to judge each one.
static int FindPush0Calls(DWORD fn, int span, DWORD* out, int maxOut) {
    if (!fn || !MemReadable((void*)fn, (DWORD)span)) return 0;
    const BYTE* c = (const BYTE*)fn;
    int n = 0;
    for (int i = 0; i + 10 <= span && n < maxOut; i++) {
        if (c[i] == 0x6A && c[i+1] == 0x00) {          // push 0
            for (int j = i + 2; j <= i + 8 && j + 5 <= span; j++) {
                if (c[j] == 0xE8) {                    // call rel32
                    int rel = *(const int*)(c + j + 1);
                    out[n++] = fn + j + 5 + rel;
                    i = j + 4;                         // continue after this call
                    break;
                }
            }
        }
    }
    return n;
}

// a plausible InitializeStoreButtons: several direct calls plus it must
// read the profile through the app (`mov reg,[reg+g_offProf]` -- CN 0x9D8 /
// EN 0x8B8), which only the store-init family of functions does.
static BOOL ShapeOk(DWORD fn) {
    if (!fn || !MemReadable((void*)fn, 0x180)) return FALSE;
    const BYTE* c = (const BYTE*)fn;
    int calls = 0, loop8 = 0, profRef = 0;
    for (int i = 0; i + 8 <= 0x180; i++) {
        if (c[i] == 0xE8) calls++;
        // 83 F8..FF 08        cmp reg, 8
        if (c[i] == 0x83 && (c[i+1] & 0xF8) == 0xF8 && c[i+2] == 0x08) loop8 = 1;
        // 83 7D xx 08         cmp [ebp+x], 8
        if (c[i] == 0x83 && (c[i+1] & 0xF8) == 0x7D && c[i+3] == 0x08) loop8 = 1;
        // 83 BD.. disp32 08   cmp [ebp+disp32], 8
        if (c[i] == 0x83 && (c[i+1] & 0xF8) == 0xBD && c[i+6] == 0x08) loop8 = 1;
        // 8B /r with disp32   mov reg, [reg+disp32]
        if (c[i] == 0x8B && (c[i+1] & 0xC0) == 0x80) {
            DWORD disp = *(const DWORD*)(c + i + 2);
            if (disp == g_offProf) profRef = 1;
        }
    }
    LOG("shape: %08X calls=%d loop8=%d profRef=%d\n", fn, calls, loop8, profRef);
    return calls >= 5 && profRef;
}

static DWORD DiscoverISB(DWORD ss) {
    DWORD wm = 0, wmv = 0, addw = 0;
    if (!SRead32(g_app + 0x320, &wm) || !HeapPtr(wm)) { LOG("isb: no widget manager\n"); return 0; }
    if (!SRead32(wm, &wmv) || !InImg(wmv))            { LOG("isb: bad wm vtable\n"); return 0; }
    if (!SRead32(wmv + 0xC, &addw) || !InImg(addw))   { LOG("isb: no AddWidget at vt+0xC\n"); return 0; }
    LOG("isb: WM %08X AddWidget %08X\n", wm, addw);

    BYTE code[0x60];
    if (!MemReadable((void*)addw, sizeof(code))) { LOG("isb: AddWidget unreadable\n"); return 0; }
    memcpy(code, (void*)addw, sizeof(code));
    int slots[16];
    int n = ScanVcallSlots(code, sizeof(code), slots, 16);
    {
        char line[128] = "";
        for (int i = 0; i < n && strlen(line) < 100; i++) {
            char t[16]; sprintf_s(t, 16, " %d", slots[i]);
            strcat_s(line, 128, t);
        }
        LOG("isb: virtual-call slots in AddWidget:%s\n", line);
    }

    DWORD ssVt = 0;
    if (!SRead32(ss, &ssVt) || !InImg(ssVt)) { LOG("isb: bad store vtable\n"); return 0; }

    for (int i = 0; i < n; i++) {
        int X = slots[i];
        if (X < 0 || X > 200) continue;
        DWORD fn = 0;
        if (!SRead32(ssVt + 4 * X, &fn) || !InImg(fn)) continue;
        DWORD tgts[8];
        int nt = FindPush0Calls(fn, 0x120, tgts, 8);
        if (!nt) {
            LOG("isb: vt[%d] %08X: no push0+call\n", X, fn);
            continue;
        }
        for (int k = 0; k < nt; k++) {
            LOG("isb: vt[%d] %08X -> candidate %08X\n", X, fn, tgts[k]);
            if (ShapeOk(tgts[k])) {
                LOG("isb: InitializeStoreButtons = %08X (via AddedToManager vt[%d])\n",
                    tgts[k], X);
                return tgts[k];
            }
        }
    }
    LOG("isb: discovery FAILED\n");
    return 0;
}

// ---------------- shells label refresh ----------------
// The store draws its shell count from a MyLabelWidget text; the game only
// rewrites it on purchases.  After paying 100 shells the count would go
// stale, so patch the text in place.  The CN repack stores SexyString as
// MSVC std::string (char) or std::wstring (2-byte) -- both use the same
// SSO layout: buffer, size at +0x10, capacity at +0x14 (cap < 16 => inline).
static BOOL PatchSsoText(DWORD base, const char* oldS, const char* newS,
                         int wide) {
    int ol = (int)strlen(oldS), nl = (int)strlen(newS);
    DWORD size = 0, cap = 0;
    if (!SRead32(base + 0x10, &size) || size != (DWORD)ol) return FALSE;
    if (!SRead32(base + 0x14, &cap) || cap >= 0x10) return FALSE;   // SSO only
    char cur[32];
    if (wide) {
        __try { memcpy(cur, (const void*)base, (SIZE_T)(ol * 2)); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return FALSE; }
        cur[ol * 2] = 0;
        for (int i = 0; i < ol; i++)
            if (cur[i * 2] != oldS[i] || cur[i * 2 + 1] != 0) return FALSE;
    } else {
        __try { memcpy(cur, (const void*)base, (SIZE_T)ol); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return FALSE; }
        cur[ol] = 0;
        if (memcmp(cur, oldS, ol) != 0) return FALSE;
    }
    // layout confirmed: rewrite inline buffer + size
    unsigned char tmp[32];
    memset(tmp, 0, sizeof(tmp));
    if (wide) {
        for (int i = 0; i < nl; i++) tmp[i * 2] = newS[i];
        __try { memcpy((void*)base, tmp, 32); }   // 16 bytes = wstring SSO buf
        __except (EXCEPTION_EXECUTE_HANDLER) { return FALSE; }
    } else {
        memcpy(tmp, newS, nl);
        __try { memcpy((void*)base, tmp, 16); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return FALSE; }
    }
    __try { *(volatile DWORD*)(base + 0x10) = (DWORD)nl; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return FALSE; }
    LOG("label: shells text %s -> %s (ptr %08X, %s)\n",
        oldS, newS, base, wide ? "wide" : "char");
    return TRUE;
}

static void UpdateShellsLabel(DWORD ss, int oldVal, int newVal) {
    char oldS[16], newS[16];
    sprintf_s(oldS, 16, "%d", oldVal);
    sprintf_s(newS, 16, "%d", newVal);
    for (DWORD off = 0; off + 4 <= g_ssSize; off += 4) {
        DWORD p = 0;
        if (!SRead32(ss + off, &p) || !HeapPtr(p)) continue;
        if (!MemReadable((void*)p, 0x200)) continue;
        // level 1: the pointed object may hold the SSO buffer itself ...
        for (DWORD q = 0; q + 0x18 <= 0x180; q += 4) {
            if (PatchSsoText(p + q, oldS, newS, 0)) return;
            if (PatchSsoText(p + q, oldS, newS, 1)) return;
        }
        // level 2: ... or be a widget whose member points at the string
        for (DWORD q = 0; q + 4 <= 0x200; q += 4) {
            DWORD p2 = 0;
            if (!SRead32(p + q, &p2) || !HeapPtr(p2)) continue;
            if (!MemReadable((void*)p2, 0x40)) continue;
            for (DWORD r = 0; r + 0x18 <= 0x40; r += 4) {
                if (PatchSsoText(p2 + r, oldS, newS, 0)) return;
                if (PatchSsoText(p2 + r, oldS, newS, 1)) return;
            }
        }
    }
    LOG("label: no SSO text matching %s (display refreshes on next purchase)\n", oldS);
}

// ---------------- the refresh itself (game thread) ----------------
static volatile LONG g_denyAt = 0;           // GetTickCount of last "not enough shells"
static volatile LONG g_okAt = 0;             // last successful refresh (green flash)

static DWORD EnsureISB(void);            // fwd: defined with the Update hook

static void DoRefresh(void) {
    DWORD ss = GetStoreScreen();
    if (!ss) { LOG("refresh: store not open\n"); return; }
    if (!g_app) { LOG("refresh: app pointer not captured yet\n"); return; }
    DWORD prof = 0;    if (!SRead32(g_app + g_offProf, &prof) || !HeapPtr(prof)) {
        LOG("refresh: bad profile %08X\n", prof); return;
    }
    int shells = 0;
    if (!SRead32(prof + 0x48, (DWORD*)&shells) || shells < 0 || shells > 9999999) {
        LOG("refresh: implausible shells %d at prof+0x48\n", shells); return;
    }
    if (shells < REFRESH_COST) {
        InterlockedExchange(&g_denyAt, (LONG)GetTickCount());
        LOG("refresh: not enough shells (%d)\n", shells);
        return;
    }

    // static address first: verified offline on both unpacked exes
    // (vtable[20] AddedToManager -> push 0 + call this target)
    if (!EnsureISB()) {
        // runtime discovery stays as a fallback for unexpected builds
        if (!g_isb && InterlockedExchange(&g_isbTried, 1) == 0)
            g_isb = DiscoverISB(ss);
        if (!g_isb) {
            InterlockedExchange(&g_denyAt, (LONG)GetTickCount());
            LOG("refresh: no InitializeStoreButtons, cannot refresh\n");
            return;
        }
    }

    int oldShells = shells;
    // A seed the game has never used.  UpdateStoreData clears every
    // mStoreScreenBought flag whenever the seed differs, so SOLD slots
    // return and all products re-roll.
    int seed = (int)(GetTickCount() & 0x3FFFFFFF);
    typedef void (__thiscall *ISB_t)(void*, int);
    __try {
        ((ISB_t)g_isb)((void*)ss, seed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("refresh: InitializeStoreButtons CRASHED (seh %08X)\n",
            GetExceptionCode());
        g_isb = 0;                       // do not retry a bad pointer
        return;
    }
    // remember the seed: every future store open re-rolls it on the first
    // Update frame (see StoreUpdTick) -- this is what makes the refreshed
    // fish survive closing and re-entering the store
    InterlockedExchange(&g_savedSeed, (DWORD)seed);

    // pay through the game's own AddShells (clamps 0..9999999, same path
    // every purchase uses); direct write only if AddShells is unavailable
    int newShells = oldShells - REFRESH_COST;
    typedef void (__thiscall *AS_t)(void*, int);
    BOOL paid = FALSE;
    if (g_addShVa && MemReadable((void*)g_addShVa, 0x20)) {
        __try {
            ((AS_t)g_addShVa)((void*)prof, -REFRESH_COST);
            paid = TRUE;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            LOG("refresh: AddShells crashed (seh %08X), direct write\n",
                GetExceptionCode());
        }
    }
    if (!paid) {
        __try { *(volatile DWORD*)(prof + 0x48) = (DWORD)newShells; }
        __except (EXCEPTION_EXECUTE_HANDLER) { LOG("refresh: shell write failed\n"); return; }
    }
    UpdateShellsLabel(ss, oldShells, newShells);
    InterlockedExchange(&g_okAt, (LONG)GetTickCount());
    LOG("refresh: OK seed=%d shells %d -> %d\n", seed, oldShells, newShells);
}

// ---------------- game-thread message hook ----------------
#define WM_REFRESH (WM_APP + 0x73)
static HWND g_hwnd = 0;
static HHOOK g_msgHook = 0;
static DWORD g_gameTid = 0;
static volatile LONG g_pending = 0;      // click waiting for the game thread
static volatile LONG g_inExec = 0;       // re-entrancy guard

// Every click sets g_pending and PostMessage()s the game window.  The
// WH_GETMESSAGE hook below is the primary executor, but some sessions
// showed NO trace of the message ever reaching it, so the hot-patchable
// user32 message functions (all start with 8B FF 55 8B EC on Win10 x86)
// carry the SAME request as a second, pump-independent path.  Whichever
// executor runs first clears g_pending, so the refresh happens exactly once.
static void ExecPendingIfAny(void) {
    if (GetCurrentThreadId() != g_gameTid) return;   // non-game pumps: ignore
    if (!InterlockedExchange(&g_pending, 0)) return; // consume only on game thread
    if (InterlockedExchange(&g_inExec, 1)) return;
    LOG("exec: pending refresh dispatched (thread path)\n");
    DoRefresh();
    InterlockedExchange(&g_inExec, 0);
}

// called every frame from StoreScreen::Update via UpdStub -- this IS the
// game thread.  The call itself is the liveness proof: Update runs only
// while the store screen exists.  g_updLastTick is the store's heartbeat;
// the watcher shows the button purely from it (freed-object false positives
// are impossible by construction).  Also runs any pending refresh.
static volatile DWORD g_updLastTick = 0;
// Validate the static InitializeStoreButtons pointer once.  Shared by
// DoRefresh and the store-open reseed path below.
static DWORD EnsureISB(void) {
    if (g_isb) return g_isb;
    if (g_isbVa && MemReadable((void*)g_isbVa, 0x20)) {
        BYTE p[3]; memcpy(p, (const void*)g_isbVa, 3);
        if (p[0] == 0x55 && p[1] == 0x8B && p[2] == 0xEC) {
            g_isb = g_isbVa;
            LOG("isb: static InitializeStoreButtons %08X accepted\n", g_isb);
        } else {
            LOG("isb: static %08X prologue mismatch\n", g_isbVa);
        }
    }
    return g_isb;
}

static void StoreUpdTick(void) {
    InterlockedExchange((volatile LONG*)&g_updLastTick, GetTickCount());
    g_storeLive = g_updThis;              // ecx: the live store screen, by definition

    // store (re)opened and the player has refreshed before: re-roll the
    // saved seed ONCE on the first Update frame so the refreshed fish are
    // what the player sees again (the ctor already ran ISB(0), which shows
    // the original set for one frame -- imperceptible at 60 fps).
    if (g_needReseed && g_updThis) {
        DWORD isb = EnsureISB();
        if (isb) {
            DWORD seed = g_savedSeed;
            InterlockedExchange(&g_needReseed, 0);
            typedef void (__thiscall *ISB_t)(void*, int);
            __try {
                ((ISB_t)isb)((void*)g_updThis, (int)seed);
                LOG("reseed: store open, restored refresh seed %d\n", seed);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                LOG("reseed: ISB crashed (seh %08X)\n", GetExceptionCode());
            }
        }
    }

    // EN backup capture: the Update frame hands us the live store every
    // frame -- read its mApp member if the app pointer is still unknown
    if (!g_app && g_updThis) {
        DWORD a = 0;
        if (SRead32(g_updThis + g_ssMApp, &a) && AppLooksValidEN(a)) {
            g_app = a;
            LOG("app: EN app %08X captured from store Update frame\n", a);
        }
    }
    g_updThis = 0;
    if (InterlockedExchange(&g_pending, 0)) {
        if (!InterlockedExchange(&g_inExec, 1)) {
            LOG("exec: refresh via store Update frame\n");
            DoRefresh();
            InterlockedExchange(&g_inExec, 0);
        }
    }
}

static DWORD g_pmATramp = 0, g_pmWTramp = 0, g_gmATramp = 0, g_gmWTramp = 0;

__declspec(naked) static void PeekAStub(void) {
    __asm {
        pushfd
        pushad
        call ExecPendingIfAny
        popad
        popfd
        jmp [g_pmATramp]
    }
}
__declspec(naked) static void PeekWStub(void) {
    __asm {
        pushfd
        pushad
        call ExecPendingIfAny
        popad
        popfd
        jmp [g_pmWTramp]
    }
}
__declspec(naked) static void GetMAStub(void) {
    __asm {
        pushfd
        pushad
        call ExecPendingIfAny
        popad
        popfd
        jmp [g_gmATramp]
    }
}
__declspec(naked) static void GetMWStub(void) {
    __asm {
        pushfd
        pushad
        call ExecPendingIfAny
        popad
        popfd
        jmp [g_gmWTramp]
    }
}

static LRESULT CALLBACK GetMsgProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && lp) {
        MSG* m = (MSG*)lp;
        if (m->message == WM_REFRESH && m->hwnd == g_hwnd) {
            // only execute if this hook is the one consuming the request
            if (InterlockedExchange(&g_pending, 0)) {
                LOG("exec: WM_REFRESH seen by WH_GETMESSAGE\n");
                if (!InterlockedExchange(&g_inExec, 1)) {
                    DoRefresh();
                    InterlockedExchange(&g_inExec, 0);
                }
            }
            m->message = WM_NULL;        // neutralise, do not dispatch
            return 1;                    // swallow
        }
    }
    return CallNextHookEx(g_msgHook, code, wp, lp);
}

// Executor #3: WH_CALLWNDPROC + SendMessageA.  Sent messages bypass the
// queue entirely (delivered synchronously during the target thread's pump),
// so a hijacked GetMessage/PeekMessage cannot swallow them -- this is the
// channel that works when the Steam build's pre-patched user32 pumps eat
// posted messages.
static HHOOK g_cwpHook = 0;
static LRESULT CALLBACK CWPProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && lp) {
        CWPSTRUCT* c = (CWPSTRUCT*)lp;
        if (c->message == WM_REFRESH && c->hwnd == g_hwnd) {
            if (InterlockedExchange(&g_pending, 0)) {
                LOG("exec: WM_REFRESH seen by WH_CALLWNDPROC\n");
                if (!InterlockedExchange(&g_inExec, 1)) {
                    DoRefresh();
                    InterlockedExchange(&g_inExec, 0);
                }
            }
        }
    }
    return CallNextHookEx(g_cwpHook, code, wp, lp);
}

// request a refresh: set the flag, then wake the game thread on every
// channel available.  Exactly-once is guaranteed by the atomic pending.
// NOTE: the store Update-frame executor needs no wake-up at all -- it
// consumes the flag on its own next frame; the messages are just faster.
static void RequestRefresh(void) {
    InterlockedExchange(&g_pending, 1);
    if (g_hwnd) {
        PostMessageA(g_hwnd, WM_REFRESH, 0, 0);   // queue path (may be eaten)
        SendMessageA(g_hwnd, WM_REFRESH, 0, 0);   // sent path (may be filtered)
        // return value is the game wndproc's, meaningless for WM_APP -- no
        // error logging here; the Update-frame executor is the backstop.
    }
}

// hot-patch the four x86 user32 message pumps as the backup executor
static void InstallPumpDetours(void) {
    HMODULE u32 = GetModuleHandleA("user32.dll");
    if (!u32) return;
    struct T { const char* fn; BYTE* stub; DWORD* tramp; };
    static const BYTE P[] = { 0x8B, 0xFF, 0x55, 0x8B, 0xEC };
    T list[] = {
        { "PeekMessageA", (BYTE*)PeekAStub, &g_pmATramp },
        { "PeekMessageW", (BYTE*)PeekWStub, &g_pmWTramp },
        { "GetMessageA",  (BYTE*)GetMAStub, &g_gmATramp },
        { "GetMessageW",  (BYTE*)GetMWStub, &g_gmWTramp },
    };
    for (int i = 0; i < 4; i++) {
        DWORD va = (DWORD)GetProcAddress(u32, list[i].fn);
        if (!va) continue;
        if (InstallDetour(va, P, list[i].stub, list[i].tramp)) {
            LOG("pump detour: %s @ %08X\n", list[i].fn, va);
        }
    }
}

// ---------------- overlay button ----------------
// Art-space rect (640x480 artwork): just above the castle slot at the right,
// the red box drawn in the user's screenshot (508..597 x 289..314), enlarged.
#define BTN_X 477
#define BTN_Y 277
#define BTN_W 150
#define BTN_H 50
#define CK_KEY RGB(1, 2, 3)

// (g_ov and g_storeOpen are defined with the store hooks above -- the
// game-thread stubs need them)
static POINT g_clientOrg;            // artwork origin in screen coords
static HBITMAP g_bagBmp = 0;         // shell-bag icon captured from the live game
static int     g_bagW = 0, g_bagH = 0;
static HBITMAP g_btnN = 0, g_btnH = 0, g_btnP = 0;   // plate states
static int     g_btnW = 0, g_btnHgt = 0;
static BOOL    g_hover = FALSE;
static volatile LONG g_pressed = 0;      // left button held on the button
static int     g_lastSig = -1;           // last painted visual-state signature
static HFONT   g_font = 0;

static void RepositionOverlay(void) {
    if (!g_ov || !g_hwnd) return;
    POINT o = { 0, 0 }; ClientToScreen(g_hwnd, &o);
    g_clientOrg = o;
    SetWindowPos(g_ov, NULL, o.x + BTN_X, o.y + BTN_Y, BTN_W, BTN_H,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

static HBITMAP LoadDibBitmap(const unsigned char* dib, int* wOut, int* hOut) {
    const BITMAPINFOHEADER* bih = (const BITMAPINFOHEADER*)dib;
    HDC sdc = GetDC(NULL);
    void* pbits = NULL;
    HBITMAP hb = CreateDIBSection(sdc, (const BITMAPINFO*)bih,
                                  DIB_RGB_COLORS, &pbits, NULL, 0);
    ReleaseDC(NULL, sdc);
    if (hb && pbits) {
        memcpy(pbits, dib + sizeof(BITMAPINFOHEADER), bih->biSizeImage);
        if (wOut) *wOut = bih->biWidth;
        if (hOut) *hOut = bih->biHeight;
    }
    return hb;
}

// the golden shell is the game's OWN image (images/storeshell.gif), embedded
// above as a 24-bit DIB; its navy background is pre-keyed to RGB(1,0,0).
// No screen scraping -- works before the store ever renders, CN and EN alike.
static void LoadShellIcon(void) {
    if (g_bagBmp) return;
    g_bagBmp = LoadDibBitmap(g_shellDib, &g_bagW, &g_bagH);
    if (!g_bagBmp) { LOG("icon: CreateDIBSection failed\n"); return; }
    LOG("icon: golden shell loaded from embedded game art %dx%d\n", g_bagW, g_bagH);
}

static void LoadButtonPlates(void) {
    if (g_btnN) return;
    g_btnN = LoadDibBitmap(g_btnNormal, &g_btnW, &g_btnHgt);
    g_btnH = LoadDibBitmap(g_btnHover, NULL, NULL);
    g_btnP = LoadDibBitmap(g_btnPress, NULL, NULL);
    LOG("icon: button plates loaded %dx%d (normal/hover/press)\n",
        g_btnW, g_btnHgt);
}

static void OutlineTextA(HDC dc, const char* s, int x, int y, COLORREF col) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0, 0, 0));
    TextOutA(dc, x - 1, y, s, (int)strlen(s));
    TextOutA(dc, x + 1, y, s, (int)strlen(s));
    TextOutA(dc, x, y - 1, s, (int)strlen(s));
    TextOutA(dc, x, y + 1, s, (int)strlen(s));
    SetTextColor(dc, col);
    TextOutA(dc, x, y, s, (int)strlen(s));
}

static LRESULT CALLBACK OvProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: {
        SetLayeredWindowAttributes(h, CK_KEY, 235, LWA_COLORKEY | LWA_ALPHA);
        g_font = CreateFontA(-20, 0, 0, 0, FW_BOLD, 0, 0, 0,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             VARIABLE_PITCH | FF_SWISS, "Arial");
        SetTimer(h, 1, 100, NULL);
        return 0;
    }
    case WM_SR_VIS:                      // posted by the ctor/rm stubs: instant
        RepositionOverlay();
        ShowWindow(h, w ? SW_SHOWNOACTIVATE : SW_HIDE);
        return 0;
    case WM_TIMER:
        RepositionOverlay();
        LoadShellIcon();
        LoadButtonPlates();
        // repaint only when the visual state actually changes -- constant
        // invalidation made the price text flicker on the layered window
        {
            DWORD now = GetTickCount();
            int sig = ((int)g_hover << 0)
                    | ((int)g_pressed << 1)
                    | (((now - (DWORD)g_denyAt)   < 600) << 2)
                    | (((now - (DWORD)g_okAt)     < 600) << 3);
            if (sig != (int)g_lastSig) {
                g_lastSig = sig;
                InvalidateRect(h, NULL, FALSE);
            }
        }
        return 0;
    case WM_PAINT: {
        // game-art button: the DialogButton2.gif purple pill plate in three
        // states -- normal / hover (gold, like the lit-up 虚拟鱼缸 button) /
        // pressed (darkened AND shifted 2px down, the game's own sink look).
        // Golden shell icon (storeshell.gif) + price text on top.
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        HBRUSH key = CreateSolidBrush(CK_KEY);
        FillRect(dc, &ps.rcPaint, key);           // colour-key: fully transparent
        DeleteObject(key);
        RECT rc; GetClientRect(h, &rc);
        DWORD now = GetTickCount();
        BOOL pressed = g_pressed != 0;
        BOOL deny    = (now - (DWORD)g_denyAt)   < 600;
        BOOL ok      = (now - (DWORD)g_okAt)     < 600;

        HBITMAP plate = pressed ? g_btnP : (g_hover || ok) ? g_btnH : g_btnN;
        if (plate && pTB) {
            HDC mdc = CreateCompatibleDC(dc);
            HGDIOBJ op = SelectObject(mdc, plate);
            // pressed: the whole plate sinks 2 pixels, like in-game buttons
            pTB(dc, 0, pressed ? 2 : 0, rc.right, rc.bottom - (pressed ? 2 : 0),
                mdc, 0, 0, g_btnW, g_btnHgt, RGB(1, 0, 0));
            SelectObject(mdc, op);
            DeleteDC(mdc);
        }
        if (deny) {                    // not-enough-shells flash
            HPEN pen = CreatePen(PS_SOLID, 3, RGB(255, 70, 40));
            HGDIOBJ o1 = SelectObject(dc, pen);
            HGDIOBJ o2 = SelectObject(dc, GetStockObject(NULL_BRUSH));
            RoundRect(dc, 1, 1, rc.right - 1, rc.bottom - 1, 26, 26);
            SelectObject(dc, o2); SelectObject(dc, o1);
            DeleteObject(pen);
        }

        // golden shell icon (the game's own storeshell.gif) at the left
        int tx = 14;
        if (g_bagBmp) {
            HDC mdc = CreateCompatibleDC(dc);
            HGDIOBJ ob = SelectObject(mdc, g_bagBmp);
            int ih = rc.bottom - 12;
            int iw = g_bagW * ih / (g_bagH ? g_bagH : 1);
            if (iw > 38) { iw = 38; ih = g_bagH * iw / g_bagW; }
            int by = (rc.bottom - ih) / 2 + (pressed ? 2 : 0);
            pTB(dc, 14, by, iw, ih, mdc, 0, 0, g_bagW, g_bagH, RGB(1, 0, 0));
            SelectObject(mdc, ob);
            DeleteDC(mdc);
            tx = 14 + iw + 8;
        }
        // price text (sinks with the button when pressed)
        char price[16]; sprintf_s(price, 16, "%d", REFRESH_COST);
        HGDIOBJ of = SelectObject(dc, g_font);
        SIZE sz; GetTextExtentPoint32A(dc, price, (int)strlen(price), &sz);
        OutlineTextA(dc, price, tx, (rc.bottom - sz.cy) / 2 + (pressed ? 2 : 0),
                     RGB(255, 216, 80));
        SelectObject(dc, of);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(h, 1);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

// follow the game window pixel-for-pixel (same mechanism as the pager strip)
static void CALLBACK OnGameMoved(HWINEVENTHOOK, DWORD, HWND hwnd,
                                 LONG idObject, LONG, DWORD, DWORD) {
    if (hwnd == g_hwnd && idObject == OBJID_WINDOW) RepositionOverlay();
}

// ---- button clicks WITHOUT focus change: the overlay window is purely
// click-through (WS_EX_TRANSPARENT); a low-level mouse hook watches the
// button rect, eats the click before delivery and queues the refresh.
// The game window stays foreground the whole time -- no dimming, no pause.
static HHOOK g_mouseHook = 0;
static BOOL InBtnRect(POINT pt) {
    if (!g_hwnd) return FALSE;
    return pt.x >= g_clientOrg.x + BTN_X && pt.x < g_clientOrg.x + BTN_X + BTN_W
        && pt.y >= g_clientOrg.y + BTN_Y && pt.y < g_clientOrg.y + BTN_Y + BTN_H;
}
static LRESULT CALLBACK MouseProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && lp) {
        POINT pt = ((MOUSEHOOKSTRUCT*)lp)->pt;
        if (wp == WM_MOUSEMOVE) {
            BOOL hov = g_storeOpen && InBtnRect(pt);
            if (hov != (BOOL)g_hover) {
                g_hover = hov;
                if (g_ov) InvalidateRect(g_ov, NULL, FALSE);
            }
            return CallNextHookEx(g_mouseHook, code, wp, lp);
        }
        if (wp == WM_LBUTTONDOWN && g_storeOpen && InBtnRect(pt)) {
            LOG("click: LL mouse hook captured button click\n");
            InterlockedExchange(&g_pressed, 1);   // stay sunk while held
            if (g_ov) InvalidateRect(g_ov, NULL, FALSE);
            RequestRefresh();
            return 1;                             // swallow: game never sees it
        }
        if (wp == WM_LBUTTONUP && (volatile LONG)g_pressed) {
            InterlockedExchange(&g_pressed, 0);   // release: pop back up
            if (g_ov) InvalidateRect(g_ov, NULL, FALSE);
        }
    }
    return CallNextHookEx(g_mouseHook, code, wp, lp);
}

static DWORD WINAPI OverlayThread(LPVOID) {
    WNDCLASSA wc; memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = OvProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "StoreRefreshBtn";
    RegisterClassA(&wc);
    g_ov = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW
                           | WS_EX_NOACTIVATE,
        "StoreRefreshBtn", "", WS_POPUP, 0, 0, BTN_W, BTN_H,
        g_hwnd, 0, wc.hInstance, 0);
    if (!g_ov) { LOG("overlay create failed\n"); return 0; }
    RepositionOverlay();
    LOG("overlay hwnd=%08X owner=%08X (click-through, F5 = refresh)\n",
        (DWORD)g_ov, (DWORD)g_hwnd);
    SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE,
                    NULL, OnGameMoved, GetCurrentProcessId(), 0,
                    WINEVENT_OUTOFCONTEXT);
    RegisterHotKey(NULL, 1, 0, VK_F5);      // thread-local hotkey: WM_HOTKEY
    LOG("hotkey: F5 registered\n");
    g_mouseHook = SetWindowsHookExA(WH_MOUSE_LL, MouseProc,
                                    GetModuleHandleA(NULL), 0);
    LOG("mouse: %s\n", g_mouseHook ? "LL hook installed" : "LL hook FAILED");
    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0)) {
        if (msg.message == WM_HOTKEY && msg.wParam == 1) {
            LOG("hotkey: F5 pressed -> refresh requested\n");
            RequestRefresh();
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    UnregisterHotKey(NULL, 1);
    return 0;
}

// ---------------- visibility watcher ----------------
// The store's Update-frame heartbeat is the ONLY trusted open signal: the
// store screen's Update runs exactly while the store exists.  Pointer
// checks (live / off slot) caused the old "button haunts other screens"
// bug -- freed store memory keeps its vtable until the heap reuses it.
static DWORD WINAPI WatchThread(LPVOID) {
    LONG last = -1;
    while (1) {
        Sleep(50);
        DWORD beat = g_updLastTick;
        // PRIMARY: the game's own state -- WinFishApp::mStoreScreen (CN
        // app+0x930 / EN app+0x810, both verified).  RemoveStoreScreen nulls
        // it on EVERY exit path (close button, screen switch), so the button
        // hides within one poll (50 ms) no matter how the store was left.
        // Fallbacks: ctor/rm event flag + the Update heartbeat, for sessions
        // where the app pointer was not captured yet.
        DWORD ms = 0;
        if (g_app) SRead32(g_app + g_offStore, &ms);
        LONG want = ((ms && HeapPtr(ms)) ||
                     (beat && GetTickCount() - beat < 100 &&
                      g_updTramp && !g_app)) ? 1 : 0;
        if (want != last) {
            last = want;
            InterlockedExchange(&g_storeOpen, want);
            if (g_ov) ShowWindow(g_ov, want ? SW_SHOWNOACTIVATE : SW_HIDE);
            LOG("button %s (heartbeat=%08X live=%08X mStore=%08X)\n",
                want ? "shown" : "hidden", beat, (DWORD)g_storeLive, ms);
        }
    }
    return 0;
}

// ---------------- boot ----------------
static BOOL CALLBACK EnumCb(HWND h, LPARAM lp) {
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid == (DWORD)lp && IsWindowVisible(h) && GetParent(h) == NULL) {
        g_hwnd = h; return FALSE;
    }
    return TRUE;
}

static DWORD WINAPI MainThread(LPVOID) {
    OpenLog();
    LOG("=== StoreRefresh mod boot (build " __DATE__ " " __TIME__ ") ===\n");
    DWORD base = (DWORD)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (IsBadReadPtr(dos, sizeof(*dos)) || dos->e_magic != IMAGE_DOS_SIGNATURE) {
        LOG("not the game process, bye\n"); return 0;
    }
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (IsBadReadPtr(nt, sizeof(*nt)) || nt->Signature != IMAGE_NT_SIGNATURE) {
        LOG("bad PE, bye\n"); return 0;
    }
    g_imgBase = base;
    g_imgSize = nt->OptionalHeader.SizeOfImage;
    LOG("image %08X size %X\n", base, g_imgSize);

    for (int i = 0; i < 120 && !g_hwnd; i++) {    // wait up to 12 s for the window
        Sleep(100);
        EnumWindows(EnumCb, (LPARAM)GetCurrentProcessId());
    }
    if (!g_hwnd) { LOG("no game window, bye\n"); return 0; }
    LOG("game hwnd=%08X\n", (DWORD)g_hwnd);

    // v1.15 boot order: hooks FIRST (they need no app pointer -- static VAs
    // only), overlay/watch threads next, app acquisition LAST.  On EN the
    // app can only arrive once the store opens (ctor/Update trampolines),
    // so it must never gate the rest of the boot.
    DetectVersion();
    InitTB();
    LoadShellIcon();
    InstallStoreHooks();
    InstallPumpDetours();

    // game-thread hook: our click message is executed inside the game pump
    DWORD tid = GetWindowThreadProcessId(g_hwnd, NULL);
    g_gameTid = tid;
    g_msgHook = SetWindowsHookExA(WH_GETMESSAGE, GetMsgProc, GetModuleHandleA(NULL), tid);
    LOG("hook: WH_GETMESSAGE on thread %08X -> %08X\n", tid, (DWORD)g_msgHook);
    // sent-message executor: immune to hijacked message pumps
    g_cwpHook = SetWindowsHookExA(WH_CALLWNDPROC, CWPProc, GetModuleHandleA(NULL), tid);
    LOG("hook: WH_CALLWNDPROC on thread %08X -> %08X\n", tid, (DWORD)g_cwpHook);

    CreateThread(NULL, 0, OverlayThread, NULL, 0, NULL);
    CreateThread(NULL, 0, WatchThread, NULL, 0, NULL);

    // app acquisition (non-blocking for the overlay: it runs after the
    // threads above are created; DoRefresh guards g_app itself)
    if (g_en) {
        FindAppEN();
    } else if (!FindAppCN()) {
        LOG("app: CN slot never validated (heartbeat still works, refresh needs app)\n");
    }
    return 0;
}

static DWORD g_boot = 0;
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        if (InterlockedExchange(&g_boot, 1) == 0)
            CreateThread(NULL, 0, MainThread, NULL, 0, NULL);
    }
    return TRUE;
}
