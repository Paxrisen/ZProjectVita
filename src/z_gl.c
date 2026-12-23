/* OpenGL 1.x des Spiels -> vitaGL bzw. Mesa. Das Spiel rechnet mit Z_VW x Z_VH, gezeichnet wird plat_w x plat_h */
#include "z_host.h"
#ifdef Z_TRACE_SEQ
void seq(const char *n);
#define SEQ(n) seq(#n);
#else
#define SEQ(n)
#endif
#ifdef __vita__
#include <vitaGL.h>
#else
void glTexSubImage2D(unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
typedef unsigned GLenum, GLuint; typedef int GLint, GLsizei; typedef float GLfloat; typedef double GLdouble;
void glScissor(GLint, GLint, GLsizei, GLsizei), glViewport(GLint, GLint, GLsizei, GLsizei), glBindTexture(GLenum, GLuint), glTexParameteri(GLenum, GLenum, GLint);
void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *), glBlendFunc(GLenum, GLenum), glEnable(GLenum), glDisable(GLenum);
void glGenTextures(GLsizei, GLuint *), glDeleteTextures(GLsizei, const GLuint *), glEnableClientState(GLenum), glClear(GLenum), glClearColor(GLfloat, GLfloat, GLfloat, GLfloat);
void glDrawElements(GLenum, GLsizei, GLenum, const void *), glDrawArrays(GLenum, GLint, GLsizei), glOrtho(GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble);
void glColor4f(GLfloat, GLfloat, GLfloat, GLfloat), glColor4ub(u8, u8, u8, u8), glRotatef(GLfloat, GLfloat, GLfloat, GLfloat), glTranslatef(GLfloat, GLfloat, GLfloat);
void glMatrixMode(GLenum), glLineWidth(GLfloat), glVertexPointer(GLint, GLenum, GLsizei, const void *), glTexCoordPointer(GLint, GLenum, GLsizei, const void *);
void glPushMatrix(void), glPopMatrix(void), glLoadIdentity(void);
#endif
/* Zustand mitschreiben, damit der Mauszeiger gezeichnet werden kann, ohne das Spiel zu stoeren */
static struct { u32 a[4]; } vp, tp; static float col[4] = {1, 1, 1, 1}; static int en_tex, en_sc;
/* ---- Aufzeichnung des letzten Bildes: das Spiel zeichnet nur 17-mal pro Sekunde. In der Wartezeit wird dasselbe Bild
 * mit neuer Zeigerposition wiederholt (z_gl_replay), damit der Zeiger fluessig laeuft. */
