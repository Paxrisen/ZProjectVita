/* PS Vita: Start, Bild, Eingabe, Ton */
#include "z_host.h"
#include <psp2/appmgr.h>
#include <psp2/apputil.h>
#include <psp2/audioout.h>
#include <psp2/common_dialog.h>
#include <psp2/ctrl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <psp2/system_param.h>
#include <psp2/touch.h>
#include <vitaGL.h>
#include <stdlib.h>
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;
int _newlib_heap_size_user = 160 * 1024 * 1024;
int plat_w = 960, plat_h = 544;
static int gl_ok;
#define QN 256
static ZEvent q[QN]; static unsigned qh, qt;
static void push(int t, int x, int y, int b, int sc) { if (qt - qh < QN) q[qt++ % QN] = (ZEvent){t, x, y, b, sc}; }
void plat_gl_init(void) { if (gl_ok) return; vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE); gl_ok = 1; }
void plat_exit(int c) { z_log("Ende, Code %d", c); sceKernelExitProcess(0); for (;;) sceKernelDelayThread(1000000); }
static void message(const char *s) {
    plat_gl_init(); SceMsgDialogUserMessageParam m; memset(&m, 0, sizeof m); m.msg = (const SceChar8 *)s; m.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK;
    SceMsgDialogParam p; sceMsgDialogParamInit(&p); p.mode = SCE_MSG_DIALOG_MODE_USER_MSG; p.userMsgParam = &m;
    if (sceMsgDialogInit(&p) < 0) return;
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
    sceMsgDialogTerm();
}
u32 plat_ticks(void) { return (u32)(sceKernelGetProcessTimeWide() / 1000); }
u32 plat_lcid(void) {
    int l = 1; sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &l);
    switch (l) { case SCE_SYSTEM_PARAM_LANG_GERMAN: return 0x407; case SCE_SYSTEM_PARAM_LANG_FRENCH: return 0x40c; case SCE_SYSTEM_PARAM_LANG_SPANISH: return 0x40a; case SCE_SYSTEM_PARAM_LANG_ITALIAN: return 0x410; }
    return 0x409;
}
/* ---- Eingabe
 * linker Stick/Steuerkreuz: Zeiger (L halten = langsam), Kreuz: linke Maustaste, Kreis: rechte, rechter Stick: Karte scrollen
 * Dreieck/Viereck: Zoom hinein/hinaus
 * Select: Oberflaeche Original/Modern
 * Start: Esc (Pausemenue), Touch vorne: direkt antippen/ziehen. Rueckseite aus. */
