/* Hinweis-VPK fuer VitaDB: erklaert, dass man den Patcher braucht. Kein Spielcode, keine Spieldaten, keine Zusatzmodule noetig. */
#include <psp2/apputil.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/system_param.h>
#include <string.h>
#include <zlib.h>
#include "screens.h"
#define E(n) {n##_pal, n##_z, sizeof n##_z}
static const struct { const unsigned *pal; const unsigned char *z; unsigned n; } scr[2][3] = {{E(en0), E(en1), E(en2)}, {E(de0), E(de1), E(de2)}};
static unsigned char px[960 * 544];
static int files(void) {      /* 0 fehlt, 1 GOG-Fassung (Groesse), 2 andere */
    SceIoStat s; memset(&s, 0, sizeof s); if (sceIoGetstat("ux0:data/Z/Z.exe", &s) < 0) return 0; return s.st_size == 753664 ? 1 : 2;
}
static void show(unsigned *fb, int de, int st) {
    uLongf n = sizeof px; uncompress(px, &n, scr[de][st].z, scr[de][st].n);
    for (int i = 0; i < 960 * 544; i++) fb[i] = scr[de][st].pal[px[i]];
    SceDisplayFrameBuf d = {sizeof d, fb, 960, SCE_DISPLAY_PIXELFORMAT_A8B8G8R8, 960, 544}; sceDisplaySetFrameBuf(&d, SCE_DISPLAY_SETBUF_NEXTFRAME); sceDisplayWaitVblankStart();
}
int main(void) {
    SceAppUtilInitParam ip; SceAppUtilBootParam bp; memset(&ip, 0, sizeof ip); memset(&bp, 0, sizeof bp); sceAppUtilInit(&ip, &bp);
    int l = 1; sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &l); int de = l == SCE_SYSTEM_PARAM_LANG_GERMAN;
    SceUID m = sceKernelAllocMemBlock("fb", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 4 * 1024 * 1024, 0); void *p = 0; if (m < 0 || sceKernelGetMemBlockBase(m, &p) < 0) return 0;
    unsigned *fb[2] = {p, (unsigned *)p + 960 * 544}; int cur = 0, st = files(), t = 0; unsigned old = ~0u; show(fb[0], de, st);
    for (;;) {
        SceCtrlData c; memset(&c, 0, sizeof c); sceCtrlPeekBufferPositive(0, &c, 1); unsigned dn = c.buttons & ~old; old = c.buttons; int neu = 0;
        if (dn & SCE_CTRL_CIRCLE) break;
        if (dn & SCE_CTRL_TRIANGLE) { de ^= 1; neu = 1; }
        if (++t % 120 == 0) { int s = files(); if (s != st) { st = s; neu = 1; } }
        if (neu) show(fb[cur ^= 1], de, st); else sceDisplayWaitVblankStart();
    }
    sceKernelExitProcess(0); return 0;
}