enum { C_COL, C_EN, C_DIS, C_SCI, C_BLF, C_CLR, C_MM, C_ORTHO, C_ROT, C_TRA, C_PUSH, C_POP, C_ID, C_LW, C_TEX, C_DRAW, C_VP };
typedef struct { int op; float f[6]; int i[4]; } Cmd;
#define NCMD 1500
#define NRV 40000
static Cmd cl[NCMD]; static int ncl, rec_ok; static float rp[NRV * 2], rt[NRV * 2]; static int nrv;
static struct { float c[4]; int tex, sci, bl, bs, bd, s[4]; u32 t; } s0, st = {{1, 1, 1, 1}, 0, 0, 0, 1, 0, {0, 0, 960, 544}, 0};
static u32 real;                                         /* wirklich gebundene Textur */
static void run(const Cmd *c) {
    switch (c->op) {
    case C_COL: glColor4f(c->f[0], c->f[1], c->f[2], c->f[3]); break;
    case C_EN: glEnable(c->i[0]); break; case C_DIS: glDisable(c->i[0]); break;
    case C_SCI: glScissor(c->i[0], c->i[1], c->i[2], c->i[3]); break; case C_VP: glViewport(c->i[0], c->i[1], c->i[2], c->i[3]); break;
    case C_BLF: glBlendFunc(c->i[0], c->i[1]); break; case C_CLR: glClear(c->i[0]); break; case C_MM: glMatrixMode(c->i[0]); break;
    case C_ORTHO: glOrtho(c->f[0], c->f[1], c->f[2], c->f[3], c->f[4], c->f[5]); break;
    case C_ROT: glRotatef(c->f[0], c->f[1], c->f[2], c->f[3]); break; case C_TRA: glTranslatef(c->f[0], c->f[1], c->f[2]); break;
    case C_PUSH: glPushMatrix(); break; case C_POP: glPopMatrix(); break; case C_ID: glLoadIdentity(); break; case C_LW: glLineWidth(c->f[0]); break;
    case C_TEX: real = c->i[0]; glBindTexture(0xde1, real); break;
    case C_DRAW: glVertexPointer(2, 0x1406, 0, rp + 2 * c->i[1]); glTexCoordPointer(2, 0x1406, 0, rt + 2 * c->i[1]); glDrawArrays(c->i[0], 0, c->i[2]); break;
    }
}
static int direct;      /* 1: eigene Einblendung, gehoert nicht zum Bild des Spiels -> nicht aufzeichnen */
static void cmd(int op, const float *f, int nf, int a, int b, int c, int d) {
    Cmd k; memset(&k, 0, sizeof k); k.op = op; for (int j = 0; j < nf; j++) k.f[j] = f[j]; k.i[0] = a; k.i[1] = b; k.i[2] = c; k.i[3] = d;
    if (op == C_COL) memcpy(st.c, f, 16); else if (op == C_BLF) { st.bs = a; st.bd = b; } else if (op == C_SCI) memcpy(st.s, k.i, 16);
    else if (op == C_EN || op == C_DIS) { int on = op == C_EN; if (a == 0xde1) st.tex = on; else if (a == 0xc11) st.sci = on; else if (a == 0xbe2) st.bl = on; }
    else if (op == C_TEX) st.t = a;
    run(&k); if (direct) return; if (ncl < NCMD) cl[ncl++] = k; else rec_ok = 0;
}
static void track(u32 c, int on) { if (c == 0xde1) en_tex = on; else if (c == 0xc11) en_sc = on; }
/* vitaGL prueft Texturnummern nicht. Das Spiel bindet aber z. B. im ersten Bild (0x429040) eine noch nicht gesetzte Nummer:
 * PC-Treiber zeichnen dann einfach nichts, vitaGL stuerzt ab. Deshalb hier Buch fuehren und solche Zeichenbefehle auslassen. */
#define NTEX 16384
static u8 tst[NTEX]; static u32 cur;      /* tst: 0 unbekannt, 1 angelegt, 2 Bild vorhanden */
static int skipped; static u32 tsz[NTEX]; u32 z_tex_live;      /* Bytes der grossen Texturen */
static void tsize(u32 id, u32 n) { z_tex_live += n - tsz[id]; tsz[id] = n; }
int z_tex_count(int *own) { int n = 0; *own = 0; for (int k = 0; k < NTEX; k++) { n += tst[k] != 0; *own += tsz[k] != 0; } return n; }
ZStat zst;
/* ---- Sammeltextur und Buendelung ----
 * Das Spiel zeichnet pro Bild rund 2700 Kacheln, jede mit eigener kleiner Textur und eigenem Zeichenbefehl (vitaGL: ~500 ms).
 * Kleine Texturen kommen deshalb in grosse Seiten, aufeinanderfolgende Rechtecke in einen gemeinsamen Zeichenbefehl.
 * Rand: 1 Pixel wiederholt, damit lineare Filterung wie GL_CLAMP_TO_EDGE aussieht. */
