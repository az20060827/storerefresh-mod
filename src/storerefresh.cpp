// storerefresh.dll - Insaniquarium / 怪怪水族箱  STORE REFRESH MOD  v2.0
// ============================================================================
// A "refresh the Fish Emporium" button INSIDE the game's widget tree: the
// button is a REAL engine ButtonWidget (same class as the 8 product slots),
// added to the game's own WidgetManager -- so hover/press tracking, mouse
// routing and drawing are all engine code, and the button renders inside the
// game frame (OBS game capture sees it).
//
// v2.0 ARCHITECTURE (replaces every v1 draw-pipe experiment):
//
//   * Button object: the store's own product-button class
//       ctor          CN 0x495670   EN 0x5331A0   (this, id, listener, font;
//                     callee cleans 0xC -- verified: no `add esp` at the call
//                     site in the store ctor loops 0x487BC0 / 0x52B570)
//       heap alloc    CN 0x62CAC8   EN 0x564345   (cdecl, one size arg)
//       object size   CN 0x178      EN 0x160
//       class vtable  CN 0x68FEF4   EN 0x5A719C
//     We CALL the ctor (never hook it -- CN .text integrity check), passing
//     OUR listener object.  We then swap the object's vtable pointer to a
//     private COPY of the class vtable whose Draw slot (26) points at the
//     BASE ButtonWidget::Draw (CN 0x586030 / EN 0x475330) -- the subclass
//     Draw draws prices/SOLD overlays; the base Draw draws exactly one
//     image (btn+0xC4), which is all we want.
//
//   * ButtonListener (our DLL memory, 7 slots, no virtual dtor):
//       slot0 ButtonPress(id) ret4      (stub)
//       slot1 ButtonDepress(id) ret4    (stub)
//       slot2 ButtonClick(id)  ret4     -> DoRefresh()  (game thread!)
//       slot3 ButtonTick(id) ret4       (stub)
//       slot4 MouseEnter(id) ret4       (stub)
//       slot5 MouseLeave(id) ret4       (stub)
//       slot6 MouseMoving(id,x,y) retC  (stub)
//     Engine dispatch verified: MouseDown CN 0x587090 calls [[listener]+0];
//     MouseUp 0x5870F0 (after base 0x5C2A70, mouse-inside check on
//     byte[btn+0x69] and byte[[btn+0x20]+0x9C]) does
//     `push [btn+0xA0](id); mov ecx,[btn+0x11C](listener); call [[listener]+8]`.
//     The ctor stores the listener at btn+0x11C (base ButtonWidget ctor
//     CN 0x585C20: vtable 0x69AC2C, id at +0xA0, String at +0xA4).
//
//   * WidgetManager wiring: store's WM pointer lives at store+0x20.
//       AddWidget    = WM vtable slot 3 (+0xC)
//       RemoveWidget = WM vtable slot 4 (+0x10)
//     (verified: StoreScreen::AddedToManager CN 0x48FF20 uses slot3 for all
//     11 widgets; RemovedFromManager CN 0x464DF0 uses slot4.)
//     The product buttons are positioned via vt slot39 (SetRect(Rect*),
//     thiscall ret 4) -- we do the same with our own rect.
//
//   * Lifetime: StoreScreen::Update trampoline (UpdStub, every frame while
//     the store exists, game thread) adds our button to the WM one frame
//     after the store opens -- i.e. AFTER AddWidget(store) and its 11
//     children, so the button is last in the widget list = drawn topmost.
//     WinFishApp::RemoveStoreScreen trampoline (RmStub) removes it again.
//     The button object is created once and reused across store opens.
//
//   * Visuals: the image at btn+0xC4 is a game MemoryImage baked by us from
//     the DialogButton2.gif plates in storebtn_dib.h (normal / hover-gold /
//     press-dark) + golden shell + "刷新 100" label.  Every frame we swap
//     btn+0xC4 among the four images following the engine's own state bytes
//     (+0x66 mouse-over, +0x69 pressed) and our deny/ok flashes.  Image
//     creation uses the verified MemoryImage pipeline (ctor CN 0x1584E0 /
//     EN 0x5DA10, vtable check CN 0x299E3C / EN 0x1B13B4, Create/GetBits/
//     SetMode/BitsChanged via slots 30/31/32/25).
//
// The refresh core is UNCHANGED from v1: StoreScreen::InitializeStoreButtons
//   CN 0x48FE40 / EN 0x52FEA0 (address validated statically + discovered at
//   runtime as a fallback), paid through the game's own UserProfile::AddShells,
//   seed persistence so refreshed fish survive store re-entry, F5 hotkey,
//   shells label patch.  Store open/close detection: ctor + RemoveStoreScreen
//   5-byte detours (CN 0x487880/0x4B4E70, EN 0x52B2D0/0x54B4C0) + Update
//   heartbeat, same as v1.
//
// THREADING: everything above runs on the game thread (Update frame /
// ButtonClick dispatch).  The F5 hotkey thread only sets a flag; the flag is
// consumed inside StoreScreen::Update (with the message-pump hooks as a
// faster backup executor, kept from v1).
// ============================================================================
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <intrin.h>
#include "storebtn_dib.h" // DialogButton2.gif plates: normal / hover(gold) / press(dark)
#include "shell_dib.h"    // the game's own images/storeshell.gif (golden shell)

// TransparentBlt lives in msimg32; used ONLY for baking our button images
// (stretching the 89x33 plate into the button canvas), never for drawing.
typedef BOOL(WINAPI *TB_t)(HDC, int, int, int, int, HDC, int, int, int, int, UINT);
static TB_t pTB = 0;
static void InitTB(void) {
    HMODULE m = GetModuleHandleA("msimg32.dll");
    if (!m) m = LoadLibraryA("msimg32.dll");
    if (m) pTB = (TB_t)GetProcAddress(m, "TransparentBlt");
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
static DWORD Rd32(DWORD a) {
    DWORD v = 0;
    if (a >= g_imgBase && a < g_imgBase + g_imgSize) return *(DWORD*)(uintptr_t)a;
    if (SRead32(a, &v)) return v;
    return 0;
}
static BOOL SrReadable(const void* p, size_t n) {
    uintptr_t a = (uintptr_t)p, end = a + n;
    if (!a || end < a) return FALSE;
    while (a < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery((const void*)a, &mbi, sizeof(mbi))) return FALSE;
        if (mbi.State != MEM_COMMIT) return FALSE;
        if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return FALSE;
        a = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }
    return TRUE;
}

// ---------------- version / offsets ----------------
static int   g_en = -1;              // -1 unknown, 0 CN, 1 EN
static DWORD g_offStore = 0;         // WinFishApp::mStoreScreen
static DWORD g_offProf  = 0;         // WinFishApp::mCurrentProfile
static DWORD g_ssMApp   = 0;         // StoreScreen::mApp offset
static DWORD g_ssWmOff  = 0x20;      // StoreScreen::mWidgetManager offset (CN 0x20, EN 0x10)
static DWORD g_ssSize   = 0;         // StoreScreen object size (for scans)
static DWORD g_offBoard = 0;         // WinFishApp::mBoard
static DWORD g_offPause = 0;         // board + x = paused byte (shop gate)
static DWORD g_offTitle = 0;         // WinFishApp::mTitleScreen
static DWORD g_ctorVa  = 0;          // StoreScreen::StoreScreen
static DWORD g_rmVa    = 0;          // WinFishApp::RemoveStoreScreen
static DWORD g_updVa   = 0;          // StoreScreen::Update (vtbl[22], per-frame)
static BYTE  g_updExp[5] = {0};      // its first five bytes (prologue check)
static int   g_updCopy = 0;          // trampoline copy length (instr boundary)
static DWORD g_updTramp = 0;
static DWORD g_updThis = 0;          // ecx captured by UpdStub
static void  StoreUpdTick(void);     // fwd
static void  SrBtnRemove(void);      // fwd: called from RmStub
static void  SrBtnTick(DWORD store); // fwd: called from StoreUpdTick
static DWORD g_vtVtRva = 0;          // VT StoreScreen vtable RVA (image-relative)
static DWORD g_isbVa   = 0;          // VT StoreScreen::InitializeStoreButtons
static DWORD g_addShVa = 0;          // UserProfile::AddShells (thiscall)
// ---- engine ButtonWidget addresses (thiscall/cdecl, only CALLED, never hooked)
static DWORD g_pbCtorVa  = 0;        // product-button ctor (this,id,listener,font)
static DWORD g_pbAllocVa = 0;        // game heap wrapper (cdecl, size)
static DWORD g_pbVtRva   = 0;        // product-button class vtable RVA
static DWORD g_pbBaseDrawRva = 0;    // BASE ButtonWidget::Draw (pure image draw)
static DWORD g_pbFontSlotRva = 0;    // .data slot holding the store SysFont*
static int   g_pbObjSize = 0;        // product-button object size
static DWORD g_gfxImgDrawVa = 0;     // Graphics::DrawImage(Image*,x,y)  CN 0x54A4C0
static DWORD g_gfxSetColorVa = 0;    // Graphics::SetColor(Color*)       CN 0x549DA0
static DWORD g_gfxColorSetVa = 0;    // Graphics::SetColorEnabled(byte)  CN 0x549E30
static const int REFRESH_COST = 100;

