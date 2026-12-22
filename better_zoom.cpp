// BetterZoom 1.0.0: the mouse wheel zooms the camera on foot, as it already does in the machines.
// The on-foot camera is the avatar's (avatar.toml, [camera] distance, elevation_deg, look_up_deg, ...), and the site holds a
// copy of the distance (site+0x35820). Both are multiplied by the player's zoom. The avatar's numbers are found in memory by
// the run of values that follows the distance. The zoom is kept in mod_configs\better_zoom.ini.
// Mod Controls, when installed, adds "zoom in" and "zoom out" bindings. They send the game a notch of the wheel, so that
// they do exactly what the wheel does: the game's own zoom in a machine, this mod's on foot.
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "modloader.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "mod_controls.h"
#define MOD "better_zoom"
#define GAME_ID "8bc760ee0dcf"
#define RVA_ONFOOT 0xD14640u      // bool OnFoot(site): the local player is on foot
#define SITE_KEY 0x1B24u          // the area of the selected grade stick, -1 none (the wheel then sets the stick's height)
#define SITE_CAMDIST 0x35820u     // float: the on-foot camera distance, metres
#define ZOOM_MIN 0.5f             // the game's own limits for the machines
#define ZOOM_MAX 1.25f
#define ZOOM_STEP 1.1f            // one notch of the wheel
typedef bool (*OnFootFn)(uintptr_t);
static const MLApi* ml;
static float g_zoom = 1.0f;
static const float kCam[5] = { 14.0f, 80.0f, 0.3f, 0.5f, 0.6f };   // avatar [camera]: elevation_deg, look_up_deg, look_up_pivot, spray_lift, tool_side
#define MAXCAM 16
static float* volatile g_cam[MAXCAM]; static volatile LONG g_ncam;
static volatile float g_base;                                       // the game's own distance, read before anything is written

static float Clamp(float z) { return !(z >= ZOOM_MIN) ? ZOOM_MIN : z > ZOOM_MAX ? ZOOM_MAX : z; }

