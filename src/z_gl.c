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
static void track(u32 c, int on) { if (c == 0xde1) en_tex = on; else if (c == 0xc11) en_sc = on; }
/* vitaGL prueft Texturnummern nicht. Das Spiel bindet aber z. B. im ersten Bild (0x429040) eine noch nicht gesetzte Nummer:
 * PC-Treiber zeichnen dann einfach nichts, vitaGL stuerzt ab. Deshalb hier Buch fuehren und solche Zeichenbefehle auslassen. */
#define NTEX 16384
static u8 tst[NTEX]; static u32 cur;      /* tst: 0 unbekannt, 1 angelegt, 2 Bild vorhanden */
static int skipped;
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
static u32 real;                                         /* wirklich gebundene Textur */
static void rbind(u32 id) { if (real != id) { real = id; glBindTexture(0xde1, id); } }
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
static void draw_own(int mode, const float *p, const float *t, int n) { glVertexPointer(2, 0x1406, 0, p); glTexCoordPointer(2, 0x1406, 0, t); glDrawArrays(mode, 0, n); zst.real++; }
static void flush(void) { if (nbv) { rbind(btex); draw_own(4, bp, bt, nbv); nbv = 0; } }
void z_gl_frame(void) { flush(); frameno++; }
static void bind(u32 id) { cur = id; }
/* alle Zeichenbefehle des Spiels: Punkte einsammeln (idx = 0: fortlaufend ab first) */
static void draw(u32 mode, int n, u32 idx, int first) {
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
static void sc(int *x, int *y, int *w, int *h) {   /* Rechteck ganzzahlig umrechnen, Raender mitnehmen */
    int x1 = *x + *w, y1 = *y + *h;
    *x = *x * plat_w / Z_VW; *y = *y * plat_h / Z_VH; x1 = (x1 * plat_w + Z_VW - 1) / Z_VW; y1 = (y1 * plat_h + Z_VH - 1) / Z_VH;
    *x = *x < 0 ? 0 : *x; *y = *y < 0 ? 0 : *y; x1 = x1 > plat_w ? plat_w : x1; y1 = y1 > plat_h ? plat_h : y1;
    *w = x1 > *x ? x1 - *x : 0; *h = y1 > *y ? y1 - *y : 0;
}
void imp_glScissor(void) { SEQ(glScissor) flush(); int x = A(0), y = A(1), w = A(2), h = A(3); sc(&x, &y, &w, &h); glScissor(x, y, w, h); RETS(0, 4); }
void imp_glViewport(void) { SEQ(glViewport) flush(); int x = A(0), y = A(1), w = A(2), h = A(3); sc(&x, &y, &w, &h); glViewport(x, y, w, h); RETS(0, 4); }
void imp_glBindTexture(void) { SEQ(glBindTexture) zst.bind++; if (A(0) == 0xde1) bind(A(1)); RETS(0, 2); }
void imp_glTexImage2D(void) {
    SEQ(glTexImage2D) s32 w = A(3), h = A(4); u32 px = A(8);
    if (w <= 0 || h <= 0 || !cur || cur >= NTEX || !tst[cur] || A(1)) { z_log("Textur verworfen: Nr. %x, %d x %d", (unsigned)cur, (int)w, (int)h); RETS(0, 9); return; }
    zst.up++; zst.upb += w * h * 4;
    slot_free(cur);                                   /* alter Platz wird erst nach einigen Bildern neu benutzt */
    if (px && w <= AMAX && h <= AMAX && A(6) == 0x1908 && A(7) == 0x1401) {
        Slot s = slot_alloc(w, h);
        if (s.pg) { slot[cur] = s; slot_write(s, PTR(px)); tst[cur] = 2; RETS(0, 9); return; }
    }
    if (nbv && btex == cur) flush();
    rbind(cur); glTexImage2D(0xde1, 0, 0x1908, w, h, 0, A(6), A(7), px ? PTR(px) : 0); params(); tst[cur] = 2; RETS(0, 9);
}
void imp_glTexParameteri(void) { SEQ(glTexParameteri) RETS(0, 3); }
void imp_glBlendFunc(void) { SEQ(glBlendFunc) flush(); glBlendFunc(A(0), A(1)); RETS(0, 2); }
void imp_glEnable(void) { SEQ(glEnable) u32 c = A(0); if (!(c == 0xde1 && en_tex) && !(c == 0xc11 && en_sc)) { flush(); track(c, 1); glEnable(c); } RETS(0, 1); }
void imp_glDisable(void) { SEQ(glDisable) u32 c = A(0); if (!(c == 0xde1 && !en_tex) && !(c == 0xc11 && !en_sc)) { flush(); track(c, 0); glDisable(c); } RETS(0, 1); }
void imp_glGenTextures(void) { SEQ(glGenTextures) u32 n = A(0), p = A(1); zst.gen += n; glGenTextures(n, PTR(p)); for (u32 k = 0; k < n; k++) { u32 id = M32(p + 4 * k); if (id < NTEX) tst[id] = 1; } RETS(0, 2); }
void imp_glDeleteTextures(void) { SEQ(glDeleteTextures) u32 n = A(0), p = A(1); for (u32 k = 0; k < n; k++) { GLuint id = M32(p + 4 * k); if (id && id < NTEX && tst[id]) { if (nbv && btex == id) flush(); slot_free(id); tst[id] = 0; if (cur == id) cur = 0; if (real == id) rbind(0); glDeleteTextures(1, &id); } } RETS(0, 2); }
void imp_glEnableClientState(void) { SEQ(glEnableClientState) glEnableClientState(A(0)); RETS(0, 1); }
void imp_glClear(void) { SEQ(glClear) flush(); glClear(A(0)); RETS(0, 1); }
void imp_glClearColor(void) { SEQ(glClearColor) glClearColor(AF(0), AF(1), AF(2), AF(3)); RETS(0, 4); }
void imp_glDrawElements(void) { SEQ(glDrawElements) zst.el++; zst.elv += A(1); draw(A(0), A(1), A(3), 0); RETS(0, 4); }
void imp_glDrawArrays(void) { SEQ(glDrawArrays) zst.ar++; zst.arv += A(2); draw(A(0), A(2), 0, A(1)); RETS(0, 3); }
void imp_glOrtho(void) { SEQ(glOrtho) flush(); glOrtho(AD(0), AD(2), AD(4), AD(6), AD(8), AD(10)); RETS(0, 12); }
void imp_glColor4f(void) { SEQ(glColor4f) flush(); for (int k = 0; k < 4; k++) col[k] = AF(k); glColor4f(AF(0), AF(1), AF(2), AF(3)); RETS(0, 4); }
void imp_glColor4ub(void) { SEQ(glColor4ub) flush(); for (int k = 0; k < 4; k++) col[k] = (u8)A(k) / 255.f; glColor4ub(A(0), A(1), A(2), A(3)); RETS(0, 4); }
void imp_glRotatef(void) { SEQ(glRotatef) flush(); glRotatef(AF(0), AF(1), AF(2), AF(3)); RETS(0, 4); }
void imp_glTranslatef(void) { SEQ(glTranslatef) flush(); glTranslatef(AF(0), AF(1), AF(2)); RETS(0, 3); }
void imp_glMatrixMode(void) { SEQ(glMatrixMode) flush(); glMatrixMode(A(0)); RETS(0, 1); }
void imp_glLineWidth(void) { SEQ(glLineWidth) flush(); glLineWidth(AF(0)); RETS(0, 1); }
void imp_glVertexPointer(void) { SEQ(glVertexPointer) memcpy(vp.a, PTR(cpu.esp + 4), 16); RETS(0, 4); }
void imp_glTexCoordPointer(void) { SEQ(glTexCoordPointer) memcpy(tp.a, PTR(cpu.esp + 4), 16); RETS(0, 4); }
void imp_glPushMatrix(void) { SEQ(glPushMatrix) flush(); glPushMatrix(); RETS(0, 0); }
void imp_glPopMatrix(void) { SEQ(glPopMatrix) flush(); glPopMatrix(); RETS(0, 0); }
void imp_glLoadIdentity(void) { SEQ(glLoadIdentity) flush(); glLoadIdentity(); RETS(0, 0); }
#ifdef Z_TRACE_SEQ
int z_seq; void seq(const char *n) { u32 a[4]; memcpy(a, PTR(cpu.esp + 4), 16); if (z_seq) fprintf(stderr, "Q %s %x %x %x %x\n", n, a[0], a[1], a[2], a[3]); }
#endif
/* Eigener Mauszeiger (Windows hat ihn sonst gezeichnet). x, y in Z_VW x Z_VH */
void z_draw_cursor(int cx, int cy) {
    static const float sh[7][2] = {{0, 0}, {0, 44}, {10, 34}, {17, 50}, {25, 46}, {18, 31}, {32, 31}};
    static const u8 tri[5][3] = {{0, 1, 2}, {0, 2, 5}, {0, 5, 6}, {2, 3, 4}, {2, 4, 5}};
    static float buf[2][30];
    if (!vp.a[3]) return;
    flush();
    glDisable(0xc11); glDisable(0xde1);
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
}