// CN defaults first: the static-slot probe validates with them.
static void SetCN(void) {
    g_en = 0;
    g_offStore = 0x930; g_offProf = 0x9D8;
    g_ssMApp = 0xA4;    g_ssSize = 0xCC8;  g_ssWmOff = 0x20;
    g_offBoard = 0x830; g_offTitle = 0x834;
    g_offPause = 0xAC;
    g_ctorVa = 0x487880; g_rmVa = 0x4B4E70;
    g_vtVtRva = 0x282004;               // vtable CN 0x682004 - 0x400000
    g_isbVa = 0x48FE40;                 // vtbl[20] AddedToManager -> push0+call
    g_addShVa = 0x431F70;               // add [ecx+0x48], clamp 0..9999999
    g_updVa = 0x464F50;                 // vtbl[22] StoreScreen::Update (per frame)
    // product-button class (store ctor loop 0x487BC0, verified)
    g_pbCtorVa  = 0x495670;             // (this, id, listener, font) ret 0xC
    g_pbAllocVa = 0x62CAC8;             // cdecl(size)
    g_pbVtRva   = 0x28FEF4;             // vtable 0x68FEF4
    g_pbBaseDrawRva = 0x186030;         // base Draw 0x586030 (called @0x493FE2)
    g_pbFontSlotRva = 0x2E2CB8;         // SysFont* global 0x6E2CB8 (4 of 8 buttons)
    g_pbObjSize = 0x178;
    g_gfxImgDrawVa = 0x54A4C0;          // Graphics::DrawImage(Image*,x,y)
    g_gfxSetColorVa = 0x549DA0;         // Graphics::SetColor(Color*)
    g_gfxColorSetVa = 0x549E30;         // Graphics::SetColorEnabled(byte)
    // 56 | 8B F1 | FF 8E E4 02 00 00   push esi; mov esi,ecx; dec [esi+0x2E4]
    memcpy(g_updExp, "\x56\x8B\xF1\xFF\x8E", 5); g_updCopy = 9;
    LOG("version: Chinese build (static app slot)\n");
}
static void SetEN(void) {
    g_en = 1;
    g_offStore = 0x810; g_offProf = 0x8B8;
    g_ssMApp = 0x8C;    g_ssSize = 0xBB0;  g_ssWmOff = 0x10;
    g_offBoard = 0x730; g_offTitle = 0x734;
    g_offPause = 0x94;
    g_ctorVa = 0x52B2D0; g_rmVa = 0x54B4C0;
    g_vtVtRva = 0x1A1654;               // vtable EN 0x5A1654 - 0x400000
    g_isbVa = 0x52FEA0;                 // same structure, verified offline
    g_addShVa = 0x501200;
    g_updVa = 0x51A1B0;                 // vtbl[22] StoreScreen::Update (per frame)
    // product-button class (store ctor loop 0x52B570, verified)
    g_pbCtorVa  = 0x5331A0;             // (this, id, listener, font) ret 0xC
    g_pbAllocVa = 0x564345;             // cdecl(size)
    g_pbVtRva   = 0x1A719C;             // vtable 0x5A719C (set by ctor, verified)
    g_pbBaseDrawRva = 0x75330;          // base Draw 0x475330 (called @0x531AC6)
    g_pbFontSlotRva = 0x1E8C78;         // SysFont* global 0x5E8C78
    g_pbObjSize = 0x160;
    // 56 | 8B F1 | 83 86 CC 01 00 00 FF   push esi; mov esi,ecx; add [esi+0x1CC],-1
    memcpy(g_updExp, "\x56\x8B\xF1\x83\x86", 5); g_updCopy = 10;
    LOG("version: English build (.data scan)\n");
}

// ---------------- app pointer acquisition ----------------
// The EN build's app is a stack local of main(); the fixed global slot
// 0x5E8F28 is filled by main() itself (verified).  CN keeps its fixed .data
// slot probe.  Store-object capture (ctor/Update trampolines) stays as the
// EN fallback.
static DWORD g_appSlot = 0;          // address of the app global slot
static DWORD g_app = 0;

static BOOL AppLooksValidCN(DWORD p) {          // title-menu state check
    if (!HeapPtr(p)) return FALSE;
    DWORD vt, mb, ts;
    if (!SRead32(p, &vt) || !InImg(vt)) return FALSE;
    if (!SRead32(p + g_offBoard, &mb) || mb != 0) return FALSE;
    if (!SRead32(p + g_offTitle, &ts) || !HeapPtr(ts)) return FALSE;
    return TRUE;
}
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

static BOOL StoreValid(DWORD p);        // fwd: defined below

static volatile DWORD g_storeLive = 0;  // live StoreScreen*, 0 = closed

// fish refresh persistence: the store does NOT store its rolled fish -- it
// re-creates everything deterministically from SRand(...) every time
// InitializeStoreButtons runs.  Remember the last refresh seed and re-run
// ISB(savedSeed) once on the first Update frame of every store open.
static volatile DWORD g_savedSeed  = 0;   // last refresh seed (0 = never)
static volatile LONG  g_needReseed = 0;   // ctor of a store + savedSeed != 0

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

// ---------------- store open/close detection ----------------
// 5-byte trampoline detours on StoreScreen::StoreScreen (captures ecx = the
// new object) and WinFishApp::RemoveStoreScreen (clears it).  Both prologues
// are 5 complete bytes with no relative references and are byte-verified.
static DWORD g_ctorTramp = 0, g_rmTramp = 0;
static volatile LONG g_storeOpen = 0;    // 1 while the store screen exists

static void NotifyStoreVisible(BOOL vis) {
    InterlockedExchange(&g_storeOpen, vis ? 1 : 0);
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
        call SrBtnRemove                // game thread, WM still alive here
        push 0
        call NotifyStoreVisible
        add  esp, 4
        popad
        jmp  [g_rmTramp]
    }
}

// StoreScreen::Update runs EVERY FRAME on the game thread -- our per-frame
// executor (reseed, pending refresh, button create/add/state).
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
// vtable (kills stale pointers after close / garbage app slots).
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

// ---------------- InitializeStoreButtons discovery (runtime fallback) ------
static DWORD g_isb = 0;              // InitializeStoreButtons (thiscall)
static volatile LONG g_isbTried = 0;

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
                    i = j + 4;
                    break;
                }
            }
        }
    }
    return n;
}

