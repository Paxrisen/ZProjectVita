/* Gemeinsame Helfer der Laufzeit (Ersatz fuer SDL2, OpenGL, MSVCR110, WS2_32, KERNEL32) */
#ifndef Z_HOST_H
#define Z_HOST_H
#include "z_rt.h"
#include "z_table.h"
#include "z_funcs.h"
#include <stdio.h>
/* Argument n (0..) des gerade laufenden Importaufrufs */
#define A(n) M32(cpu.esp + 4 + 4 * (n))
#define AF(n) u2f(A(n))
#define AD(n) u2d(M64(cpu.esp + 4 + 4 * (n)))
#define PTR(a) ((void *)P(a))
#define STR(a) ((const char *)P(a))
#define G(p) ((u32)(uintptr_t)(p))
#define RET(v) do { cpu.eax = (u32)(v); cpu.esp += 4; } while (0)               /* cdecl */
#define RETS(v, n) do { cpu.eax = (u32)(v); cpu.esp += 4 + 4 * (n); } while (0)  /* stdcall, n Worte */

void z_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void *z_malloc(size_t n); void z_free(void *p); void *z_realloc(void *p, size_t n);
u32 z_guest_call(u32 fn, int nargs, const u32 *args);   /* Spielfunktion (cdecl) von aussen aufrufen */
int z_vformat(char *out, size_t cap, const char *fmt, u32 va);
int z_load_image(const char *path);
void z_run(void);
const char *z_path(const char *game, char *buf, size_t cap, int write);

u8 *z_slurp(const char *game, size_t *len);      /* ganze Datei lesen (malloc) */
const char *z_io_stat(void);                    /* Dateizugriffe seit dem letzten Aufruf */

/* Plattform (plat_vita.c / plat_linux.c) */
#define Z_VW 1920      /* Koordinaten von Zeiger und Touch */
#define Z_VH 1088
extern int z_gh;       /* Bildhoehe, die das Spiel sieht (Breite immer Z_VW) */
typedef struct { int type, x, y, btn, sc; } ZEvent;     /* type wie SDL2: 0x300/0x301 Taste, 0x400.. Maus, 0x100 Ende */
void plat_init(void); void plat_exit(int code) __attribute__((noreturn));
void plat_gl_init(void); void plat_swap(void);
int plat_poll(ZEvent *e); u32 plat_ticks(void); u32 plat_real_ms(void); u32 plat_lcid(void);
extern int plat_w, plat_h;           /* echte Bildgroesse */
extern const char *z_base;           /* Datenordner, mit / am Ende */
typedef struct { u32 ar, arv, el, elv, up, upb, bind, gen, real, elx; } ZStat; extern ZStat zst;   /* Zaehler pro Bild */
void z_gl_frame(void);      /* vor dem Bildwechsel */
void z_zoom_step(int d); void z_port_frame(void); extern int z_zoom_i, z_want_zoom, z_want_ui, z_ui_on;
/* Zeichenhilfen (z_gl.c) und Oberflaeche (z_ui.c) */
extern float z_tx, z_ty, z_tw, z_th; extern int z_supp; void z_target(float x, float y, float w, float h);
void z_ui_begin(void); void z_ui_end(void); int z_ui_image(int id, const u32 *px, int w, int h);
void z_ui_draw(int id, float sx, float sy, float sw, float sh, float x, float y, float w, float h);
int z_ui_event(ZEvent *e); void z_ui_frame(int inlevel); int z_ui_ready(void);
int z_gl_replay(void);     /* letztes Bild noch einmal zeichnen */
void z_draw_cursor(int x, int y);
/* Mixer */
void z_mix(s16 *out, int frames);    /* 44100 Hz stereo */
void plat_audio_start(void); void plat_audio_lock(void); void plat_audio_unlock(void);
#endif
