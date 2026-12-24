/* PS Vita: Start, Bild, Eingabe, Ton */
#include "z_port.h"
#include "z_chat.h"
#include <psp2/audioin.h>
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
void plat_gl_init(void) { if (gl_ok) return; vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE); gl_ok = 1; }
void plat_exit(int c) { z_log("Ende, Code %d", c); sceKernelExitProcess(0); for (;;) sceKernelDelayThread(1000000); }
static void message(const char *s) {
    plat_gl_init(); SceMsgDialogUserMessageParam m; memset(&m, 0, sizeof m); m.msg = (const SceChar8 *)s; m.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK;
    SceMsgDialogParam p; sceMsgDialogParamInit(&p); p.mode = SCE_MSG_DIALOG_MODE_USER_MSG; p.userMsgParam = &m;
    if (sceMsgDialogInit(&p) < 0) return;
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
    sceMsgDialogTerm();
}
u32 plat_real_ms(void) { return (u32)(sceKernelGetProcessTimeWide() / 1000); }
u32 plat_ticks(void) { return (u32)(sceKernelGetProcessTimeWide() / 1000); }
u32 plat_lcid(void) {
    int l = 1; sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &l);
    switch (l) { case SCE_SYSTEM_PARAM_LANG_GERMAN: return 0x407; case SCE_SYSTEM_PARAM_LANG_FRENCH: return 0x40c; case SCE_SYSTEM_PARAM_LANG_SPANISH: return 0x40a; case SCE_SYSTEM_PARAM_LANG_ITALIAN: return 0x410; }
    return 0x409;
}
/* ---- Eingabe: Auswertung in z_input.c. Rueckseite aus. */
void plat_pad(ZPad *o) {
    static const u32 m[12] = {SCE_CTRL_CROSS, SCE_CTRL_CIRCLE, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE, SCE_CTRL_LTRIGGER, SCE_CTRL_RTRIGGER, SCE_CTRL_SELECT, SCE_CTRL_START, SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT};
    static ZPad last; SceCtrlData p; if (sceCtrlPeekBufferPositive(0, &p, 1) < 1) { *o = last; return; }
    memset(o, 0, sizeof *o); for (int k = 0; k < 12; k++) if (p.buttons & m[k]) o->b |= 1u << k;
    o->lx = (p.lx - 128) / 127.f; o->ly = (p.ly - 128) / 127.f; o->rx = (p.rx - 128) / 127.f; o->ry = (p.ry - 128) / 127.f;
    SceTouchData t; memset(&t, 0, sizeof t); sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1);
    if (t.reportNum > 0) { o->touch = 1; o->tx = t.report[0].x; o->ty = t.report[0].y; }
    last = *o;
}
static void input(void) {
    static u64 lastt; u64 now = sceKernelGetProcessTimeWide(); float dt = lastt ? (now - lastt) / 1e6f : 0; lastt = now; if (dt > 0.05f) dt = 0.05f;
    ZPad p; plat_pad(&p); z_input(&p, dt);
}
static u32 idle; static u64 shown; static float sx = -1, sy; static int sc_;
/* Wartezeit nutzen: Bild mit neuer Zeigerposition wiederholen */
static void smooth(void) {
    u64 n = sceKernelGetProcessTimeWide(); static int dt; static u32 blink; if (n - shown < 16000 || (z_ovl_dirty == dt && (!z_kb_on || n / 400000 == blink) && z_cx == sx && z_cy == sy && z_showc == sc_)) return;
    if (!z_gl_replay()) return; dt = z_ovl_dirty; blink = n / 400000;
    z_overlay(); if (z_showc) z_draw_cursor((int)z_cx, (int)z_cy);
    vglSwapBuffers(GL_FALSE); shown = n; sx = z_cx; sy = z_cy; sc_ = z_showc;
}
int plat_poll(ZEvent *e) {
    static u64 last; u64 n = sceKernelGetProcessTimeWide();
    if (n - last > 8000) { last = n; input(); }
    if (z_hold || !z_ev_pop(e)) { smooth(); u64 a = sceKernelGetProcessTimeWide(); sceKernelDelayThread(500); idle += sceKernelGetProcessTimeWide() - a; return 0; }
    return 1;
}
void plat_present(void) { vglSwapBuffers(GL_FALSE); }
static u32 idle;      /* Wartezeit der Hauptschleife in us */
void plat_swap(void) {
    static u32 fr, t0, wmax, tl; static u64 sw; u64 a = sceKernelGetProcessTimeWide(); u32 t = plat_ticks();
    z_overlay(); if (z_showc) z_draw_cursor((int)z_cx, (int)z_cy);
    vglSwapBuffers(GL_FALSE); shown = a; sx = z_cx; sy = z_cy; sc_ = z_showc; sw += sceKernelGetProcessTimeWide() - a;
    u32 g = t - tl; tl = t; if (fr && g > wmax) wmax = g;
    if (g > 1500 && !z_paused) z_log("Pause %u ms: %s", (unsigned)g, z_io_stat()); z_paused = 0;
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
/* ---- Mikrofon: erst beim ersten Einschalten geoeffnet, am Ende der Partie wieder frei */
static int mic = -1; static SceUID mth = -1; static volatile int mrun;
static int micth(SceSize a, void *b) { (void)a; (void)b; static s16 in[256] __attribute__((aligned(64))); while (mrun) { if (sceAudioInInput(mic, in) < 0) { sceKernelDelayThread(16000); continue; } z_mic_in(in, 256); } return 0; }
int plat_mic(int on) {
    if (on && mic >= 0) return 1;
    if (!on) { if (mic < 0) return 0; mrun = 0; sceKernelWaitThreadEnd(mth, 0, 0); sceKernelDeleteThread(mth); sceAudioInReleasePort(mic); mic = mth = -1; return 0; }
    mic = sceAudioInOpenPort(SCE_AUDIO_IN_PORT_TYPE_VOICE, 256, 16000, SCE_AUDIO_IN_PARAM_FORMAT_S16_MONO); z_log("Sprachchat: Mikrofon %08x", mic); if (mic < 0) return 0;
    mrun = 1; mth = sceKernelCreateThread("z_mik", micth, 0x10000100 - 10, 0x4000, 0, 0, 0); if (mth < 0) { sceAudioInReleasePort(mic); mic = -1; return 0; } sceKernelStartThread(mth, 0, 0); return 1;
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