static BOOL ShapeOk(DWORD fn) {
    if (!fn || !MemReadable((void*)fn, 0x180)) return FALSE;
    const BYTE* c = (const BYTE*)fn;
    int calls = 0, loop8 = 0, profRef = 0;
    for (int i = 0; i + 8 <= 0x180; i++) {
        if (c[i] == 0xE8) calls++;
        if (c[i] == 0x83 && (c[i+1] & 0xF8) == 0xF8 && c[i+2] == 0x08) loop8 = 1;
        if (c[i] == 0x83 && (c[i+1] & 0xF8) == 0x7D && c[i+3] == 0x08) loop8 = 1;
        if (c[i] == 0x83 && (c[i+1] & 0xF8) == 0xBD && c[i+6] == 0x08) loop8 = 1;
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
// rewrites it on purchases.  SexyString = MSVC std::string/wstring SSO:
// buffer, size at +0x10, capacity at +0x14 (cap < 16 => inline).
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
    unsigned char tmp[32];
    memset(tmp, 0, sizeof(tmp));
    if (wide) {
        for (int i = 0; i < nl; i++) tmp[i * 2] = newS[i];
        __try { memcpy((void*)base, tmp, 32); }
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
        for (DWORD q = 0; q + 0x18 <= 0x180; q += 4) {
            if (PatchSsoText(p + q, oldS, newS, 0)) return;
            if (PatchSsoText(p + q, oldS, newS, 1)) return;
        }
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
static volatile LONG g_denyAt = 0;           // last "not enough shells" tick
static volatile LONG g_okAt = 0;             // last successful refresh tick

static DWORD EnsureISB(void);            // fwd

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

    if (!EnsureISB()) {
        if (!g_isb && InterlockedExchange(&g_isbTried, 1) == 0)
            g_isb = DiscoverISB(ss);
        if (!g_isb) {
            InterlockedExchange(&g_denyAt, (LONG)GetTickCount());
            LOG("refresh: no InitializeStoreButtons, cannot refresh\n");
            return;
        }
    }

    int oldShells = shells;
    int seed = (int)(GetTickCount() & 0x3FFFFFFF);
    typedef void (__thiscall *ISB_t)(void*, int);
    __try {
        ((ISB_t)g_isb)((void*)ss, seed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("refresh: InitializeStoreButtons CRASHED (seh %08X)\n",
            GetExceptionCode());
        g_isb = 0;
        return;
    }
    InterlockedExchange(&g_savedSeed, (DWORD)seed);

    // pay through the game's own AddShells (clamps 0..9999999); direct write
    // only if AddShells is unavailable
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

// ---------------- game-image pipeline (button artwork) ---------------------
// MemoryImage creation via the game's own class (same pipeline GiftBox/BVT
// use): ctor(this, app) -> vtable check -> Create(w,h) -> GetBits() ->
// SetMode(1,1) -> memcpy -> BitsChanged().
#define SR_IMG_SIZE       0x70
#define SR_IMG_W_OFF      0x24
#define SR_IMG_H_OFF      0x28
#define SR_IMG_BITS_OFF   0x38
#define SR_SLOT_BITS      25
#define SR_SLOT_CREATE    30
#define SR_SLOT_GETBITS   31
#define SR_SLOT_SETMODE   32

typedef void (__thiscall *SrCtorFn)(void*, void*);
typedef void (__thiscall *SrCreateFn)(void*, int, int);
typedef void* (__thiscall *SrGetBitsFn)(void*);
typedef void (__thiscall *SrSetModeFn)(void*, int, int);
typedef void (__thiscall *SrVoidFn)(void*);
struct SrRect  { int x, y, w, h; };

static void* SrMakeImage(int w, int h, const unsigned char* bgra) {
    DWORD base = g_imgBase;
    DWORD ctor = base + (g_en ? 0x5DA10u : 0x1584E0u);
    DWORD expected = base + (g_en ? 0x1B13B4u : 0x299E3Cu);
    DWORD obj = (DWORD)(uintptr_t)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, SR_IMG_SIZE);
    if (!obj) return NULL;
    __try {
        ((SrCtorFn)(uintptr_t)ctor)((void*)(uintptr_t)obj, (void*)(uintptr_t)g_app);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("image: ctor crashed (seh %08X)\n", GetExceptionCode());
        return NULL;
    }
    if (Rd32(obj) != expected) {
        LOG("image: ctor check FAILED vptr=%08X want %08X\n", Rd32(obj), expected);
        return NULL;
    }
    ((SrCreateFn)(uintptr_t)Rd32(expected + SR_SLOT_CREATE * 4))((void*)(uintptr_t)obj, w, h);
    ((SrGetBitsFn)(uintptr_t)Rd32(expected + SR_SLOT_GETBITS * 4))((void*)(uintptr_t)obj);
    ((SrSetModeFn)(uintptr_t)Rd32(expected + SR_SLOT_SETMODE * 4))((void*)(uintptr_t)obj, 1, 1);
    DWORD iw = Rd32(obj + SR_IMG_W_OFF), ih = Rd32(obj + SR_IMG_H_OFF);
    DWORD bits = Rd32(obj + SR_IMG_BITS_OFF);
    if (iw != (DWORD)w || ih != (DWORD)h || !bits ||
        !SrReadable((void*)(uintptr_t)bits, (size_t)w * h * 4)) {
        LOG("image: bad %ux%u bits=%08X\n", iw, ih, bits);
        return NULL;
    }
    memcpy((void*)(uintptr_t)bits, bgra, (size_t)w * h * 4);
    ((SrVoidFn)(uintptr_t)Rd32(expected + SR_SLOT_BITS * 4))((void*)(uintptr_t)obj);
    *(unsigned char*)(uintptr_t)(obj + 0x53) = 1;   // MemoryImage::SetX(1) - required by Image::Draw path (0x52713C)
    LOG("image: made %dx%d bits=%08X flag53=%u\n", w, h, bits, *(unsigned char*)(uintptr_t)(obj + 0x53));
    return (void*)(uintptr_t)obj;
}

// ---- canvas baking (GDI, keyed to RGB(1,0,0) -> transparent) --------------
#define BTN_X 474               // vanilla price-pill spot (user-requested)
#define BTN_Y 277
#define BTN_W 120
#define BTN_H 40

#define SR_CV_NORMAL  0
#define SR_CV_HOVER   1
#define SR_CV_PRESS   2
#define SR_CV_DENY    3
#define SR_CV_COUNT   4

static unsigned char* g_cvs[SR_CV_COUNT];   // BTN_W x BTN_H BGRA top-down
static void* g_srImg[SR_CV_COUNT];
static int   g_btnVariant = -1;   // 0 normal 1 hover 2 press 3 deny (chosen by SrBtnTick)
static BOOL  g_srCvsBaked;
static HBITMAP g_bagBmp = 0;
static int     g_bagW = 0, g_bagH = 0;
static HFONT   g_bakeFont = 0;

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

static void LoadShellIcon(void) {
    if (g_bagBmp) return;
    g_bagBmp = LoadDibBitmap(g_shellDib, &g_bagW, &g_bagH);
    if (!g_bagBmp) { LOG("icon: CreateDIBSection failed\n"); return; }
    LOG("icon: golden shell loaded from embedded game art %dx%d\n", g_bagW, g_bagH);
}

static HBITMAP g_btnHb[SR_CV_COUNT];   // per-variant DIB for per-frame GDI blit
static HDC     g_btnMdc = 0;
static HWND    g_btnHwnd = 0;   // game window (set by worker; read on game thread)

static void OutlineTextOn(HDC dc, const char* s, int x, int y, COLORREF col) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0, 0, 0));
    TextOutA(dc, x - 1, y, s, (int)strlen(s));
    TextOutA(dc, x + 1, y, s, (int)strlen(s));
    TextOutA(dc, x, y - 1, s, (int)strlen(s));
    TextOutA(dc, x, y + 1, s, (int)strlen(s));
    SetTextColor(dc, col);
    TextOutA(dc, x, y, s, (int)strlen(s));
}

static void PasteDib(HDC dst, int dx, int dy, int dw, int dh,
                     const unsigned char* dib, int sx, int sy, int sw, int sh) {
    const BITMAPINFOHEADER* bh = (const BITMAPINFOHEADER*)dib;
    HDC sdc = GetDC(NULL);
    void* pbits = NULL;
    HBITMAP hb = CreateDIBSection(sdc, (const BITMAPINFO*)bh,
                                  DIB_RGB_COLORS, &pbits, NULL, 0);
    if (hb && pbits) {
        memcpy(pbits, dib + sizeof(BITMAPINFOHEADER), bh->biSizeImage);
        HDC mdc = CreateCompatibleDC(sdc);
        HGDIOBJ o = SelectObject(mdc, hb);
        if (pTB) {
            pTB(dst, dx, dy, dw, dh, mdc, sx, sy, sw, sh, RGB(1, 0, 0));
        } else {
            SetStretchBltMode(dst, COLORONCOLOR);
            StretchBlt(dst, dx, dy, dw, dh, mdc, sx, sy, sw, sh, SRCCOPY);
        }
        SelectObject(mdc, o);
        DeleteDC(mdc);
    }
    if (hb) DeleteObject(hb);
    ReleaseDC(NULL, sdc);
}