#define PG 2048
#define NPG 3
#define AMAX 256
typedef struct { s16 pg, x, y, w, h; } Slot;            /* pg: Seite+1, 0 = keine */
static Slot slot[NTEX];
static u32 page[NPG]; static int npg, shy[NPG];          /* shy: naechste freie Zeile */
#ifdef __vita__
static u8 *pgmem[NPG];                                   /* direkter Zugriff auf den Texturspeicher */
#endif
typedef struct { s16 pg, y, h, x; } Shelf; static Shelf shelf[1024]; static int nsh;
static struct { Slot s; u32 fr; } freeq[NTEX]; static int nfq;
static u32 frameno;
static void rbind(u32 id) { if (real != id) cmd(C_TEX, 0, 0, id, 0, 0, 0); }
static void params(void) { glTexParameteri(0xde1, 0x2801, 0x2601); glTexParameteri(0xde1, 0x2800, 0x2601); glTexParameteri(0xde1, 0x2802, 0x812f); glTexParameteri(0xde1, 0x2803, 0x812f); }
static int newpage(void) {
    if (npg == NPG) return 0;
    glGenTextures(1, &page[npg]); rbind(page[npg]); glTexImage2D(0xde1, 0, 0x1908, PG, PG, 0, 0x1908, 0x1401, 0); params();
#ifdef __vita__
    pgmem[npg] = vglGetTexDataPointer(0xde1); if (!pgmem[npg]) { z_log("Sammeltextur: kein Speicher"); return 0; }
    memset(pgmem[npg], 0, PG * PG * 4);
#endif
    z_log("Sammeltextur %d angelegt", npg + 1); npg++; return 1;
}
static Slot slot_alloc(int w, int h) {
    for (int k = 0; k < nfq; k++) if (freeq[k].s.w == w && freeq[k].s.h == h && frameno - freeq[k].fr > 4) { Slot s = freeq[k].s; freeq[k] = freeq[--nfq]; return s; }
    int cw = w + 2, ch = h + 2; Slot s = {0, 0, 0, (s16)w, (s16)h};
    for (int k = 0; k < nsh; k++) if (shelf[k].h == ch && shelf[k].x + cw <= PG) { s.pg = shelf[k].pg + 1; s.x = shelf[k].x + 1; s.y = shelf[k].y + 1; shelf[k].x += cw; return s; }
    for (int p = 0; p <= npg && p < NPG; p++) {
        if (p == npg && !newpage()) break;
        if (shy[p] + ch <= PG && nsh < 1024) { shelf[nsh] = (Shelf){(s16)p, (s16)shy[p], (s16)ch, (s16)cw}; s.pg = p + 1; s.x = 1; s.y = shy[p] + 1; shy[p] += ch; nsh++; return s; }
    }
    static int once; if (!once++) z_log("Sammeltexturen voll"); return s;
}
static void slot_free(u32 id) { if (slot[id].pg && nfq < NTEX) { freeq[nfq].s = slot[id]; freeq[nfq++].fr = frameno; } slot[id].pg = 0; }
static void slot_write(Slot s, const u32 *px) {
    static u32 row[(AMAX + 2) * (AMAX + 2)]; int cw = s.w + 2;
#ifdef __vita__
    u32 *d = (u32 *)pgmem[s.pg - 1] + (s.y - 1) * PG + s.x - 1; int st = PG;
#else
    u32 *d = row; int st = cw;
#endif
    for (int y = -1; y <= s.h; y++) {
        const u32 *q = px + (y < 0 ? 0 : y >= s.h ? s.h - 1 : y) * s.w; u32 *o = d + (y + 1) * st;
        o[0] = q[0]; memcpy(o + 1, q, s.w * 4); o[s.w + 1] = q[s.w - 1];
    }
#ifndef __vita__
    rbind(page[s.pg - 1]); glTexSubImage2D(0xde1, 0, s.x - 1, s.y - 1, cw, s.h + 2, 0x1908, 0x1401, row);
#else
    (void)row; (void)cw;
#endif
}
/* Buendel */
#define NBV 6144
static float bp[NBV * 2], bt[NBV * 2]; static int nbv; static u32 btex;
static void draw_own(int mode, const float *p, const float *t, int n) {
    zst.real++;
    if (direct || nrv + n > NRV) { if (!direct) rec_ok = 0; glVertexPointer(2, 0x1406, 0, p); glTexCoordPointer(2, 0x1406, 0, t); glDrawArrays(mode, 0, n); return; }
    memcpy(rp + 2 * nrv, p, n * 8); memcpy(rt + 2 * nrv, t, n * 8); cmd(C_DRAW, 0, 0, mode, nrv, n, 0); nrv += n;
}
static void flush(void) { if (nbv) { rbind(btex); draw_own(4, bp, bt, nbv); nbv = 0; } }
static int ended;
void z_gl_frame(void) { flush(); frameno++; ended = 1; }
static void begin(void) { if (ended && !direct) { ended = 0; ncl = nrv = 0; rec_ok = 1; s0 = st; } }      /* erster Befehl eines neuen Bildes */
int z_gl_replay(void) {
    if (!ended || !rec_ok || !ncl) return 0;
    glColor4f(s0.c[0], s0.c[1], s0.c[2], s0.c[3]); if (s0.tex) glEnable(0xde1); else glDisable(0xde1); if (s0.sci) glEnable(0xc11); else glDisable(0xc11);
    if (s0.bl) glEnable(0xbe2); else glDisable(0xbe2); glBlendFunc(s0.bs, s0.bd); glScissor(s0.s[0], s0.s[1], s0.s[2], s0.s[3]); real = s0.t; glBindTexture(0xde1, real);
    for (int k = 0; k < ncl; k++) run(&cl[k]);
    return 1;
}
static void bind(u32 id) { cur = id; }
/* alle Zeichenbefehle des Spiels: Punkte einsammeln (idx = 0: fortlaufend ab first) */
#ifdef Z_TRACE_SEQ
#include <execinfo.h>
int z_bt;
#endif
static void draw(u32 mode, int n, u32 idx, int first) {
#ifdef Z_TRACE_SEQ
    if (z_bt) { void *b[24]; int c = backtrace(b, 24); fprintf(stderr, "BT %u %d %.0f,%.0f", mode, n, MF(vp.a[3] + 8 * (idx ? M16(idx) : (u32)first)), MF(vp.a[3] + 8 * (idx ? M16(idx) : (u32)first) + 4)); for (int k = 2; k < c; k++) fprintf(stderr, " %lx", (long)(uintptr_t)b[k]); fprintf(stderr, "\n"); }
#endif
    if (z_supp) return;
    if (n <= 0 || n > 1024) { if (n > 0) z_log("Zeichnen: %d Punkte", n); return; }
    if (vp.a[0] != 2 || vp.a[1] != 0x1406 || tp.a[0] != 2 || tp.a[1] != 0x1406) { z_log("Zeichnen: unerwartetes Format"); return; }
    u32 vs = vp.a[2] ? vp.a[2] : 8, ts = tp.a[2] ? tp.a[2] : 8, tex = 0; static float p[2048], q[2048]; const Slot *s = 0;
    if (en_tex) {
        if (cur >= NTEX || !cur || tst[cur] != 2) { if (skipped++ < 20) z_log("Zeichnen ausgelassen: Textur %x nicht bereit", (unsigned)cur); return; }
        s = &slot[cur]; tex = s->pg ? page[s->pg - 1] : cur;
    }
    for (int k = 0; k < n; k++) {
        u32 i = idx ? M16(idx + 2 * k) : (u32)(first + k), a = vp.a[3] + i * vs, b = tp.a[3] + i * ts;
        p[2 * k] = MF(a); p[2 * k + 1] = MF(a + 4);
        if (tex) { float u = MF(b), v = MF(b + 4);
            if (s->pg) { u = u < 0 ? 0 : u > 1 ? 1 : u; v = v < 0 ? 0 : v > 1 ? 1 : v; u = (s->x + u * s->w) / PG; v = (s->y + v * s->h) / PG; }
            q[2 * k] = u; q[2 * k + 1] = v; }
        else q[2 * k] = q[2 * k + 1] = 0;
    }
    if (tex && (mode == 5 || mode == 4) && n >= 3) {
        if (tex != btex || nbv + 3 * n > NBV) flush();
        btex = tex; int m = mode == 5 ? n - 2 : n / 3;
        for (int k = 0; k < m; k++) for (int j = 0; j < 3; j++) { int e = (mode == 5 ? k : 3 * k) + j; bp[2 * nbv] = p[2 * e]; bp[2 * nbv + 1] = p[2 * e + 1]; bt[2 * nbv] = q[2 * e]; bt[2 * nbv++ + 1] = q[2 * e + 1]; }
        return;
    }
    flush(); if (tex) rbind(tex); draw_own(mode, p, q, n);
}
/* Wohin das Spielbild gezeichnet wird (Pixel, y von oben). Mit Original-Leisten kleiner als der Bildschirm */
float z_tx, z_ty, z_tw = 960, z_th = 544; int z_supp;
static void sc(int *x, int *y, int *w, int *h) {   /* Rechteck umrechnen, Raender mitnehmen */
    float fx = z_tw / Z_VW, fy = z_th / z_gh, by = plat_h - z_ty - z_th;      /* by: Unterkante, GL zaehlt von unten */
    int x1 = (int)ceilf(z_tx + (*x + *w) * fx - .01f), y1 = (int)ceilf(by + (*y + *h) * fy - .01f);
    *x = (int)floorf(z_tx + *x * fx + .01f); *y = (int)floorf(by + *y * fy + .01f);
    *x = *x < 0 ? 0 : *x; *y = *y < 0 ? 0 : *y; x1 = x1 > plat_w ? plat_w : x1; y1 = y1 > plat_h ? plat_h : y1;
    *w = x1 > *x ? x1 - *x : 0; *h = y1 > *y ? y1 - *y : 0;
}
void imp_glScissor(void) { SEQ(glScissor) begin(); flush(); int x = A(0), y = A(1), w = A(2), h = A(3); sc(&x, &y, &w, &h); cmd(C_SCI, 0, 0, x, y, w, h); RETS(0, 4); }
/* Zielbereich wechseln: ganzes Spielbild nach (x,y,w,h), darf ueber den Bildschirm hinausragen */
void z_target(float x, float y, float w, float h) { flush(); z_tx = x; z_ty = y; z_tw = w; z_th = h; cmd(C_VP, 0, 0, (int)lroundf(x), (int)lroundf(plat_h - y - h), (int)lroundf(w), (int)lroundf(h)); }
void imp_glViewport(void) { SEQ(glViewport) begin(); z_target(z_tx, z_ty, z_tw, z_th); RETS(0, 4); }   /* z_vp: Spiel nimmt immer das ganze Fenster */
void imp_glBindTexture(void) { SEQ(glBindTexture) begin(); zst.bind++; if (A(0) == 0xde1) bind(A(1)); RETS(0, 2); }
void imp_glTexImage2D(void) {
    SEQ(glTexImage2D) begin(); s32 w = A(3), h = A(4); u32 px = A(8);
    if (w <= 0 || h <= 0 || !cur || cur >= NTEX || !tst[cur] || A(1)) { z_log("Textur verworfen: Nr. %x, %d x %d", (unsigned)cur, (int)w, (int)h); RETS(0, 9); return; }
    zst.up++; zst.upb += w * h * 4;
    slot_free(cur);                                   /* alter Platz wird erst nach einigen Bildern neu benutzt */
    if (px && w <= AMAX && h <= AMAX && A(6) == 0x1908 && A(7) == 0x1401) {
        Slot s = slot_alloc(w, h);
        if (s.pg) { slot[cur] = s; slot_write(s, PTR(px)); tst[cur] = 2; tsize(cur, 0); RETS(0, 9); return; }
    }
    if (nbv && btex == cur) flush();
    rbind(cur); glTexImage2D(0xde1, 0, 0x1908, w, h, 0, A(6), A(7), px ? PTR(px) : 0); params(); tst[cur] = 2; tsize(cur, w * h * 4); RETS(0, 9);
}
void imp_glTexParameteri(void) { SEQ(glTexParameteri) RETS(0, 3); }
void imp_glBlendFunc(void) { SEQ(glBlendFunc) begin(); flush(); cmd(C_BLF, 0, 0, A(0), A(1), 0, 0); RETS(0, 2); }
void imp_glEnable(void) { SEQ(glEnable) begin(); u32 c = A(0); if (!(c == 0xde1 && en_tex) && !(c == 0xc11 && en_sc)) { flush(); track(c, 1); cmd(C_EN, 0, 0, c, 0, 0, 0); } RETS(0, 1); }
void imp_glDisable(void) { SEQ(glDisable) begin(); u32 c = A(0); if (!(c == 0xde1 && !en_tex) && !(c == 0xc11 && !en_sc)) { flush(); track(c, 0); cmd(C_DIS, 0, 0, c, 0, 0, 0); } RETS(0, 1); }
void imp_glGenTextures(void) { SEQ(glGenTextures) u32 n = A(0), p = A(1); zst.gen += n; glGenTextures(n, PTR(p)); for (u32 k = 0; k < n; k++) { u32 id = M32(p + 4 * k); if (id < NTEX) tst[id] = 1; } RETS(0, 2); }
void imp_glDeleteTextures(void) { SEQ(glDeleteTextures) begin(); u32 n = A(0), p = A(1); for (u32 k = 0; k < n; k++) { GLuint id = M32(p + 4 * k); if (id && id < NTEX && tst[id]) { if (nbv && btex == id) flush(); slot_free(id); tsize(id, 0); tst[id] = 0; if (cur == id) cur = 0; if (real == id) rbind(0); glDeleteTextures(1, &id); } } RETS(0, 2); }
void imp_glEnableClientState(void) { SEQ(glEnableClientState) glEnableClientState(A(0)); RETS(0, 1); }
void imp_glClear(void) { SEQ(glClear) begin(); flush(); cmd(C_CLR, 0, 0, A(0), 0, 0, 0); RETS(0, 1); }
void imp_glClearColor(void) { SEQ(glClearColor) glClearColor(AF(0), AF(1), AF(2), AF(3)); RETS(0, 4); }
void imp_glDrawElements(void) { SEQ(glDrawElements) begin(); zst.el++; zst.elv += A(1); zst.elx++; draw(A(0), A(1), A(3), 0); RETS(0, 4); }
void imp_glDrawArrays(void) { SEQ(glDrawArrays) begin(); zst.ar++; zst.arv += A(2); draw(A(0), A(2), 0, A(1)); RETS(0, 3); }
void imp_glOrtho(void) { SEQ(glOrtho) begin(); flush(); float f[6]; for (int k = 0; k < 6; k++) f[k] = (float)AD(2 * k); cmd(C_ORTHO, f, 6, 0, 0, 0, 0); RETS(0, 12); }
void imp_glColor4f(void) { SEQ(glColor4f) begin(); flush(); for (int k = 0; k < 4; k++) col[k] = AF(k); cmd(C_COL, col, 4, 0, 0, 0, 0); RETS(0, 4); }
void imp_glColor4ub(void) { SEQ(glColor4ub) begin(); flush(); for (int k = 0; k < 4; k++) col[k] = (u8)A(k) / 255.f; cmd(C_COL, col, 4, 0, 0, 0, 0); RETS(0, 4); }
void imp_glRotatef(void) { SEQ(glRotatef) begin(); flush(); float f[4] = {AF(0), AF(1), AF(2), AF(3)}; cmd(C_ROT, f, 4, 0, 0, 0, 0); RETS(0, 4); }
void imp_glTranslatef(void) { SEQ(glTranslatef) begin(); flush(); float f[3] = {AF(0), AF(1), AF(2)}; cmd(C_TRA, f, 3, 0, 0, 0, 0); RETS(0, 3); }
void imp_glMatrixMode(void) { SEQ(glMatrixMode) begin(); flush(); cmd(C_MM, 0, 0, A(0), 0, 0, 0); RETS(0, 1); }
void imp_glLineWidth(void) { SEQ(glLineWidth) begin(); flush(); float f = AF(0); cmd(C_LW, &f, 1, 0, 0, 0, 0); RETS(0, 1); }
void imp_glVertexPointer(void) { SEQ(glVertexPointer) memcpy(vp.a, PTR(cpu.esp + 4), 16); RETS(0, 4); }
void imp_glTexCoordPointer(void) { SEQ(glTexCoordPointer) memcpy(tp.a, PTR(cpu.esp + 4), 16); RETS(0, 4); }
void imp_glPushMatrix(void) { SEQ(glPushMatrix) begin(); flush(); cmd(C_PUSH, 0, 0, 0, 0, 0, 0); RETS(0, 0); }
void imp_glPopMatrix(void) { SEQ(glPopMatrix) begin(); flush(); cmd(C_POP, 0, 0, 0, 0, 0, 0); RETS(0, 0); }
void imp_glLoadIdentity(void) { SEQ(glLoadIdentity) begin(); flush(); cmd(C_ID, 0, 0, 0, 0, 0, 0); RETS(0, 0); }
#ifdef Z_TRACE_SEQ
int z_seq; void seq(const char *n) { u32 a[4]; memcpy(a, PTR(cpu.esp + 4), 16); if (z_seq) fprintf(stderr, "Q %s %x %x %x %x\n", n, a[0], a[1], a[2], a[3]); }
#endif
/* Eigener Mauszeiger (Windows hat ihn sonst gezeichnet). x, y in Z_VW x Z_VH */
void z_draw_cursor(int cx, int cy) {
    static const float sh[7][2] = {{0, 0}, {0, 44}, {10, 34}, {17, 50}, {25, 46}, {18, 31}, {32, 31}};
    static const u8 tri[5][3] = {{0, 1, 2}, {0, 2, 5}, {0, 5, 6}, {2, 3, 4}, {2, 4, 5}};
    static float buf[2][30];
    if (!vp.a[3]) return;
    glDisable(0xc11); glDisable(0xde1);
    glViewport(0, 0, plat_w, plat_h);      /* Zeiger gilt fuer den ganzen Bildschirm, nicht nur fuer den Ausschnitt des Spiels (Original-Oberflaeche) */
    glMatrixMode(0x1701); glPushMatrix(); glLoadIdentity(); glOrtho(0, Z_VW, Z_VH, 0, -1, 1);
    glMatrixMode(0x1700); glPushMatrix(); glLoadIdentity();
    for (int pass = 0; pass < 2; pass++) {
        float s = pass ? 1.0f : 1.28f, ox = pass ? 0 : -4, oy = pass ? 0 : -6; int n = 0;
        for (int k = 0; k < 5; k++) for (int j = 0; j < 3; j++) { buf[pass][n++] = cx + ox + sh[tri[k][j]][0] * s; buf[pass][n++] = cy + oy + sh[tri[k][j]][1] * s; }
        glVertexPointer(2, 0x1406, 0, buf[pass]); glTexCoordPointer(2, 0x1406, 0, buf[pass]);
        if (pass) glColor4f(1, 1, 1, 1); else glColor4f(0, 0, 0, 1);
        glDrawArrays(4, 0, 15);
    }
    glMatrixMode(0x1701); glPopMatrix(); glMatrixMode(0x1700); glPopMatrix();
    glColor4f(col[0], col[1], col[2], col[3]); if (en_tex) glEnable(0xde1); if (en_sc) glEnable(0xc11);
    glViewport((int)lroundf(z_tx), (int)lroundf(plat_h - z_ty - z_th), (int)lroundf(z_tw), (int)lroundf(z_th));
}