static float cx = Z_VW / 2, cy = Z_VH / 2; static int showc = 1, edge, tch, tx, ty, tstage;
static u32 oldb; static u64 lastt;
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static float axis(int v) { float f = (v - 128) / 127.f, a = fabsf(f); if (a < 0.17f) return 0; a = (a - 0.17f) / 0.83f; if (a > 1) a = 1; return (f < 0 ? -1 : 1) * a * a; }
static void input(void) {
    SceCtrlData p; if (sceCtrlPeekBufferPositive(0, &p, 1) < 1) return;
    u64 now = sceKernelGetProcessTimeWide(); float dt = lastt ? (now - lastt) / 1e6f : 0; lastt = now; if (dt > 0.05f) dt = 0.05f;
    u32 b = p.buttons, dn = b & ~oldb, up = oldb & ~b; oldb = b;
    float dx = axis(p.lx), dy = axis(p.ly);
    if (b & SCE_CTRL_LEFT) dx = -0.35f; if (b & SCE_CTRL_RIGHT) dx = 0.35f; if (b & SCE_CTRL_UP) dy = -0.35f; if (b & SCE_CTRL_DOWN) dy = 0.35f;
    float sp = 1500 * (b & SCE_CTRL_LTRIGGER ? 0.35f : 1); int held = b & SCE_CTRL_CROSS ? 1 : 0;
    if (dx || dy) { cx += dx * sp * dt; cy += dy * sp * dt; if (cx < 0) cx = 0; if (cy < 0) cy = 0; if (cx > Z_VW - 1) cx = Z_VW - 1; if (cy > Z_VH - 1) cy = Z_VH - 1; showc = 1; if (!edge) push(0x400, cx, cy, held, 0); }
    /* rechter Stick: das Spiel scrollt, wenn die Maus am Rand steht -> kurz dorthin melden */
    if (!held && !tch) {
        float rx = axis(p.rx), ry = axis(p.ry);
        if (rx || ry) { int ex = rx < -0.1f ? 0 : rx > 0.1f ? Z_VW - 1 : Z_VW / 2, ey = ry < -0.1f ? 0 : ry > 0.1f ? Z_VH - 1 : Z_VH / 2; edge = 1; push(0x400, ex, ey, 0, 0); }
        else if (edge) { edge = 0; push(0x400, cx, cy, 0, 0); }
    }
    if (dn & SCE_CTRL_CROSS) { edge = 0; showc = 1; push(0x400, cx, cy, 0, 0); push(0x401, cx, cy, 1, 0); }
    if (up & SCE_CTRL_CROSS) push(0x402, cx, cy, 1, 0);
    if (dn & SCE_CTRL_CIRCLE) push(0x401, cx, cy, 3, 0);
    if (up & SCE_CTRL_CIRCLE) push(0x402, cx, cy, 3, 0);
    if (dn & SCE_CTRL_SELECT) z_want_ui = 1;
    if (dn & SCE_CTRL_TRIANGLE) z_want_zoom = 1;
    if (dn & SCE_CTRL_SQUARE) z_want_zoom = -1;
    if (dn & SCE_CTRL_START) push(0x300, 0, 0, 0, 41);
    if (up & SCE_CTRL_START) push(0x301, 0, 0, 0, 41);
    SceTouchData t; memset(&t, 0, sizeof t); sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1);
    if (t.reportNum > 0) {
        int x = clampi(t.report[0].x, 0, Z_VW - 1), y = clampi(t.report[0].y, 0, Z_VH - 1);
        if (!tch) { tch = 1; tx = x; ty = y; showc = 0; push(0x400, x, y, 0, 0); push(0x401, x, y, 1, 0); }
        else if (x != tx || y != ty) { tx = x; ty = y; push(0x400, x, y, 1, 0); }
        cx = x; cy = y;
    } else if (tch) { tch = 0; push(0x402, tx, ty, 1, 0); tstage = 1; }
    else if (tstage) { tstage = 0; if (tx < 60 || ty < 60 || tx > Z_VW - 60 || ty > Z_VH - 60) { cx = Z_VW / 2; cy = Z_VH / 2; push(0x400, cx, cy, 0, 0); } } /* sonst scrollt die Karte weiter */
}
static u32 idle; static u64 shown; static float sx = -1, sy; static int sc_;
/* Wartezeit nutzen: Bild mit neuer Zeigerposition wiederholen */
static void smooth(void) {
    u64 n = sceKernelGetProcessTimeWide(); if (n - shown < 16000 || (cx == sx && cy == sy && showc == sc_)) return;
    if (!z_gl_replay()) return;
    if (showc) z_draw_cursor((int)cx, (int)cy);
    vglSwapBuffers(GL_FALSE); shown = n; sx = cx; sy = cy; sc_ = showc;
}
int plat_poll(ZEvent *e) {
    static u64 last; u64 n = sceKernelGetProcessTimeWide();
    if (n - last > 8000) { last = n; input(); }
    if (qh == qt) { smooth(); u64 a = sceKernelGetProcessTimeWide(); sceKernelDelayThread(500); idle += sceKernelGetProcessTimeWide() - a; return 0; }
    *e = q[qh++ % QN]; return 1;
}
static u32 idle;      /* Wartezeit der Hauptschleife in us */
void plat_swap(void) {
    static u32 fr, t0, wmax, tl; static u64 sw; u64 a = sceKernelGetProcessTimeWide(); u32 t = plat_ticks();
    if (showc) z_draw_cursor((int)cx, (int)cy);
    vglSwapBuffers(GL_FALSE); shown = a; sx = cx; sy = cy; sc_ = showc; sw += sceKernelGetProcessTimeWide() - a;
    u32 g = t - tl; tl = t; if (fr && g > wmax) wmax = g;
    if (++fr % 256 == 0) {
        u32 d = t - t0 ? t - t0 : 1;
        z_log("Bild %u: %.1f/s, laengste Pause %u ms, pro Bild: Rechnen %.1f ms, Bildwechsel %.1f ms, Warten %.1f ms, Zeichenbefehle %u/%u", (unsigned)fr, 256000.0 / d, (unsigned)wmax,
              (d - idle / 1000.0 - sw / 1000.0) / 256, sw / 256000.0, idle / 256000.0, (unsigned)(zst.el + zst.ar), (unsigned)zst.real);
        t0 = t; wmax = 0; sw = 0; idle = 0;
    }
}
/* ---- Ton */
static SceUID mtx = -1;
void plat_audio_lock(void) { if (mtx >= 0) sceKernelLockMutex(mtx, 1, 0); }
void plat_audio_unlock(void) { if (mtx >= 0) sceKernelUnlockMutex(mtx, 1); }
static int audio(SceSize a, void *b) {
    (void)a; (void)b; static s16 buf[2][1024 * 2] __attribute__((aligned(64))); int k = 0, p = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, 1024, 44100, SCE_AUDIO_OUT_MODE_STEREO);
    if (p < 0) { z_log("Ton: Fehler %x", p); return 0; }
    for (;;) { plat_audio_lock(); z_mix(buf[k], 1024); plat_audio_unlock(); sceAudioOutOutput(p, buf[k]); k ^= 1; }
}
void plat_audio_start(void) {
    if (mtx >= 0) return;
    mtx = sceKernelCreateMutex("z_ton", 0, 0, 0); SceUID t = sceKernelCreateThread("z_ton", audio, 0x10000100 - 20, 128 * 1024, 0, 0, 0);
    if (t >= 0) sceKernelStartThread(t, 0, 0); else z_log("Ton-Faden: %x", t);
}
int main(void) {
    scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166);
    sceIoMkdir("ux0:data/Z", 0777); z_base = "ux0:data/Z/";
    SceAppUtilInitParam ip; SceAppUtilBootParam bp; memset(&ip, 0, sizeof ip); memset(&bp, 0, sizeof bp); sceAppUtilInit(&ip, &bp);
    SceCommonDialogConfigParam cp; sceCommonDialogConfigParamInit(&cp); sceCommonDialogSetConfigParam(&cp);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE); sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    z_log("Z-Vita " Z_VERSION);
    if (!z_load_image("ux0:data/Z/Z.exe")) {
        int de = plat_lcid() == 0x407;
        message(de ? "Z.exe nicht gefunden oder falsche Version.\n\nBitte den Inhalt des GOG-Spielordners nach\nux0:data/Z/ kopieren." : "Z.exe not found or wrong version.\n\nPlease copy the contents of the GOG game folder to\nux0:data/Z/");
        plat_exit(1);
    }
    z_run(); plat_exit(0);
}