// key colour RGB(1,0,0) (and its antialias fringe) -> alpha 0
static void BakeKeyScan(unsigned char* cvs) {
    for (int i = 0; i < BTN_W * BTN_H; i++) {
        unsigned char* o = cvs + (size_t)i * 4;   // B,G,R,A
        int r = o[2], g = o[1], b = o[0];
        BOOL key = (r == 1 && g == 0 && b == 0) || (r == 1 && g == 2 && b == 3);
        if (key) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
        o[3] = 255;
    }
}

static void BakeDenyRing(HDC dc) {
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 70, 40));
    HGDIOBJ o1 = SelectObject(dc, pen);
    HGDIOBJ o2 = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, 1, 1, BTN_W - 1, BTN_H - 1, 20, 20);
    SelectObject(dc, o2); SelectObject(dc, o1);
    DeleteObject(pen);
}

// Compose one 116x24 canvas.  "刷新 100" is written as GBK bytes (TextOutA
// with GB2312_CHARSET); the EN label is plain ASCII.  The DialogButton2
// plates carry the state look themselves: normal / hover(gold) / press(dark).
static BOOL BakeButtonCanvas(int variant) {
    BITMAPINFOHEADER bh; memset(&bh, 0, sizeof(bh));
    bh.biSize = sizeof(bh); bh.biWidth = BTN_W; bh.biHeight = -BTN_H;
    bh.biPlanes = 1; bh.biBitCount = 32; bh.biCompression = BI_RGB;
    bh.biSizeImage = BTN_W * BTN_H * 4;
    HDC sdc = GetDC(NULL);
    unsigned char* px = NULL;
    HBITMAP hb = CreateDIBSection(sdc, (const BITMAPINFO*)&bh,
                                  DIB_RGB_COLORS, (void**)&px, NULL, 0);
    BOOL ok = FALSE;
    if (hb && px) {
        HDC mdc = CreateCompatibleDC(sdc);
        HGDIOBJ o = SelectObject(mdc, hb);
        RECT rc = { 0, 0, BTN_W, BTN_H };
        HBRUSH key = CreateSolidBrush(RGB(1, 0, 0));
        FillRect(mdc, &rc, key);
        DeleteObject(key);
        int sink = (variant == SR_CV_PRESS) ? 1 : 0;
        const unsigned char* plate = (variant == SR_CV_HOVER) ? g_btnHover
                                   : (variant == SR_CV_PRESS) ? g_btnPress
                                   : g_btnNormal;
        PasteDib(mdc, 0, sink, BTN_W, BTN_H - sink, plate, 0, 0, 89, 33);
        // golden shell icon (background keyed RGB(1,0,0))
        int tx = 8;
        if (g_bagBmp) {
            HDC shdc = CreateCompatibleDC(sdc);
            HGDIOBJ ob = SelectObject(shdc, g_bagBmp);
            int ih = BTN_H - 8 - sink, iw = g_bagW * ih / (g_bagH ? g_bagH : 1);
            if (iw > 22) { iw = 22; ih = g_bagH * iw / g_bagW; }
            int by = (BTN_H - ih - sink) / 2 + sink;
            if (pTB) pTB(mdc, 6, by, iw, ih, shdc, 0, 0, g_bagW, g_bagH, RGB(1, 0, 0));
            SelectObject(shdc, ob);
            DeleteDC(shdc);
            tx = 6 + iw + 4;
        }
        // label: CN build gets GBK bytes ("刷新 100"), EN plain ASCII
        const char* label = g_en ? "Refresh 100" : "\xCB\xA2\xD0\xC2 100";
        if (!g_bakeFont) g_bakeFont = CreateFontA(-14, 0, 0, 0, FW_BOLD, 0, 0, 0,
                g_en ? DEFAULT_CHARSET : GB2312_CHARSET, OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                VARIABLE_PITCH | FF_SWISS, g_en ? "Arial" : "SimSun");
        HGDIOBJ of = SelectObject(mdc, g_bakeFont);
        SIZE sz; GetTextExtentPoint32A(mdc, label, (int)strlen(label), &sz);
        OutlineTextOn(mdc, label, tx, (BTN_H - sz.cy) / 2 + sink, RGB(255, 216, 80));
        SelectObject(mdc, of);
        if (variant == SR_CV_DENY) BakeDenyRing(mdc);
        SelectObject(mdc, o);
        DeleteDC(mdc);
        memcpy(g_cvs[variant], px, (size_t)BTN_W * BTN_H * 4);
        BakeKeyScan(g_cvs[variant]);
        ok = TRUE;
    }
    if (hb) DeleteObject(hb);
    ReleaseDC(NULL, sdc);
    return ok;
}

static BOOL SrBuildImages(void) {
    if (g_srCvsBaked) return g_srImg[0] != 0;
    for (int i = 0; i < SR_CV_COUNT; i++) {
        g_cvs[i] = (unsigned char*)malloc((size_t)BTN_W * BTN_H * 4);
        if (!g_cvs[i]) return FALSE;
        if (!BakeButtonCanvas(i)) { LOG("bake canvas %d failed\n", i); return FALSE; }
        {   // top-down 32bpp DIB for the per-frame GDI blit
            BITMAPINFOHEADER bh; memset(&bh, 0, sizeof(bh));
            bh.biSize = sizeof(bh); bh.biWidth = BTN_W; bh.biHeight = -BTN_H;
            bh.biPlanes = 1; bh.biBitCount = 32; bh.biCompression = BI_RGB;
            bh.biSizeImage = BTN_W * BTN_H * 4;
            HDC sdc = GetDC(NULL); void* pb = NULL;
            g_btnHb[i] = CreateDIBSection(sdc, (const BITMAPINFO*)&bh, DIB_RGB_COLORS, &pb, NULL, 0);
            if (g_btnHb[i] && pb) memcpy(pb, g_cvs[i], (size_t)BTN_W * BTN_H * 4);
            ReleaseDC(NULL, sdc);
        }
    }
    for (int i = 0; i < SR_CV_COUNT; i++) {
        g_srImg[i] = SrMakeImage(BTN_W, BTN_H, g_cvs[i]);
        if (!g_srImg[i]) { LOG("image: variant %d failed\n", i); return FALSE; }
    }
    {   // DEBUG: dump canvas 0 as BMP next to the game for inspection
        FILE* f = fopen("sr_canvas_dump.bmp", "wb");
        if (f) {
            BITMAPFILEHEADER fh; memset(&fh, 0, sizeof(fh));
            fh.bfType = 0x4D42; fh.bfOffBits = 14 + 40;
            fh.bfSize = fh.bfOffBits + (DWORD)BTN_W * BTN_H * 4;
            BITMAPINFOHEADER bh2; memset(&bh2, 0, sizeof(bh2));
            bh2.biSize = 40; bh2.biWidth = BTN_W; bh2.biHeight = BTN_H;
            bh2.biPlanes = 1; bh2.biBitCount = 32;
            fwrite(&fh, sizeof(fh), 1, f);
            fwrite(&bh2, sizeof(bh2), 1, f);
            fwrite(g_cvs[0], 1, (size_t)BTN_W * BTN_H * 4, f);
            fclose(f);
            LOG("debug: canvas dumped to sr_canvas_dump.bmp\n");
        }
    }
    g_srCvsBaked = TRUE;
    LOG("button: %d in-game images baked %dx%d (MemoryImage ctor %s)\n",
        SR_CV_COUNT, BTN_W, BTN_H, g_en ? "EN" : "CN");
    return TRUE;
}

// ---------------- engine ButtonWidget --------------------------------------
// Our listener object is a single dword whose value is the vtable address
// (engine only reads [listener]); the vtable lives in our DLL's .data.
typedef void (__thiscall *AddWFn)(void*, void*);
typedef void (__thiscall *RmWFn)(void*, void*);
typedef void (__thiscall *SetRectFn)(void*, SrRect*);
typedef void* (__cdecl *SrAllocFn)(int);
typedef void (__thiscall *SrPBCtor)(void*, int, void*, void*);

