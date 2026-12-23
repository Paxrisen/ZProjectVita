/* OpenGL 1.x des Spiels -> vitaGL bzw. Mesa. Das Spiel rechnet mit Z_VW x Z_VH, gezeichnet wird plat_w x plat_h */
#include "z_host.h"
#ifdef __vita__
#include <vitaGL.h>
#else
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
static void sc(int *x, int *y, int *w, int *h) {   /* Rechteck ganzzahlig umrechnen, Raender mitnehmen */
    int x1 = *x + *w, y1 = *y + *h;
    *x = *x * plat_w / Z_VW; *y = *y * plat_h / Z_VH; x1 = (x1 * plat_w + Z_VW - 1) / Z_VW; y1 = (y1 * plat_h + Z_VH - 1) / Z_VH;
    *w = x1 > *x ? x1 - *x : 0; *h = y1 > *y ? y1 - *y : 0;
}
void imp_glScissor(void) { int x = A(0), y = A(1), w = A(2), h = A(3); sc(&x, &y, &w, &h); glScissor(x, y, w, h); RETS(0, 4); }
void imp_glViewport(void) { int x = A(0), y = A(1), w = A(2), h = A(3); sc(&x, &y, &w, &h); glViewport(x, y, w, h); RETS(0, 4); }
void imp_glBindTexture(void) { glBindTexture(A(0), A(1)); RETS(0, 2); }
void imp_glTexImage2D(void) { u32 f = A(2) == 4 ? 0x1908 : A(2); 
#ifdef Z_TRACE_GL
    fprintf(stderr, "tex lvl=%d if=%x %dx%d f=%x t=%x %x\n", A(1), A(2), A(3), A(4), A(6), A(7), A(8));
#endif
    glTexImage2D(A(0), A(1), f, A(3), A(4), 0, A(6), A(7), A(8) ? PTR(A(8)) : 0); RETS(0, 9); }
void imp_glTexParameteri(void) { glTexParameteri(A(0), A(1), A(2)); RETS(0, 3); }
void imp_glBlendFunc(void) { glBlendFunc(A(0), A(1)); RETS(0, 2); }
void imp_glEnable(void) { track(A(0), 1); glEnable(A(0)); RETS(0, 1); }
void imp_glDisable(void) { track(A(0), 0); glDisable(A(0)); RETS(0, 1); }
void imp_glGenTextures(void) { glGenTextures(A(0), PTR(A(1))); RETS(0, 2); }
void imp_glDeleteTextures(void) { glDeleteTextures(A(0), PTR(A(1))); RETS(0, 2); }
void imp_glEnableClientState(void) { glEnableClientState(A(0)); RETS(0, 1); }
void imp_glClear(void) { glClear(A(0)); RETS(0, 1); }
void imp_glClearColor(void) { glClearColor(AF(0), AF(1), AF(2), AF(3)); RETS(0, 4); }
void imp_glDrawElements(void) { glDrawElements(A(0), A(1), A(2), PTR(A(3))); RETS(0, 4); }
#ifdef Z_TRACE_GL
#define TR(m) do { static u32 seen; if (!(seen >> (m) & 1)) { seen |= 1u << (m); fprintf(stderr, "zeichenart %u\n", (m)); } } while (0)
#else
#define TR(m)
#endif
void imp_glDrawArrays(void) { TR(A(0)); glDrawArrays(A(0), A(1), A(2)); RETS(0, 3); }
void imp_glOrtho(void) { glOrtho(AD(0), AD(2), AD(4), AD(6), AD(8), AD(10)); RETS(0, 12); }
void imp_glColor4f(void) { for (int k = 0; k < 4; k++) col[k] = AF(k); glColor4f(AF(0), AF(1), AF(2), AF(3)); RETS(0, 4); }
void imp_glColor4ub(void) { for (int k = 0; k < 4; k++) col[k] = (u8)A(k) / 255.f; glColor4ub(A(0), A(1), A(2), A(3)); RETS(0, 4); }
void imp_glRotatef(void) { glRotatef(AF(0), AF(1), AF(2), AF(3)); RETS(0, 4); }
void imp_glTranslatef(void) { glTranslatef(AF(0), AF(1), AF(2)); RETS(0, 3); }
void imp_glMatrixMode(void) { glMatrixMode(A(0)); RETS(0, 1); }
void imp_glLineWidth(void) { glLineWidth(AF(0)); RETS(0, 1); }
void imp_glVertexPointer(void) { memcpy(vp.a, PTR(cpu.esp + 4), 16); glVertexPointer(A(0), A(1), A(2), PTR(A(3))); RETS(0, 4); }
void imp_glTexCoordPointer(void) { memcpy(tp.a, PTR(cpu.esp + 4), 16); glTexCoordPointer(A(0), A(1), A(2), PTR(A(3))); RETS(0, 4); }
void imp_glPushMatrix(void) { glPushMatrix(); RETS(0, 0); }
void imp_glPopMatrix(void) { glPopMatrix(); RETS(0, 0); }
void imp_glLoadIdentity(void) { glLoadIdentity(); RETS(0, 0); }
/* Eigener Mauszeiger (Windows hat ihn sonst gezeichnet). x, y in Z_VW x Z_VH */
void z_draw_cursor(int cx, int cy) {
    static const float sh[7][2] = {{0, 0}, {0, 44}, {10, 34}, {17, 50}, {25, 46}, {18, 31}, {32, 31}};
    static const u8 tri[5][3] = {{0, 1, 2}, {0, 2, 5}, {0, 5, 6}, {2, 3, 4}, {2, 4, 5}};
    static float buf[2][30];
    if (!vp.a[3]) return;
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
    glVertexPointer(vp.a[0], vp.a[1], vp.a[2], PTR(vp.a[3])); glTexCoordPointer(tp.a[0], tp.a[1], tp.a[2], PTR(tp.a[3]));
    glColor4f(col[0], col[1], col[2], col[3]); if (en_tex) glEnable(0xde1); if (en_sc) glEnable(0xc11);
}
