/* Eingabe der Vita -> Maus und Tasten des Spiels, mit frei belegbaren Tasten. Wird auch vom Linux-Testprogramm benutzt.
 * Stick/Steuerkreuz bewegen den Zeiger, Touch tippt direkt. START+SELECT oeffnet immer das Vita-Menue. */
#include "z_net.h"
#include "z_chat.h"
#define QN 256
static ZEvent q[QN]; static unsigned qh, qt;
static void push(int t, int x, int y, int b, int sc) { if (qt - qh < QN) q[qt++ % QN] = (ZEvent){t, x, y, b, sc}; }
int z_ev_pop(ZEvent *e) { if (qh == qt) return 0; *e = q[qh++ % QN]; return 1; }
float z_cx = Z_VW / 2, z_cy = Z_VH / 2; int z_showc = 1, z_keep_held;
static u32 old; static int ml, mr, esc, edge, tch, tx, ty, tstage, combo, block;
static float curve(float f) { float a = fabsf(f); if (a < 0.17f) return 0; a = (a - 0.17f) / 0.83f; if (a > 1) a = 1; return (f < 0 ? -1 : 1) * a * a; }
static float lim(float v, float hi) { return v < 0 ? 0 : v > hi ? hi : v; }
static int hold(int a) { return a == AC_LEFT || a == AC_RIGHT || a == AC_SLOW || a == AC_KEEP || a == AC_TALK; }     /* wirkt, solange gedrueckt */
static void fire(int a) {
    switch (a) {
    case AC_ZOOMIN: z_want_zoom = 1; break; case AC_ZOOMOUT: z_want_zoom = -1; break; case AC_ZOOM: z_want_zoom = 9; break;
    case AC_UI: z_want_ui = 1; break; case AC_MENU: z_want_menu = 1; break; case AC_PAUSE: push(0x300, 0, 0, 0, 41); esc = 6; break;
    case AC_ROB: case AC_VEH: case AC_GUN: case AC_BLD: case AC_ALARM: z_ui_press(a - AC_ROB); break;
    case AC_CHAT: z_chat_open(); break; case AC_MIC: z_chat_mic(!z_mic_on); break;
    }
}
static void mouse(int l, int r) {
    if (l != ml) { if (l) { edge = 0; z_showc = 1; push(0x400, z_cx, z_cy, 0, 0); } push(l ? 0x401 : 0x402, z_cx, z_cy, 1, 0); ml = l; }
    if (r != mr) { push(r ? 0x401 : 0x402, z_cx, z_cy, 3, 0); mr = r; }
}
/* alles loslassen (vor und nach dem Vita-Menue); gedrueckte Tasten zaehlen erst nach dem naechsten Druecken wieder */
void z_input_release(void) { mouse(0, 0); if (tch) { tch = 0; push(0x402, tx, ty, 1, 0); } if (edge) { edge = 0; push(0x400, z_cx, z_cy, 0, 0); } z_keep_held = 0; old = ~0u; block = 1; }
static u32 mute;       /* gesperrt, bis die Taste losgelassen wird */
void z_input_mute(void) { mute = ~0u; }
void z_input(const ZPad *p, float dt) {
    static int tw, tcap, talk; ZPad q = *p; mute &= p->b; q.b &= ~mute; if (p->touch && !tw) tcap = z_kb_hit(p->tx / 2.f, p->ty / 2.f); tw = p->touch;
    /* Chat-Tastatur offen: Tasten, Steuerkreuz und linker Stick gehoeren ihr; rechter Stick und Touch neben der Tastatur weiter dem Spiel */
    if (z_kb_on) {
        u32 k = q.b; if (q.lx < -.6f) k |= 1u << K_LEFT; if (q.lx > .6f) k |= 1u << K_RIGHT; if (q.ly < -.6f) k |= 1u << K_UP; if (q.ly > .6f) k |= 1u << K_DOWN;
        u32 both = 1u << K_START | 1u << K_SEL; if ((q.b & both) == both) z_kb_on = 0; else { z_kb_input(k, p->touch && tcap, p->tx / 2.f, p->ty / 2.f); q.b = 0; q.lx = q.ly = 0; } if (!z_kb_on) { z_ovl_dirty++; if (!q.b) z_input_mute(); }
    } else if (z_mp && (q.b >> K_SEL & 1)) {      /* SELECT + L Mikrofon, SELECT + R Chat */
        u32 n = q.b & ~old; int m = n >> K_L & 1, c = n >> K_R & 1; if (m || c) { combo = 1; mute |= q.b & (1u << K_L | 1u << K_R); q.b &= ~mute; if (m) z_chat_mic(!z_mic_on); else z_chat_open(); }
    }
    if (tcap) q.touch = 0; p = &q;
    u32 b = p->b; if (block) { if (b || p->touch) return; block = 0; old = 0; }
    u32 dn = b & ~old, up = old & ~b; old = b;
    if (esc && !--esc) push(0x301, 0, 0, 0, 41);
    /* START+SELECT */
    if ((b >> K_START & 1) && (b >> K_SEL & 1)) { if (!combo) z_want_menu = 1; combo = 1; }
    int l = 0, r = 0, slow = 0, tk = 0; z_keep_held = 0;
    for (int k = 0; k < 8; k++) {
        int a = zcfg.key[k], late = k == K_START || k == K_SEL;      /* diese beiden erst beim Loslassen, wegen START+SELECT */
        if (hold(a)) { if (b >> k & 1) { l |= a == AC_LEFT; r |= a == AC_RIGHT; slow |= a == AC_SLOW; z_keep_held |= a == AC_KEEP; tk |= a == AC_TALK; } }
        else if (late ? (up >> k & 1) && !combo : (dn >> k & 1)) fire(a);
    }
    if (tk != talk) { talk = tk; z_chat_mic(tk); }
    if (!(b >> K_START & 1) && !(b >> K_SEL & 1)) combo = 0;
    float lx = curve(p->lx), ly = curve(p->ly), rx = curve(p->rx), ry = curve(p->ry), sx = 0, sy = 0;
    if (zcfg.swap) { float a = lx, c = ly; lx = rx; ly = ry; rx = a; ry = c; }
    int dx = (int)(b >> K_RIGHT & 1) - (int)(b >> K_LEFT & 1), dy = (int)(b >> K_DOWN & 1) - (int)(b >> K_UP & 1);
    if (zcfg.dpad == 0) { if (dx) lx = dx * 0.35f; if (dy) ly = dy * 0.35f; }
    else if (zcfg.dpad == 1) { sx = dx; sy = dy; }
    else { if (dn >> K_UP & 1) fire(AC_ROB); if (dn >> K_RIGHT & 1) fire(AC_VEH); if (dn >> K_DOWN & 1) fire(AC_GUN); if (dn >> K_LEFT & 1) fire(AC_BLD); }
    if (zcfg.rstick == 0) { if (rx || ry) { sx = rx; sy = ry; } } else if (zcfg.rstick == 1) { lx += rx; ly += ry; }
    float sp = 15.f * zcfg.cspeed * (slow ? 0.35f : 1);
    /* kurz gedrueckt = Klick: Zeiger steht still, damit die Markierung genau dort landet; ab 0,25 s wird gezogen */
    static float press; press = ml ? press + dt : 0; if ((l && !ml) || (ml && press < 0.25f)) lx = ly = 0;
    if (lx || ly) { z_cx = lim(z_cx + lx * sp * dt, Z_VW - 1); z_cy = lim(z_cy + ly * sp * dt, Z_VH - 1); z_showc = 1; if (!edge) push(0x400, z_cx, z_cy, ml, 0); }
    mouse(l, r);
    /* Karte scrollen: das Spiel scrollt, wenn die Maus am Rand steht -> kurz dorthin melden */
    if (!ml && !tch) {
        if (sx || sy) { int ex = sx < -0.1f ? 0 : sx > 0.1f ? Z_VW - 1 : Z_VW / 2, ey = sy < -0.1f ? 0 : sy > 0.1f ? Z_VH - 1 : Z_VH / 2; edge = 1; push(0x400, ex, ey, 0, 0); }
        else if (edge) { edge = 0; push(0x400, z_cx, z_cy, 0, 0); }
    }
    if (p->touch) {
        int x = (int)lim(p->tx, Z_VW - 1), y = (int)lim(p->ty, Z_VH - 1);
        if (!tch) { tch = 1; tx = x; ty = y; z_showc = 0; push(0x400, x, y, 0, 0); push(0x401, x, y, 1, 0); }
        else if (x != tx || y != ty) { tx = x; ty = y; push(0x400, x, y, 1, 0); }
        z_cx = x; z_cy = y;
    } else if (tch) { tch = 0; push(0x402, tx, ty, 1, 0); tstage = 1; }
    else if (tstage) { tstage = 0; if (tx < 60 || ty < 60 || tx > Z_VW - 60 || ty > Z_VH - 60) { z_cx = Z_VW / 2; z_cy = Z_VH / 2; push(0x400, z_cx, z_cy, 0, 0); } } /* sonst scrollt die Karte weiter */
}