static void __fastcall BtnNop4(void* self, void* edx, int id) {
    (void)self; (void)edx; (void)id;              // thiscall(id) ret 4 stub
}
static void __fastcall BtnNop8(void* self, void* edx, int a, int b) {
    (void)self; (void)edx; (void)a; (void)b;   /* ButtonPress/ButtonDepress: 2 stack args -> ret 8 */
}
static void __fastcall BtnNopC(void* self, void* edx, int id, int x, int y) {
    (void)self; (void)edx; (void)id; (void)x; (void)y;   // MouseMoving ret 0xC
}
static void __fastcall BtnClickStub(void* self, void* edx, int id) {
    (void)self; (void)edx;
    LOG("btn: engine ButtonClick id=%d (game thread)\n", id);
    DoRefresh();
}

typedef void (__thiscall *SrDrawFn)(void*, void*);
typedef void (__thiscall *SrImgDrawFn)(void* gfx, void* img, int x, int y);
typedef void (__thiscall *SrSetColorFn)(void* gfx, const void* color);
typedef void (__thiscall *SrSetByteFn)(void* gfx, int v);
static SrDrawFn g_baseDraw = 0;
static int g_dbgDraw = 0;
// -- residue fix: the framebuffer we blit into ([gfx+4]) is a persistent
// screen canvas that survives the store (the tank scene does not repaint
// that static rock region), so our pill lingered after leaving the store.
// The gfx+4 dest is NOT stable: different frames pass different DDImage
// dests, so the pill can land in several canvases during one store visit.
// Track up to SR_MAX_DEST dests per visit, capture the original rect pixels
// before the first pill blit into each, and write them all back when the
// store closes (RmStub -> SrBtnRemove).
#define SR_MAX_DEST 8
typedef struct {
    DWORD          dest;
    unsigned char  bg[BTN_W * BTN_H * 4];
} SrBgSnap;
static SrBgSnap g_bgSnap[SR_MAX_DEST];
static int      g_bgCount = 0;
static void __fastcall BtnDrawTramp(void* self, void* edx, void* gfx) {
    (void)edx; (void)gfx;
    int var = g_btnVariant; if (var < 0 || var >= SR_CV_COUNT) var = 0;
    // Engine Draw is fully bypassed: our canvas blit below is the whole
    // visual. Calling base Draw made the engine paint its own label text
    // (double text) or, once the label was emptied, its default gold
    // DialogButton image (yellow block under the pill) -- and those engine
    // draws also lingered after leaving the store (they can land in a
    // persistent surface). Skip it; Tick/click handling is not in Draw.
    // g_baseDraw(self, gfx);
    if (g_cvs[var]) {
        // Direct framebuffer blit: gfx+4 is the store's 640x480 system-memory
        // DDImage destination (+0x90 stride, +0xA4 bits, 32bpp) -- writing our
        // canvas pixels there lands in the presented frame (OBS-visible),
        // which GDI-into-window never survives.
        DWORD dest = gfx ? *(DWORD*)((char*)gfx + 4) : 0;
        if (dest >= 0x10000 && dest < 0x7FFEFFFF
            && !IsBadReadPtr((void*)(dest + 0x90), 8)) {
            int stride = *(int*)(dest + 0x90);
            unsigned char* bits = *(unsigned char**)(dest + 0xA4);
            int dw = *(int*)(dest + 0x24), dh = *(int*)(dest + 0x28);
            if (bits && stride == dw * 4 && dw == 640 && dh == 480) {
                // capture what was under our rect BEFORE the first pill blit
                // into THIS dest (dests rotate -- keep one snapshot each)
                int snap = -1;
                for (int i = 0; i < g_bgCount; ++i)
                    if (g_bgSnap[i].dest == dest) { snap = i; break; }
                if (snap < 0 && g_bgCount < SR_MAX_DEST) {
                    snap = g_bgCount++;
                    g_bgSnap[snap].dest = dest;
                    for (int y = 0; y < BTN_H; ++y)
                        memcpy(g_bgSnap[snap].bg + (size_t)y * BTN_W * 4,
                               bits + (size_t)(BTN_Y + y) * stride + (size_t)BTN_X * 4,
                               BTN_W * 4);
                }
                const unsigned char* cv = g_cvs[var];
                for (int y = 0; y < BTN_H; ++y) {
                    unsigned char* row = bits + (size_t)(BTN_Y + y) * stride + (size_t)BTN_X * 4;
                    const unsigned char* src = cv + (size_t)y * BTN_W * 4;
                    for (int x = 0; x < BTN_W; ++x, row += 4, src += 4) {
                        if (src[3] == 0) continue;           // keyed out
                        row[0] = src[0]; row[1] = src[1]; row[2] = src[2]; row[3] = 255;
                    }
                }
            }
        }
    }
}

static DWORD g_btnVt[73];               // private copy of the product vt (73 slots: Draw uses slot 70 at +0x118)
static DWORD g_btnLvt[7] = {            // ButtonListener vtable
    (DWORD)BtnNop8,        // 0 ButtonPress (id, extra) -> ret 8
    (DWORD)BtnNop8,        // 1 ButtonDepress (id, extra) -> ret 8
    (DWORD)BtnClickStub,   // 2 ButtonClick
    (DWORD)BtnNop4,        // 3 ButtonTick
    (DWORD)BtnNop4,        // 4 MouseEnter
    (DWORD)BtnNop4,        // 5 MouseLeave
    (DWORD)BtnNopC,        // 6 MouseMoving(id,x,y)
};
// scalar/vector deleting dtors -> no-op: nothing must ever delete this
// object (it lives in a static buffer, like GiftBox's MemoryImages).
static void __fastcall BtnDtorStub(void* self, void* edx, int flags) {
    (void)self; (void)edx; (void)flags;
    LOG("btn: engine attempted delete -- ignored (static buffer) caller=%08X\n",
        (DWORD)(uintptr_t)_ReturnAddress());
}

// ---- trace wrappers: log which widget vtable slots the engine hits (EN debug) ----
static int (__fastcall *g_o42)(void*, void*);
static int __fastcall T42(void* self, void* edx) {
    int r = g_o42(self, edx);
    LOG("trace: vt42 self=%08X -> %d\n", (DWORD)(uintptr_t)self, r & 0xFF);
    return r;
}
static int (__fastcall *g_o17)(void*, void*);
static int __fastcall T17(void* self, void* edx) {
    return g_o17(self, edx);
}
static int (__fastcall *g_o54)(void*, void*, int, int, int);
static int __fastcall T54(void* self, void* edx, int a, int b, int c) {
    LOG("trace: vt54 self=%08X a=%d b=%d c=%d\n", (DWORD)(uintptr_t)self, a, b, c);
    int r = g_o54(self, edx, a, b, c);
    LOG("trace: vt54 done r=%d\n", r);
    return r;
}
static int (__fastcall *g_o53)(void*, void*, int, int, int, int);
static int __fastcall T53(void* self, void* edx, int a, int b, int c, int d) {
    LOG("trace: vt53 self=%08X args %d %d %d %d\n", (DWORD)(uintptr_t)self, a, b, c, d);
    int r = g_o53(self, edx, a, b, c, d);
    LOG("trace: vt53 done r=%d\n", r);
    return r;
}
// allocator exception details: the CN build's heap wrapper checks its
// CALLER (our DLL return address) and faults on purpose -- log the fault
// address so this stays provable in the log.
static LONG WINAPI SrAllocCrash(EXCEPTION_POINTERS* ep) {
    LOG("btn: alloc AV at %08X (exc %08X), ctx eip %08X\n",
        (DWORD)(uintptr_t)ep->ExceptionRecord->ExceptionAddress,
        ep->ExceptionRecord->ExceptionCode,
        ep->ContextRecord->Eip);
    return EXCEPTION_EXECUTE_HANDLER;
}
static DWORD g_btnLself[1] = { (DWORD)g_btnLvt };   // listener object
static DWORD g_btn = 0;
static BOOL  g_btnFailed = 0;
static int   g_btnInWM = 0;
static DWORD g_btnWM = 0;
static int   g_btnStateLog = 0;