/* ---- Eigene Oberflaeche: Bilder in Bildschirmpunkten 960x544 */
static Slot ui[400]; static int nui; static float uc[4]; static int utex, usci;
void z_ui_begin(void) {
    begin(); flush(); memcpy(uc, col, 16); utex = en_tex; usci = en_sc; static const float o[6] = {0, 960, 544, 0, -1, 1}, w[4] = {1, 1, 1, 1};
    cmd(C_VP, 0, 0, 0, 0, plat_w, plat_h); cmd(C_DIS, 0, 0, 0xc11, 0, 0, 0); cmd(C_EN, 0, 0, 0xde1, 0, 0, 0); cmd(C_EN, 0, 0, 0xbe2, 0, 0, 0); cmd(C_COL, w, 4, 0, 0, 0, 0);
    cmd(C_MM, 0, 0, 0x1701, 0, 0, 0); cmd(C_PUSH, 0, 0, 0, 0, 0, 0); cmd(C_ID, 0, 0, 0, 0, 0, 0); cmd(C_ORTHO, o, 6, 0, 0, 0, 0);
    cmd(C_MM, 0, 0, 0x1700, 0, 0, 0); cmd(C_PUSH, 0, 0, 0, 0, 0, 0); cmd(C_ID, 0, 0, 0, 0, 0, 0);
}
void z_ui_end(void) {
    flush(); cmd(C_MM, 0, 0, 0x1701, 0, 0, 0); cmd(C_POP, 0, 0, 0, 0, 0, 0); cmd(C_MM, 0, 0, 0x1700, 0, 0, 0); cmd(C_POP, 0, 0, 0, 0, 0, 0);
    cmd(C_COL, uc, 4, 0, 0, 0, 0); if (!utex) cmd(C_DIS, 0, 0, 0xde1, 0, 0, 0); if (usci) cmd(C_EN, 0, 0, 0xc11, 0, 0, 0);
    z_target(z_tx, z_ty, z_tw, z_th);
}
/* Bild anlegen (RGBA, hoechstens 256x256) bzw. mit id >= 0 ersetzen */
int z_ui_image(int id, const u32 *px, int w, int h) {
    begin(); if (id < 0) { if (nui == 400) return -1; id = nui++; } else if (ui[id].pg && nfq < NTEX) { freeq[nfq].s = ui[id]; freeq[nfq++].fr = frameno; }
    ui[id] = slot_alloc(w, h); if (ui[id].pg) slot_write(ui[id], px); return id;
}
void z_ui_draw(int id, float sx, float sy, float sw, float sh, float x, float y, float w, float h) {     /* Teil (s*) des Bildes nach (x,y,w,h) */
    if (id < 0 || !ui[id].pg) return;
    const Slot *s = &ui[id]; u32 tex = page[s->pg - 1]; if (tex != btex || nbv + 6 > NBV) flush();
    btex = tex; float u0 = (s->x + sx) / PG, v0 = (s->y + sy) / PG, u1 = (s->x + sx + sw) / PG, v1 = (s->y + sy + sh) / PG;
    float P_[12] = {x, y, x + w, y, x, y + h, x + w, y, x + w, y + h, x, y + h}, T_[12] = {u0, v0, u1, v0, u0, v1, u1, v0, u1, v1, u0, v1};
    memcpy(bp + 2 * nbv, P_, 48); memcpy(bt + 2 * nbv, T_, 48); nbv += 6;
}
void z_ui_color(float r, float g, float b, float a) { float f[4] = {r * a, g * a, b * a, a}; flush(); cmd(C_COL, f, 4, 0, 0, 0, 0); }
static int obl, obs, obd;
void z_ovl_begin(void) { flush(); direct = 1; obl = st.bl; obs = st.bs; obd = st.bd; z_ui_begin(); cmd(C_BLF, 0, 0, 1, 0x303, 0, 0); }      /* wie das Spiel: Farben sind schon mit der Deckung malgenommen */
void z_ovl_end(void) { z_ui_end(); cmd(C_BLF, 0, 0, obs, obd, 0, 0); if (!obl) cmd(C_DIS, 0, 0, 0xbe2, 0, 0, 0); direct = 0; }
void z_ui_blend(int on) { static int s, d; flush(); if (on) { s = st.bs; d = st.bd; cmd(C_BLF, 0, 0, 1, 0x303, 0, 0); } else cmd(C_BLF, 0, 0, s, d, 0, 0); }
/* Textur des Spiels (tw x th Punkte) zeichnen, egal ob sie in der Sammeltextur liegt */
void z_ui_tex(u32 id, int tw, int th, float sx, float sy, float sw, float sh, float x, float y, float w, float h) {
    if (!id || id >= NTEX || !tw || !th || (!slot[id].pg && tst[id] != 2)) return;
    const Slot *s = &slot[id]; u32 tex = s->pg ? page[s->pg - 1] : id; if (tex != btex || nbv + 6 > NBV) flush();
    btex = tex; float ox = s->pg ? s->x : 0, oy = s->pg ? s->y : 0, fx = s->pg ? (float)s->w / tw / PG : 1.f / tw, fy = s->pg ? (float)s->h / th / PG : 1.f / th;
    if (s->pg) { ox /= PG; oy /= PG; }
    float u0 = ox + sx * fx, v0 = oy + sy * fy, u1 = ox + (sx + sw) * fx, v1 = oy + (sy + sh) * fy;
    float P_[12] = {x, y, x + w, y, x, y + h, x + w, y, x + w, y + h, x, y + h}, T_[12] = {u0, v0, u1, v0, u0, v1, u1, v0, u1, v1, u0, v1};
    memcpy(bp + 2 * nbv, P_, 48); memcpy(bt + 2 * nbv, T_, 48); nbv += 6;
}