// one notch of the wheel, as the mouse would send it: to the window under the pointer when it is the game's, else posted to it
static void SendNotch(int dir) {
    POINT p; DWORD pid = 0; GetCursorPos(&p); HWND w = WindowFromPoint(p); if (w) GetWindowThreadProcessId(w, &pid);
    if (pid == GetCurrentProcessId()) {
        INPUT in; memset(&in, 0, sizeof in); in.type = INPUT_MOUSE; in.mi.dwFlags = MOUSEEVENTF_WHEEL; in.mi.mouseData = (DWORD)(dir * WHEEL_DELTA);
        SendInput(1, &in, sizeof in);
    } else {
        HWND f = GetForegroundWindow(); DWORD fp = 0; if (f) GetWindowThreadProcessId(f, &fp);
        if (fp == GetCurrentProcessId()) PostMessageW(f, WM_MOUSEWHEEL, MAKEWPARAM(0, dir * WHEEL_DELTA), MAKELPARAM(p.x, p.y));
    }
}
static volatile LONG g_canZoom;     // not while a grade stick is selected: the wheel then sets its height
static int CanZoom(void*) { return g_canZoom != 0; }
static MCControl g_in = { MOD, "zoom_in", "zoom_in.label", "zoom_in.desc", "CAMERA", "none", 0, CanZoom, 0, 1, "none" };
static MCControl g_out = { MOD, "zoom_out", "zoom_out.label", "zoom_out.desc", "CAMERA", "none", 0, CanZoom, 0, 1, "none" };
// a key held down: one notch at once, then more after a short pause
static void Repeat(const char* id, int dir, DWORD* next, DWORD now) {
    if (!MC_Held(MOD, id)) { *next = 0; return; }
    if (!*next) { SendNotch(dir); *next = now + 350; }
    else if ((int)(now - *next) >= 0) { SendNotch(dir); *next = now + 120; }
}
// the wheel's notches this frame, from the game's own Dear ImGui; false while the mouse is over one of its windows
static float Wheel(bool* overUi) {
    MLImGui g; *overUi = false; if (!ml->ImGui(&g) || !g.context) return 0;
    const ImGuiContext* c = (const ImGuiContext*)g.context;
    *overUi = c->IO.WantCaptureMouse;
    return c->IO.MouseWheel;
}
// one pass over the game's writable memory. Video memory (write-combined, uncached) is left out: very slow to read.
static int ScanRegion(const uint8_t* p, const uint8_t* e, float** found, int n) {
    __try {
        for (p += 4; p + sizeof kCam <= e && n < MAXCAM; p += 4) {
            if (*(const uint32_t*)p != 0x41600000u || memcmp(p, kCam, sizeof kCam)) continue;
            float d = *(const float*)(p - 4);
            if (!(d > 1.0f && d < 100.0f)) continue;
            if (!g_base) g_base = d;
            found[n++] = (float*)(p - 4);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { }        // freed while being read
    return n;
}
static void Scan(void) {
    HMODULE self = 0; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&Scan, &self);
    MEMORY_BASIC_INFORMATION mbi; uintptr_t a = 0x10000; float* found[MAXCAM]; int n = 0; DWORD t0 = GetTickCount();
    while (a < 0x7FFFFFFE0000ull && VirtualQuery((void*)a, &mbi, sizeof mbi) == sizeof mbi) {
        uintptr_t b = (uintptr_t)mbi.BaseAddress, e = b + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.AllocationBase != (void*)self && (mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY))
            && !(mbi.Protect & (PAGE_GUARD | PAGE_WRITECOMBINE | PAGE_NOCACHE)) && (mbi.Type == MEM_PRIVATE || mbi.Type == MEM_IMAGE))
            n = ScanRegion((const uint8_t*)b, (const uint8_t*)e, found, n);
        a = e; if (a <= (uintptr_t)mbi.BaseAddress) break;
    }
    int had = g_ncam;
    InterlockedExchange(&g_ncam, 0); for (int i = 0; i < n; i++) g_cam[i] = found[i]; InterlockedExchange(&g_ncam, n);
    static int said; if ((n || had) && said < 12) { said++; ml->Log(MOD, "avatar camera: %d set(s) found in %lu ms, the game's distance is %.2f m, first at %p", n, (unsigned long)(GetTickCount() - t0), g_base, n ? (void*)found[0] : 0); }
}
static HANDLE g_stop, g_wake, g_keeper, g_scanner;
static int StillThere(void) {
    LONG n = g_ncam;
    for (int i = 0; i < n; i++) __try { if (!memcmp(g_cam[i] + 1, kCam, sizeof kCam)) return 1; } __except (EXCEPTION_EXECUTE_HANDLER) { }
    return 0;
}
// Looks for the avatar's numbers from the start of the game, so that they are usually known before a site is entered;
// looks again when a site appears, and every few seconds while there is nothing.
static DWORD WINAPI ScanThread(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    HANDLE ev[2] = { g_stop, g_wake }; DWORD why = WAIT_TIMEOUT;
    do {
        if (why == WAIT_OBJECT_0 + 1 || !StillThere()) Scan();
        why = WaitForMultipleObjects(2, ev, FALSE, 4000);
    } while (why != WAIT_OBJECT_0);
    return 0;
}
// writes the distance for this zoom; a block that no longer holds the camera numbers is left alone
static void Apply(uintptr_t site, float z) {
    if (!g_base) return;
    LONG n = g_ncam;
    for (int i = 0; i < n; i++) __try { float* p = g_cam[i]; if (!memcmp(p + 1, kCam, sizeof kCam)) p[0] = g_base * z; } __except (EXCEPTION_EXECUTE_HANDLER) { }
    if (site) __try {
        float* d = (float*)(site + SITE_CAMDIST);
        if (*d >= g_base * ZOOM_MIN * 0.99f && *d <= g_base * ZOOM_MAX * 1.01f) *d = g_base * z;
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
}
// Registration is repeated: the libraries can appear later, or be reloaded by the loader (which empties them).
static volatile LONG g_mcOk;
static DWORD WINAPI KeepThread(LPVOID) {
    do {
        int a = MC_Register(&g_in), b = MC_Register(&g_out); g_mcOk = a && b;
    } while (WaitForSingleObject(g_stop, 1000) == WAIT_TIMEOUT);
    return 0;
}
static uintptr_t g_site;
static void OnFrame(uintptr_t site) {
    static bool loaded; static DWORD nextIn, nextOut; DWORD now = GetTickCount();
    if (!site) return;
    if (site != g_site) { g_site = site; SetEvent(g_wake); }     // a new site: look again, it may have its own copy
    if (!loaded) { loaded = true; char t[32] = {0}; if (ml->Setting(MOD, "zoom", t, sizeof t) && t[0]) g_zoom = Clamp((float)atof(t)); }
    bool onFoot = ((OnFootFn)((uint8_t*)ml->game + RVA_ONFOOT))(site);
    int stick = *(const int32_t*)(site + SITE_KEY);
    InterlockedExchange(&g_canZoom, !(onFoot && stick >= 0));
    if (g_mcOk) { Repeat("zoom_in", 1, &nextIn, now); Repeat("zoom_out", -1, &nextOut, now); }
    bool overUi; float wheel = Wheel(&overUi);
    if (wheel != 0.0f && onFoot && stick < 0 && !overUi) {
        float z = Clamp(g_zoom * powf(ZOOM_STEP, -wheel));     // wheel forward: closer
        if (z != g_zoom) {
            g_zoom = z;
            char t[32]; snprintf(t, sizeof t, "%.3f", z); ml->SetSetting(MOD, "zoom", t);
        }
        static int said; if (said < 10) { said++; ml->Log(MOD, "wheel %.0f: zoom x%.2f, site distance %.2f, %ld avatar set(s)", wheel, g_zoom, *(const float*)(site + SITE_CAMDIST), g_ncam); }
    }
    Apply(site, g_zoom);
}
// Hot reload: stop registering, take this build's callbacks out of Mod Controls and give the game its own distance back,
// so that the next build finds everything unchanged.
extern "C" __declspec(dllexport) void MLUnload(void) {
    if (g_stop) SetEvent(g_stop);
    if (g_keeper) WaitForSingleObject(g_keeper, 3000);
    static MCControl in, out; in = g_in; out = g_out; in.is_active = out.is_active = 0; in.hud = out.hud = 0;
    MC_Register(&in); MC_Register(&out);
    if (g_scanner) WaitForSingleObject(g_scanner, 10000);
    Apply(g_site, 1.0f);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) {
    (void)h; (void)r; if (why != DLL_PROCESS_ATTACH) return TRUE;
    if (!(ml = MLBind())) return TRUE;
    if (ml->version < 3 || !ml->game_id || strcmp(ml->game_id, GAME_ID)) { ml->Log(MOD, "not the known game build: off"); return TRUE; }
    ml->Subscribe(MOD, ML_FRAME, (void*)&OnFrame);
    g_stop = CreateEventA(0, TRUE, FALSE, 0); g_wake = CreateEventA(0, FALSE, FALSE, 0);
    g_keeper = CreateThread(0, 0, KeepThread, 0, 0, 0); g_scanner = CreateThread(0, 0, ScanThread, 0, 0, 0);
    ml->Log(MOD, "1.0.0 ready");
    return TRUE;
}