static void SrBtnCreate(void) {
    if (g_btn || g_btnFailed) return;
    if (!g_app) { g_btnFailed = TRUE; return; }

    DWORD srcVt   = g_imgBase + g_pbVtRva;
    DWORD baseDr  = g_imgBase + g_pbBaseDrawRva;
    if (!SrReadable((const void*)(uintptr_t)srcVt, sizeof(g_btnVt)) ||
        !MemReadable((void*)baseDr, 0x20)) {
        LOG("btn: vt %08X / baseDraw %08X unreadable\n", srcVt, baseDr);
        g_btnFailed = TRUE; return;
    }
    memcpy(g_btnVt, (const void*)(uintptr_t)srcVt, sizeof(g_btnVt));
    g_baseDraw = (SrDrawFn)(uintptr_t)baseDr;
    g_btnVt[26] = (DWORD)BtnDrawTramp;  // logs enter/exit, then base ButtonWidget::Draw
    g_btnVt[0] = (DWORD)BtnDtorStub;    // scalar deleting dtor
    g_o42 = (int (__fastcall *)(void*, void*))g_btnVt[42]; g_btnVt[42] = (DWORD)T42;
    g_o17 = (int (__fastcall *)(void*, void*))g_btnVt[17]; g_btnVt[17] = (DWORD)T17;
    g_o54 = (int (__fastcall *)(void*, void*, int, int, int))g_btnVt[54]; g_btnVt[54] = (DWORD)T54;
    g_o53 = (int (__fastcall *)(void*, void*, int, int, int, int))g_btnVt[53]; g_btnVt[53] = (DWORD)T53;

    // NOTE: slot 1 (+4) is Widget::GetRect(Rect*) -- the WM's widget set
    // comparator calls it (0x576340 -> 0x576358 `call [vt+4]`, then compares
    // rects via 0x589A50 and crashes on a NULL result).  It must stay the
    // original function; only slot 0 is the deleting dtor.

    DWORD font = Rd32(g_imgBase + g_pbFontSlotRva);
    if (!HeapPtr(font)) { LOG("btn: font slot %08X empty\n",
        g_imgBase + g_pbFontSlotRva); g_btnFailed = TRUE; return; }

    // The game's heap wrapper (0x62CAC8) faults on purpose when its caller
    // is outside the game image (CN protection).  Allocate NOTHING: the
    // button lives in a static buffer, exactly like GiftBox's MemoryImages
    // (zeroed, ctor fills it, and the dtor stubs above keep the engine from
    // ever deleting it -- we remove it from the WM ourselves before the WM
    // dies).
    // NOTE: g_pbCtorVa / g_pbAllocVa are FULL VAs (0x495670 / 0x62CAC8) --
    // never add g_imgBase (that bug produced the 0x895670 exec-AV).
    static unsigned char g_btnBuf[0x200];
    memset(g_btnBuf, 0, sizeof(g_btnBuf));
    DWORD btn = (DWORD)(uintptr_t)g_btnBuf;
    LOG("btn: using static buffer %08X (game allocator bypassed)\n", btn);
    __try {
        ((SrPBCtor)(uintptr_t)g_pbCtorVa)((void*)(uintptr_t)btn,
            0x66, (void*)g_btnLself, (void*)font);
    } __except (SrAllocCrash(GetExceptionInformation())) {
        LOG("btn: ctor crashed\n");
        g_btnFailed = TRUE; return;
    }
    LOG("btn: step2 ctor returned, vptr=%08X want=%08X\n",
        Rd32(btn), g_imgBase + g_pbVtRva);
    DWORD wantVt = g_imgBase + g_pbVtRva;
    if (Rd32(btn) != wantVt) {
        LOG("btn: vtable mismatch %08X want %08X\n", Rd32(btn), wantVt);
        g_btnFailed = TRUE; return;
    }
    // swap in our private vtable (base Draw at slot 26, everything else same)
    __try {
        *(volatile DWORD*)(btn) = (DWORD)g_btnVt;
        LOG("btn: step3 vt swapped\n");
        // rect + image + state overrides (all base/subclass fields, both builds)
        SrRect r = { BTN_X, BTN_Y, BTN_W, BTN_H };
        ((SetRectFn)(uintptr_t)g_btnVt[39])((void*)(uintptr_t)btn, &r);
        LOG("btn: step4 rect set\n");
        *(volatile BYTE*)(btn + 0x119)  = 0;    // visible
        *(volatile BYTE*)(btn + 0x66)   = 0;    // mouse-over
        *(volatile BYTE*)(btn + 0x68)   = 0;
        *(volatile BYTE*)(btn + 0x69)   = 0;    // pressed
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("btn: setup crashed (seh %08X)\n", GetExceptionCode());
        g_btnFailed = TRUE; return;
    }
    LOG("btn: step5 setup ok\n");
    g_btn = btn; g_btnVariant = -1;
    LOG("btn: ButtonWidget %08X ready (ctor %08X obj %d font %08X, "
        "vt copy slot26 -> base Draw %08X)\n",
        btn, g_pbCtorVa, g_pbObjSize, font, baseDr);
    if (!SrBuildImages()) { g_btnFailed = TRUE; return; }
    // btn+0xC4 is NOT an Image: the base Draw creates its own Font (vptr
    // 0x699EE4, GDI "Arial Unicode MS") there when it is zero and
    // btn+0xB8 > 0 (0x586082..0x58612A).  Leave it zero, just enable that.
    __try {
        *(volatile DWORD*)(g_btn + 0xB8) = 1;
        // label: btn+0xA4 is a WCHAR string (ctor 0x410670: inline wchar buf
        // at +4 (cap 7 wchars), len at +0x14, cap at +0x18).  "\u5237\u65B0 100"
        static const wchar_t kLbl[] = { 0x5237, 0x65B0, L' ', L'1', L'0', L'0', 0 };
        memcpy((void*)(uintptr_t)(g_btn + 0xA4 + 4), kLbl, sizeof kLbl);
        *(volatile DWORD*)(g_btn + 0xA4 + 0x14) = 0;   // empty label: engine must not draw its own text
        *(volatile DWORD*)(g_btn + 0xA4 + 0x18) = 7;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("btn: B8/label setup crashed\n"); g_btnFailed = TRUE; return;
    }
    // colors: base Draw calls Graphics::SetColor with entries of the vector at
    // btn+0x6C (16-byte Color each: r,g,b,a dwords; index 0 normal, 1 pressed).
    // Make every entry white so the label reads on the dark pill.
    __try {
        DWORD data = Rd32(btn + 0x6C + 0xC);
        DWORD end  = Rd32(btn + 0x6C + 0x10);
        int n = (int)((end - data) / 16);
        if (data && n > 0 && n <= 16 && MemReadable((void*)(uintptr_t)data, n * 16)) {
            for (int i = 0; i < n; i++) {
                volatile DWORD* c = (volatile DWORD*)(uintptr_t)(data + i * 16);
                c[0] = 255; c[1] = 255; c[2] = 255; c[3] = 255;
            }
            LOG("btn: colors %d entries -> white at %08X\n", n, data);
        } else {
            LOG("btn: color vector odd (data %08X end %08X)\n", data, end);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("btn: color patch crashed\n");
    }
    LOG("btn: step6 B8=1 + label set\n");
}

static LONG WINAPI SrAddCrash(EXCEPTION_POINTERS* ep) {
    LOG("btn: AddWidget crash exc=%08X at %08X eip=%08X\n",
        ep->ExceptionRecord->ExceptionCode,
        (DWORD)(uintptr_t)ep->ExceptionRecord->ExceptionAddress,
        ep->ContextRecord->Eip);
    return EXCEPTION_EXECUTE_HANDLER;
}

static void SrBtnAdd(DWORD wm) {
    if (!g_btn || g_btnInWM || !HeapPtr(wm)) return;
    DWORD wmv = Rd32(wm);
    if (!InImg(wmv)) return;
    DWORD addw = Rd32(wmv + 3 * 4);      // WM vtable slot 3 = AddWidget
    if (!InImg(addw)) return;
    BOOL ok = FALSE;
    __try {
        ((AddWFn)(uintptr_t)addw)((void*)(uintptr_t)wm, (void*)(uintptr_t)g_btn);
        ok = TRUE;
    } __except (SrAddCrash(GetExceptionInformation())) {
        LOG("btn: AddWidget crashed (seh %08X)\n", GetExceptionCode());
    }
    if (ok) {
        g_btnInWM = 1; g_btnWM = wm; g_btnVariant = -1;
        LOG("btn: added to WM %08X (id 102, rect %d,%d %dx%d, after store's "
            "children = drawn topmost)\n", wm, BTN_X, BTN_Y, BTN_W, BTN_H);
    } else {
        g_btnFailed = TRUE;
    }
}

// runs on the game thread from RmStub: RemoveStoreScreen is about to run --
// the exact context the game itself removes widgets in, so this is safe.
// detach the widget from the WM it currently lives in (game thread only);
// idempotent, does not touch the background snapshots
static void WmDetach(void) {
    if (!g_btnInWM) return;
    g_btnInWM = 0;
    DWORD wm = g_btnWM; g_btnWM = 0;
    if (!g_btn || !wm || !HeapPtr(wm)) return;
    DWORD wmv = Rd32(wm);
    if (!InImg(wmv)) return;
    DWORD rmw = Rd32(wmv + 4 * 4);       // WM vtable slot 4 = RemoveWidget
    if (!InImg(rmw)) return;
    __try {
        ((RmWFn)(uintptr_t)rmw)((void*)(uintptr_t)wm, (void*)(uintptr_t)g_btn);
        LOG("btn: removed from WM %08X\n", wm);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("btn: RemoveWidget crashed (seh %08X)\n", GetExceptionCode());
    }
}

// write every captured background snapshot back (pill pixels out)
static void BgRestoreAll(void) {
    for (int i = 0; i < g_bgCount; ++i) {
        DWORD dest = g_bgSnap[i].dest;
        if (dest < 0x10000 || dest >= 0x7FFEFFFF
            || IsBadWritePtr((void*)(dest + 0x90), 8)) continue;
        int stride = *(int*)(dest + 0x90);
        unsigned char* bits = *(unsigned char**)(dest + 0xA4);
        if (bits && stride == 640 * 4 && !IsBadWritePtr(bits, 640 * 480 * 4)) {
            for (int y = 0; y < BTN_H; ++y)
                memcpy(bits + (size_t)(BTN_Y + y) * stride + (size_t)BTN_X * 4,
                       g_bgSnap[i].bg + (size_t)y * BTN_W * 4, BTN_W * 4);
            LOG("btn: background restored under button (dest %08X)\n", dest);
        }
    }
    if (g_bgCount > 1)
        LOG("btn: %d distinct dests this visit\n", g_bgCount);
    g_bgCount = 0;
}

static void SrBtnRemove(void) {
    // restore the pixels our pill replaced, else they linger on the tank;
    // the dest rotates across frames, so write every snapshot back
    BgRestoreAll();
    WmDetach();
}

// per-frame (game thread, from StoreUpdTick): create once, add on open,
// follow the engine's own over/down state bytes for the image variant.
static HWND g_hwnd = 0;

static void SrBtnTick(DWORD store) {
    if (g_btnFailed || !store) return;
    // Only the real SHOP keeps the button: StoreScreen also builds the VT
    // tank top-bar screen (created right after the shop closes, reusing the
    // same heap slot), and the button must not appear there.  The shop
    // pauses the board while it is open; the top bar does not (pause reads
    // 0 in it).  NOTE: do not require store+mApp here -- the top-bar screen
    // fails that read and silently skipped the detach below, leaving the
    // pill drawn in the tank view.
    if (g_app) {
        DWORD board = 0, pause = 0;
        if (SRead32(g_app + g_offBoard, &board) && board
            && SRead32(board + g_offPause, &pause) && !(pause & 0xFF)) {
            if (g_btnInWM) {
                BgRestoreAll();
                WmDetach();
                LOG("btn: board unpaused outside shop -- detached\n");
            }
            return;
        }
    }
    {   // diagnostic heartbeat: is Update still running, and what does pause read?
        static DWORD s_lastHb = 0;
        DWORD now = GetTickCount();
        if (now - s_lastHb > 5000) {
            s_lastHb = now;
            DWORD b = 0, p = 0;
            SRead32(g_app + g_offBoard, &b);
            if (b) SRead32(b + g_offPause, &p);
            DWORD mss = 0, vtbl = 0;
            SRead32(g_app + g_offStore, &mss);
            SRead32(store, &vtbl);
            LOG("tick: store=%08X vt=%08X mss=%08X eq=%u pause=%u inWM=%u\n",
                store, vtbl, mss, (DWORD)(mss == store), p & 0xFF, (DWORD)g_btnInWM);
        }
    }
    g_btnHwnd = g_hwnd;
    if (!g_btn) SrBtnCreate();
    if (!g_btn) return;
    if (!g_btnInWM) {
        DWORD wm = 0;
        if (SRead32(store + g_ssWmOff, &wm) && HeapPtr(wm)) SrBtnAdd(wm);
    }
    if (!g_btnInWM) return;
    BYTE over = 0, down = 0;
    // The engine's own over/down bytes are unreliable on our widget
    // ([btn+0x69] reads 1 on plain hover), so derive both from the real
    // cursor + physical button state.
    if (g_btnHwnd) {
        POINT p; GetCursorPos(&p);
        if (ScreenToClient(g_btnHwnd, &p)
            && p.x >= BTN_X && p.x < BTN_X + BTN_W
            && p.y >= BTN_Y && p.y < BTN_Y + BTN_H) {
            over = 1;
            if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) down = 1;
        }
    }
    DWORD now = GetTickCount();
    int want = SR_CV_NORMAL;
    if (down) want = SR_CV_PRESS;
    else if (over) want = SR_CV_HOVER;
    if (now - (DWORD)g_denyAt < 600) want = SR_CV_DENY;
    else if (want == SR_CV_NORMAL && now - (DWORD)g_okAt < 600) want = SR_CV_HOVER;
    if (want != g_btnVariant) {
        // (btn+0xC4 must stay the engine-created Font, not our MemoryImage)
        g_btnVariant = want;
        if (g_btnStateLog < 16) { ++g_btnStateLog;
            LOG("btn: state over=%u down=%u -> image %d\n", over, down, want); }
    }
}

