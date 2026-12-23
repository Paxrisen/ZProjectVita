/* Umschaltbare Oberflaeche "Original 1996": Seitenleiste rechts, Leiste unten, aus den Bildern in NSNEWPAN.DAT.
 * Das Spiel zeichnet seine heutige Anzeige weiter, aber ins Leere (z_supp); Portraetkarte und Minikarte werden dabei
 * in die Seitenleiste umgelenkt (z_target). Die Knoepfe rufen dieselben Spielfunktionen auf wie die heutigen Symbole. */
#include "z_port.h"
#define W16(a) (*(s16 *)P(IMG + (a) - 0x400000))
#define W32(a) (*(u32 *)P(IMG + (a) - 0x400000))
#define B8(a) (*(s8 *)P(IMG + (a) - 0x400000))
int z_ui_on = 1;                   /* 1 = Original */
static const float S = 544 / 480.f; /* Originalhoehe 480 -> Bildschirm */
#define PX 851                     /* linker Rand der Seitenleiste */
#define ZX 0x1c39                  /* Bildnummer des X */
#define PY 508                     /* obere Kante der unteren Leiste */
static int ok, act;                /* Bilder geladen; Leisten in diesem Bild aktiv */
static int img[131][3], iw[131], ih[131];
static u32 palsum = 1;
/* ---- Bilder aus der Bank des Spiels ([0x64d808]) */
static void load(void) {
    u32 b = W32(0x64d808); const u8 *pal = PTR(IMG + 0x2330b8); u32 sum = 0; for (int k = 0; k < 768; k++) sum = sum * 31 + pal[k];
    if (!b || (ok && sum == palsum)) return;
    if (M16(b + 2) != 131) { static int once; if (!once++) z_log("Oberflaeche: unerwartete Bilderbank (%d)", M16(b + 2)); return; }
    static u32 px[256 * 256]; u32 o = 4 + 8 * 131;
    for (int k = 0; k < 131; k++) {
        int h = M16(b + 4 + 8 * k + 2), w = M16(b + 4 + 8 * k + 4), part = 0;
        if (!ok) { iw[k] = w; ih[k] = h; img[k][0] = img[k][1] = img[k][2] = -1; }
        for (int y0 = 0; y0 < h; y0 += 240) for (int x0 = 0; x0 < w; x0 += 240, part++) {      /* grosse Bilder in Stuecken */
            int pw = w - x0 > 240 ? 240 : w - x0, ph = h - y0 > 240 ? 240 : h - y0; if (part > 2) break;
            for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) { u8 c = M8(b + o + (y0 + y) * w + x0 + x); const u8 *q = pal + 3 * c; px[y * pw + x] = 0xff000000u | q[2] << 16 | q[1] << 8 | q[0]; }
            img[k][part] = z_ui_image(img[k][part], px, pw, ph);
        }
        o += w * h;
    }
    if (!ok) z_log("Oberflaeche: Originalbilder geladen");
    ok = 1; palsum = sum;
}
/* Bildteil (in Originalpunkten) an Stelle x,y (Bildschirm) */
static void part(int k, int sx, int sy, int sw, int sh, float x, float y, float w, float h) {
    int nx = (iw[k] + 239) / 240, n = 0;
    for (int y0 = 0; y0 < ih[k]; y0 += 240) for (int x0 = 0; x0 < iw[k]; x0 += 240, n++) {
        int a = sx > x0 ? sx : x0, b = sy > y0 ? sy : y0, c = sx + sw < x0 + 240 ? sx + sw : x0 + 240, d = sy + sh < y0 + 240 ? sy + sh : y0 + 240;
        if (a >= c || b >= d || n > 2) continue;
        z_ui_draw(img[k][n], a - x0, b - y0, c - a, d - b, x + (a - sx) * w / sw, y + (b - sy) * h / sh, (c - a) * w / sw, (d - b) * h / sh);
    }
    (void)nx;
}
static void pan(int k, float x, float y) { part(k, 0, 0, iw[k], ih[k], PX + x * S, y * S, iw[k] * S, ih[k] * S); }     /* in der Seitenleiste */
static void bar(int k, float x, float y) { part(k, 0, 0, iw[k], ih[k], x * S, PY + y * S, iw[k] * S, ih[k] * S); }      /* unten */
/* ---- Knoepfe. up/down/off: Bildnummern */
typedef struct { int side; float x, y, w, h; int up, down, off; u32 fn; int press; } Btn;
enum { B_R, B_F, B_G, B_B, B_A, B_Z, B_MENU, B_VITA, NB };
static Btn bt[NB] = {
    {1, 5, 262, 24, 20, 27, 28, 29, 0x411fc0, 0}, {1, 35, 262, 24, 20, 33, 34, 35, 0x412450, 0}, {1, 65, 262, 24, 20, 30, 31, 32, 0x4120b0, 0},
    {0, 6, 7, 24, 20, 24, 25, 26, 0x411f80, 0}, {0, 36, 7, 24, 20, 42, 43, 44, 0x411f10, 0}, {0, 66, 7, 24, 20, 21, 22, 23, 0, 0},
    {0, 687, 7, 56, 20, 36, 37, 38, 0x411f40, 0}, {0, 636, 7, 44, 20, 0, 0, 0, 0, 0}};