// ---------------- pending-refresh executors (F5 path) ----------------------
#define WM_REFRESH (WM_APP + 0x73)

static HHOOK g_msgHook = 0;
static DWORD g_gameTid = 0;
static volatile LONG g_pending = 0;
static volatile LONG g_inExec = 0;

// pump-path watcher: StoreScreen::Update stops running once the shop closes,
// so the last painted pill would stay in the canvas.  Poll the board pause
// byte from the message-pump hook (still the game thread) and clean up.
static void ExitWatch(void) {
    if (GetCurrentThreadId() != g_gameTid) return;
    static DWORD s_last = 0;
    DWORD now = GetTickCount();
    if (now - s_last < 60) return;
    s_last = now;
    static int s_dbg = 0;
    if (s_dbg < 40) {
        DWORD b0 = 0, p0 = 0;
        BOOL okb = g_app ? SRead32(g_app + g_offBoard, &b0) : 0;
        if (okb && b0) SRead32(b0 + g_offPause, &p0);
        ++s_dbg;
        LOG("ew dbg: app=%08X inWM=%d board=%08X okb=%d pause=%u\n",
            g_app, g_btnInWM, b0, (int)okb, p0 & 0xFF);
    }
    if (!g_app || !g_btnInWM) return;
    DWORD board = 0, pause = 0;
    if (!SRead32(g_app + g_offBoard, &board) || !board) return;
    if (!SRead32(board + g_offPause, &pause)) return;
    if (pause & 0xFF) return;
    LOG("exit: board unpaused (shop closed) -- restore + detach\n");
    BgRestoreAll();
    WmDetach();
}

static void ExecPendingIfAny(void) {
    if (GetCurrentThreadId() != g_gameTid) return;
    if (!InterlockedExchange(&g_pending, 0)) return;
    if (InterlockedExchange(&g_inExec, 1)) return;
    LOG("exec: pending refresh dispatched (thread path)\n");
    DoRefresh();
    InterlockedExchange(&g_inExec, 0);
}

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

static volatile DWORD g_updLastTick = 0;

static void StoreUpdTick(void) {
    InterlockedExchange((volatile LONG*)&g_updLastTick, GetTickCount());
    g_storeLive = g_updThis;              // ecx: the live store screen

    // store (re)opened and the player has refreshed before: re-roll the
    // saved seed ONCE on the first Update frame so the refreshed fish are
    // what the player sees again.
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

    // EN backup capture: read the live store's mApp if app is still unknown
    if (!g_app && g_updThis) {
        DWORD a = 0;
        if (SRead32(g_updThis + g_ssMApp, &a) && AppLooksValidEN(a)) {
            g_app = a;
            LOG("app: EN app %08X captured from store Update frame\n", a);
        }
    }

    // the engine button: create once, add on open, follow hover/press state
    SrBtnTick(g_updThis);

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
        call ExitWatch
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
        call ExitWatch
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
        call ExitWatch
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
        call ExitWatch
        popad
        popfd
        jmp [g_gmWTramp]
    }
}

static LRESULT CALLBACK GetMsgProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && lp) {
        MSG* m = (MSG*)lp;
        if (m->message == WM_REFRESH && m->hwnd == g_hwnd) {
            if (InterlockedExchange(&g_pending, 0)) {
                LOG("exec: WM_REFRESH seen by WH_GETMESSAGE\n");
                if (!InterlockedExchange(&g_inExec, 1)) {
                    DoRefresh();
                    InterlockedExchange(&g_inExec, 0);
                }
            }
            m->message = WM_NULL;
            return 1;
        }
    }
    if (code == HC_ACTION) {
        // user32 Peek/GetMessage detours cannot be installed on every system
        // (Win11 user32 starts with an E9 thunk here), so the pump watchdog
        // also runs from this hook: it is called on the game thread for every
        // retrieved message.  StoreScreen::Update stops as soon as the shop
        // closes, so a close path that skips RemoveStoreScreen (e.g. a screen
        // switch) used to leave the pill painted in the tank view.
        ExecPendingIfAny();
        ExitWatch();
    }
    return CallNextHookEx(g_msgHook, code, wp, lp);
}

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
    if (code == HC_ACTION) {
        ExecPendingIfAny();
        ExitWatch();
    }
    return CallNextHookEx(g_cwpHook, code, wp, lp);
}

// Steam overlay hooks PeekMessage/GetMessage, so the user32 tramp detours are
// skipped there (E9 thunks) and WH_GETMESSAGE stops firing after the loader
// swap.  Subclass the game window instead: every dispatched message (mouse
// move/click...) still arrives on the game thread, which is enough to poll the
// board pause byte and clean up a store that closed via a screen switch.
static WNDPROC g_oldWndProc = 0;
static LRESULT CALLBACK SrWndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    static int n = 0;
    int k = (n < 40) ? ++n : 0;
    __try {
        if (k) LOG("wndproc: enter msg %04X wp=%08X old=%08X\n", m, (DWORD)wp, (DWORD)(uintptr_t)g_oldWndProc);
        if (m != WM_REFRESH) { ExecPendingIfAny(); ExitWatch(); }
        LRESULT r = CallWindowProcA(g_oldWndProc, h, m, wp, lp);
        if (k) LOG("wndproc: msg %04X -> %08X\n", m, (DWORD)r);
        return r;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LOG("wndproc: seh %08X msg %04X\n", GetExceptionCode(), m);
        return DefWindowProcA(h, m, wp, lp);
    }
}

static void RequestRefresh(void) {
    InterlockedExchange(&g_pending, 1);
    if (g_hwnd) {
        PostMessageA(g_hwnd, WM_REFRESH, 0, 0);
        SendMessageA(g_hwnd, WM_REFRESH, 0, 0);
    }
}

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

// ---------------- hotkey ----------------
static DWORD WINAPI HotkeyThread(LPVOID) {
    if (!RegisterHotKey(NULL, 1, 0, VK_F5)) return 0;
    LOG("hotkey: F5 registered\n");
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

// ---------------- boot ----------------
static BOOL CALLBACK EnumCb(HWND h, LPARAM lp) {
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid == (DWORD)lp && IsWindowVisible(h) && GetParent(h) == NULL) {
        g_hwnd = h; return FALSE;
    }
    return TRUE;
}

static LONG CALLBACK SrVeh(PEXCEPTION_POINTERS ep) {
    if (ep->ExceptionRecord->ExceptionCode != 0xC0000005) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* c = ep->ContextRecord;
    LOG("VEH: AV eip=%08X fault=%08X eax=%08X ebx=%08X ecx=%08X edx=%08X esi=%08X edi=%08X esp=%08X ebp=%08X\n",
        (DWORD)c->Eip, (DWORD)ep->ExceptionRecord->ExceptionInformation[1],
        (DWORD)c->Eax, (DWORD)c->Ebx, (DWORD)c->Ecx, (DWORD)c->Edx,
        (DWORD)c->Esi, (DWORD)c->Edi, (DWORD)c->Esp, (DWORD)c->Ebp);
    DWORD ebp = (DWORD)c->Ebp;
    for (int i = 0; i < 24; i++) {
        if (!SrReadable((const void*)(uintptr_t)ebp, 8)) break;
        DWORD next = *(DWORD*)(uintptr_t)ebp;
        DWORD ret  = *(DWORD*)((uintptr_t)ebp + 4);
        LOG("VEH:   #%02d ebp=%08X ret=%08X\n", i, ebp, ret);
        if (next <= ebp || next > 0x7FFF0000 || next - ebp > 0x10000) break;
        ebp = next;
    }
    {   // dump candidate return addresses off esp
        DWORD* sp = (DWORD*)(uintptr_t)c->Esp; int n = 0;
        if (SrReadable(sp, 0x100)) {
            LOG("VEH: stack:");
            for (int i = 0; i < 64 && n < 12; ++i) {
                DWORD v = sp[i];
                if (v >= g_imgBase && v < g_imgBase + g_imgSize) {
                    LOG(" [%02X]=%08X", i * 4, v); ++n;
                }
            }
            LOG("\n");
            LOG("VEH: raw:");
            for (int k = 0; k < 48; ++k) LOG(" %08X", sp[k]);
            LOG("\n");
        }
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

static DWORD WINAPI MainThread(LPVOID) {
    OpenLog();
    AddVectoredExceptionHandler(1, SrVeh);
    LOG("=== StoreRefresh mod v2.0 boot (ButtonWidget, build " __DATE__ " " __TIME__ ") ===\n");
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

    // boot order: version detect + hooks first (static VAs, no app needed),
    // pump detours + hotkey next, app acquisition last (EN may only arrive
    // once the store opens; it must never gate the rest of the boot).
    DetectVersion();
    InitTB();
    LoadShellIcon();
    InstallStoreHooks();
    InstallPumpDetours();

    DWORD tid = GetWindowThreadProcessId(g_hwnd, NULL);
    g_gameTid = tid;
    g_msgHook = SetWindowsHookExA(WH_GETMESSAGE, GetMsgProc, GetModuleHandleA(NULL), tid);
    LOG("hook: WH_GETMESSAGE on thread %08X -> %08X\n", tid, (DWORD)g_msgHook);
    g_cwpHook = SetWindowsHookExA(WH_CALLWNDPROC, CWPProc, GetModuleHandleA(NULL), tid);
    LOG("hook: WH_CALLWNDPROC on thread %08X -> %08X\n", tid, (DWORD)g_cwpHook);
    g_oldWndProc = (WNDPROC)SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)SrWndProc);
    LOG("subclass: game wndproc old=%08X new=%08X\n", (DWORD)(uintptr_t)g_oldWndProc, (DWORD)(uintptr_t)SrWndProc);

    CreateThread(NULL, 0, HotkeyThread, NULL, 0, NULL);

    if (g_en) {
        FindAppEN();
    } else if (!FindAppCN()) {
        LOG("app: CN slot never validated (refresh needs app)\n");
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