static int enabled(int k) {
    int p = B8(0x622dc2) & 3;
    switch (k) { case B_R: return B8(0x622de9 + p) != 0; case B_F: return B8(0x622de1 + p) != 0; case B_G: return B8(0x622de5 + p) != 0; case B_B: return B8(0x622ded + p) != 0; case B_A: return B8(0x4d02e6) != 0; }
    return 1;
}
static void rect(const Btn *b, float *x, float *y, float *w, float *h) { *x = (b->side ? PX : 0) + b->x * S; *y = (b->side ? 0 : PY) + b->y * S; *w = b->w * S; *h = b->h * S; }
static u32 call(u32 fn) { CPU s = cpu; z_guest_call(IMG + fn - 0x400000, 0, 0); u32 r = cpu.eax; cpu = s; return r; }
/* Knopf per Vita-Taste: 0 Roboter, 1 Fahrzeug, 2 Geschuetz, 3 Gebaeude, 4 Alarm */
static int lev; int z_ui_can(void) { return lev; }
void z_ui_press(int k) { if (lev && k >= 0 && k <= B_A && enabled(k)) { bt[k].press = 4; call(bt[k].fn); } }
/* ---- Lage der Minikarte: Spielpunkte -> Kasten in der Seitenleiste */
static float mx, my, mw, mh, us, ut;       /* Zielbereich, Massstab */
static float vuw(void) { return u2f(W32(0x680d00)) * 2 / 3; }
static float vuh(void) { return u2f(W32(0x680d04)) * 0.625f; }
static void mapgeo(void) {
    float bx = PX + 5 * S, by = 298 * S, bw = 90 * S, bh = 88 * S, w = W16(0x49c534), h = W16(0x49c59c); if (w < 1 || h < 1) w = h = 1;
    us = bw / w < bh / h ? bw / w : bh / h; ut = us; mw = w * us; mh = h * us; mx = bx + (bw - mw) / 2; my = by + (bh - mh) / 2;
}
/* ---- Haken in der Anzeige des Spiels */
void o_46bde0_drain(void) { CPU s = cpu; z_guest_call(IMG + 0x6bde0, 0, 0); cpu = s; }
static int pass;      /* gerade umgelenkte Anzeige: 1 Portraet, 2 Minikarte */
/* Zeichenauftraege nach Bildnummer: das moderne X zum Schliessen gehoert nicht in die Original-Leiste */
static int skip(u32 id) {
#ifdef Z_TRACE_ID
    if (pass) fprintf(stderr, "ID %d %x\n", pass, id & 0xffff);
#endif
    return pass && (id & 0xffff) == ZX;
}
void f_4662a0(void) { if (skip(cpu.edx)) { cpu.esp += 4; return; } o_4662a0(); }
void f_465cb0(void) { o_465cb0(); }
void f_4666c0(void) { if (skip(M32(cpu.esp + 4))) { cpu.esp += 4; return; } o_4666c0(); }
static void redirect(void (*fn)(void), int map) {
    if (!act) { fn(); return; }
    o_46bde0_drain(); z_supp = 0; float ox = z_tx, oy = z_ty, ow = z_tw, oh = z_th;
    if (map) { mapgeo(); z_target(mx - W16(0x49c5a0) * us, my - W16(0x49c5a8) * ut, vuw() * us, vuh() * ut); }
    else { float t = 125 * u2f(W32(0x680d04)) / 320, q = 2 * S; z_target(PX - 10 * q, 36 * S - t * q, vuw() * q, vuh() * q); }
    pass = map + 1; fn(); pass = 0; o_46bde0_drain(); z_target(ox, oy, ow, oh); z_supp = 1;
}
void f_468fc0(void) { redirect(o_468fc0, 0); }
void f_469450(void) { redirect(o_469450, 0); }
void f_46a1a0(void) { redirect(o_46a1a0, 0); }
void f_4688b0(void) { redirect(o_4688b0, 1); }
void f_46a3c0(void) { redirect(o_46a3c0, 1); }
static void digit(int v, float x, float y) { part(52 + v % 10, 1, 0, 10, ih[52], PX + x * S, y * S, 10 * S, ih[52] * S); }
static void digits(int v, float x, float y) { digit(v / 10, x, y); digit(v, x + 10, y); }
void f_46ade0(void) {
    act = z_ui_on && ok && z_tw < 900;
    if (!act) { o_46ade0(); return; }
    B8(0x622da2) = 1; if (B8(0x622da3)) B8(0x622da0) = 1;       /* Karte und Portraet sind immer sichtbar */
    o_46bde0_drain(); CPU s0 = cpu;
    /* Grundflaechen */
    z_ui_begin(); pan(0, 0, 0);
    part(113, 0, 0, 440, 32, 0, PY, 440 * S, 32 * S);
    for (int k = 0; k < 4; k++) part(113, 440, 0, 36, 32, (440 + k * 52) * S, PY, 52 * S, 32 * S);
    part(113, 436, 0, 108, 32, PX - 108 * S, PY, 108 * S, 32 * S);
    z_ui_end(); cpu = s0;
    z_supp = 1; o_46ade0(); CPU s1 = cpu; o_46bde0_drain(); z_supp = 0;
    /* darueber: Rahmen um die Minikarte, Uhr, Knoepfe, Truppenstaerke */
    z_ui_begin(); mapgeo(); float a = 296, b = 387;
    part(0, 0, (int)a - 14, 96, 14, PX, (a - 14) * S, 96 * S, 14 * S); part(0, 0, (int)b, 96, 20, PX, b * S, 96 * S, 20 * S); part(0, 0, (int)a, 4, (int)(b - a), PX, a * S, 4 * S, (b - a) * S);
    float bx = PX + 4 * S, bw = 92 * S;       /* schwarze Raender neben der Karte */
    if (mx > bx) part(14, 2, 2, 2, 2, bx, a * S, mx - bx, (b - a) * S);
    if (mx + mw < bx + bw) part(14, 2, 2, 2, 2, mx + mw, a * S, bx + bw - mx - mw, (b - a) * S);
    int p = B8(0x622dc2) & 3; pan(116 + 2 * p, 5, 6);
    digit(B8(0x622d9d), 36, 7); digits(B8(0x622d9e), 50, 7); digits(B8(0x622d9f), 74, 7);
    for (int k = 0; k < NB; k++) { Btn *q = &bt[k]; int i = !enabled(k) ? q->off : q->press ? q->down : q->up; if (q->press) q->press--; if (k == B_VITA) { float x, y, w, h; rect(q, &x, &y, &w, &h); z_vita_button(x, y, w, h); } else if (q->side) pan(i, q->x, q->y); else bar(i, q->x, q->y); }
    part(67, 0, 0, 28, 24, 95 * S, PY + 5 * S, 28 * S, 24 * S);
    for (int k = 0; k < 2; k++) {
        CPU s = cpu; cpu.ecx = k; z_guest_call(IMG + 0x10510, 0, 0); int n = (s16)cpu.eax + B8(0x622ddd + k); cpu = s; if (n > 99) n = 99; if (n < 0) n = 0;
        float x = k ? 277 : 129, f = n > 50 ? 1 : n / 50.f; bar(52 + n / 10, x + 1, 8); bar(52 + n % 10, x + 12, 8);
        bar(71, x + 24, 14); if (f > 0) part(69 + k, 0, 0, (int)(80 * f + .5f), 6, (x + 24) * S, PY + 14 * S, (int)(80 * f + .5f) * S, 6 * S);
    }
    z_ui_end(); cpu = s1;
}
/* ---- Eingabe: Bildschirm (1920x1088) -> Spiel. 0 = Ereignis verschluckt */
/* Die (hier unsichtbare) moderne Minikarte liegt als Klickflaeche ueber dem Spielfeld: nur einschalten, solange der Zeiger auf unserer Karte ist */
static u32 tab; static int mapon;
static void mapset(int on) { mapon = on; if (tab) for (int j = 0; j < 4; j++) M16(tab + 48 + 2 * j) = on ? M16(IMG + 0x99d78 + 48 + 2 * j) : 30000; }
enum { C_NONE, C_WORLD, C_MAP, C_UI }; static int cap;
static void world(ZEvent *e, float x, float y) { x = x < 0 ? 0 : x > PX - 1 ? PX - 1 : x; y = y < 0 ? 0 : y > PY - 1 ? PY - 1 : y; e->x = (int)(x * Z_VW / PX); e->y = (int)(y * Z_VH / PY); }
int z_ui_event(ZEvent *e) {
    if (e->type < 0x400 || !z_ui_on || !ok || z_tw > 900) { if (e->type == 0x402) cap = 0; return 1; }
    float x = e->x / 2.f, y = e->y / 2.f; int in = x < PX && y < PY ? C_WORLD : x >= mx && x < mx + mw && y >= my && y < my + mh ? C_MAP : C_UI, z = cap ? cap : in;
    if (e->type == 0x401 && !cap) cap = in;
    if (e->type == 0x402) cap = 0;
    mapset(z == C_MAP);
    if (z == C_WORLD) { world(e, x, y); return 1; }
    if (z == C_MAP) { x = x < mx + 1 ? mx + 1 : x > mx + mw - 1 ? mx + mw - 1 : x; y = y < my + 1 ? my + 1 : y > my + mh - 1 ? my + mh - 1 : y;
        e->x = (int)((W16(0x49c5a0) + (x - mx) / us) / vuw() * Z_VW); e->y = (int)((W16(0x49c5a8) + (y - my) / ut) / vuh() * Z_VH); return 1; }
    if (e->type == 0x401) for (int k = 0; k < NB; k++) { float rx, ry, rw, rh; rect(&bt[k], &rx, &ry, &rw, &rh);
        if (x >= rx - 3 && x < rx + rw + 3 && y >= ry - 3 && y < ry + rh + 3 && enabled(k)) { bt[k].press = 4; if (k == B_Z) z_want_zoom = 9; else if (k == B_VITA) z_want_menu = 1; else call(bt[k].fn); break; } }
    if (e->type != 0x400) return 0;
    if (x > 955 || y > 540) { world(e, x > 955 ? PX : x, y > 540 ? PY : y); return 1; }       /* aeusserster Rand: Karte scrollen */
    world(e, PX / 2, PY / 2); return 1;                     /* sonst nicht weiterscrollen */
}
/* ---- Klickflaechen des Spiels: eigene Kopie der Tabelle 0x499d78 ohne die versteckten Symbole */
void z_ui_frame(int inlevel) {
    lev = inlevel;
    if (z_ui_on && inlevel) load();
    int on = z_ui_on && ok && inlevel; u32 org = IMG + 0x99d78;
    if (!tab) tab = G(z_malloc(24 * 16));
    if (on) {
        memcpy(PTR(tab), PTR(org), 24 * 14);
        for (int k = 0; k < 12; k++) if (k != 2) for (int j = 0; j < 4; j++) M16(tab + 24 * k + 2 * j) = 30000;
        mapset(mapon); if (W32(0x499984) == org) W32(0x499984) = tab;
    } else if (W32(0x499984) == tab) W32(0x499984) = org;
}
int z_ui_ready(void) { return z_ui_on && ok; }
