/* Ersatz fuer SDL2, SDL2_mixer (eigener Mischer) und WS2_32 */
#include "z_port.h"
#include <stdlib.h>
#ifdef __vita__
#include <vorbis/vorbisfile.h>
#else   /* ohne Entwicklerpaket: nur das Noetige deklarieren */
typedef struct { u64 opaque[256]; } OggVorbis_File;
typedef struct { int version, channels; long rate; } vorbis_info;
typedef struct { size_t (*r)(void *, size_t, size_t, void *); int (*s)(void *, s64, int); int (*c)(void *); long (*t)(void *); } ov_callbacks;
int ov_open_callbacks(void *, OggVorbis_File *, const char *, long, ov_callbacks);
int ov_clear(OggVorbis_File *); long ov_read(OggVorbis_File *, char *, int, int, int, int, int *); int ov_raw_seek(OggVorbis_File *, s64); vorbis_info *ov_info(OggVorbis_File *, int);
#endif
/* ---- Fenster */
int z_gh = Z_VH;
void imp_SDL_Init(void) { RET(0); }
void imp_SDL_QuitSubSystem(void) { RET(0); }
void imp_SDL_Quit(void) { z_log("SDL_Quit"); plat_exit(0); }
void imp_SDL_CreateWindow(void) { z_log("Fenster: %d x %d", (int)A(3), (int)A(4)); RET(0x100); }
void imp_SDL_GL_CreateContext(void) { plat_gl_init(); RET(0x101); }
void imp_SDL_GL_SwapWindow(void) { z_gl_frame(); plat_swap(); z_hold = 0; z_port_frame(); RET(0); }
void imp_SDL_GetNumVideoDisplays(void) { RET(1); }
void imp_SDL_GetNumDisplayModes(void) { RET(1); }
void imp_SDL_GetWindowDisplayIndex(void) { RET(0); }
void imp_SDL_GetDisplayBounds(void) { u32 v[4] = {0, 0, Z_VW, Z_VH + 64}; memcpy(PTR(A(1)), v, 16); RET(0); }
void imp_SDL_GetDisplayMode(void) { u32 v[5] = {0x16362004u, Z_VW, Z_VH, 60, 0}; memcpy(PTR(A(2)), v, 20); RET(0); }
#define ZERO(n) void n(void) { RET(0); }
ZERO(imp_SDL_SetWindowDisplayMode) ZERO(imp_SDL_SetWindowFullscreen) ZERO(imp_SDL_SetWindowPosition) ZERO(imp_SDL_SetWindowSize)
ZERO(imp_SDL_SetWindowIcon) ZERO(imp_SDL_RWFromFile) ZERO(imp_SDL_LoadBMP_RW)
/* Die Hauptschleife (0x46dc00) misst jeden Takt ab dem letzten; Verspaetungen summieren sich, Videos laufen dem Ton hinterher.
 * Deshalb faellige Takte auf ihren Sollzeitpunkt legen. Taktrate des Spiels: float bei 0x49ccf4 (Video 12,5; Spiel 17) */
/* Videos: das Bild folgt dem Ton. Jedes Video hat im Kopf seine Bilddauer in ms ([0x4d02f8], 80-84), das Spiel zaehlt aber nur feste
 * Schritte und laeuft nach Ladepausen vor oder nach. Deshalb: Stand der Tonausgabe -> [0x681570] (22050 Hz), und der naechste
 * Schritt kommt genau dann, wenn das naechste Bild ([0x6825a4]) faellig ist. */
static volatile u32 mpos; static volatile int mon;       /* ausgegebene Tonproben seit PlayMusic */
static int video_ms(void) { if (!mon || MF(IMG + 0x9ccf4) >= 13) return -1; int v = (int)(mpos * 10ull / 441) - 25; return v < 0 ? 0 : v; }
void f_4318f0(void) { int v = video_ms(); if (v >= 0 && !M32(cpu.esp + 4)) M32(IMG + 0x281570) = f2u(v * 22.05f + 1); o_4318f0(); }
void imp_SDL_GetTicks(void) {
    static u32 base, lastv; u32 now = plat_ticks(); float fps = MF(IMG + 0x9ccf4); if (!(fps > 1 && fps < 200)) fps = 17;
    u32 per = (u32)ceilf(1000.0f / fps), late = now - base, cap = 2 * per; int v = video_ms(), ms = (int)M32(IMG + 0xd02f8);
    if (v >= 0 && ms > 20) { if (v >= (int)M32(IMG + 0x2825a4) * ms || now - lastv > 160) { base += per; lastv = now; } RET(base); return; }
    lastv = now;
    if (late >= per) { if (late > per + cap) base = now; else base += per; now = base; }
    RET(now);
}
u32 z_hold;
void imp_SDL_PollEvent(void) {       /* Aufbau wie SDL2 (32 Bit) */
    ZEvent e; u32 p = A(0); if (z_hold && plat_real_ms() - z_hold > 250) z_hold = 0;
    do { if (!plat_poll(&e)) { RET(0); return; } } while (!z_ui_event(&e) || (e.type == 0x401 && e.btn == 1 && z_main_click(e.x, e.y)));
    if (e.type == 0x401) z_keep_click(e.btn);
    if (e.type == 0x401 || e.type == 0x402) z_hold = plat_real_ms() | 1;      /* Position gilt, bis das Spiel den Klick verarbeitet hat */
    e.y = e.y * z_gh / Z_VH;
    if (p) { memset(PTR(p), 0, 56); M32(p) = e.type; M32(p + 4) = plat_ticks(); M32(p + 8) = 1;
        if (e.type == 0x300 || e.type == 0x301) { M8(p + 12) = e.type == 0x300; M32(p + 16) = e.sc; }
        else if (e.type == 0x400) { M32(p + 16) = e.btn; M32(p + 20) = e.x; M32(p + 24) = e.y; }
        else if (e.type == 0x401 || e.type == 0x402) { M8(p + 16) = e.btn; M8(p + 17) = e.type == 0x401; M8(p + 18) = 1; M32(p + 20) = e.x; M32(p + 24) = e.y; } }
    RET(1);
}
/* ---- Ton: Spiel liefert Effekte als 22050 Hz mono, Musik als OGG. Ausgabe 44100 Hz stereo */
typedef struct { u32 alloc, buf, len; u32 vol; } GChunk;      /* wie Mix_Chunk */
#define NCH 16
static struct { const s16 *p; u32 n, pos; int loops; } ch[NCH];
typedef struct { OggVorbis_File vf; u8 *mem; size_t len, pos; s16 pcm[4096]; int n, i, chn; u32 rate, frac; int eof, a[2], b[2]; } Mus;
#define NM 8
static Mus *mus[NM]; static Mus *cur; static int cloops;
static size_t mr(void *d, size_t s, size_t n, void *h) { Mus *m = h; size_t l = s * n; if (l > m->len - m->pos) l = m->len - m->pos; memcpy(d, m->mem + m->pos, l); m->pos += l; return s ? l / s : 0; }
#ifdef __vita__
static int ms(void *h, ogg_int64_t o, int w) {
#else
static int ms(void *h, s64 o, int w) {
#endif
    Mus *m = h; s64 p = (w == 0 ? 0 : w == 1 ? (s64)m->pos : (s64)m->len) + o; if (p < 0 || p > (s64)m->len) return -1; m->pos = (size_t)p; return 0; }
static long mt(void *h) { return (long)((Mus *)h)->pos; }
void imp_Mix_OpenAudio(void) { z_log("Ton: %d Hz, %d Kanal", (int)A(0), (int)A(2)); plat_audio_start(); RET(0); }
void imp_Mix_QuickLoad_RAW(void) { u32 c = G(z_malloc(sizeof(GChunk))); GChunk *g = PTR(c); g->alloc = 0; g->buf = A(0); g->len = A(1); g->vol = 128; RET(c); }
void imp_Mix_FreeChunk(void) { u32 c = A(0); if (c) { GChunk *g = PTR(c); plat_audio_lock(); for (int k = 0; k < NCH; k++) if (ch[k].p == PTR(g->buf)) ch[k].p = 0; plat_audio_unlock(); z_free(g); } RET(0); }
void imp_Mix_PlayChannelTimed(void) {
    s32 c = (s32)A(0), k; u32 g = A(1); if (!g) { RET(-1); return; } GChunk *q = PTR(g);
    plat_audio_lock();
    if (c < 0) { for (k = 0; k < NCH && ch[k].p; k++); if (k == NCH) k = -1; } else k = c < NCH ? c : -1;
    if (k >= 0) { ch[k].p = 0; ch[k].n = q->len / 2; ch[k].pos = 0; ch[k].loops = (s32)A(2); if (ch[k].n) ch[k].p = PTR(q->buf); }
    plat_audio_unlock(); RET(k);
}
void imp_Mix_HaltChannel(void) { s32 c = (s32)A(0); plat_audio_lock(); for (int k = 0; k < NCH; k++) if (c < 0 || c == k) ch[k].p = 0; plat_audio_unlock(); RET(0); }
void imp_Mix_LoadMUS(void) {
    const char *n = STR(A(0)); int k; size_t len = 0; u8 *mem = zcfg.skipintro && strstr(n, "e_intro.") ? 0 : z_slurp(n, &len);
#ifdef Z_TRACE_FILES
    fprintf(stderr, "fopen %s mus -> %s\n", n, mem ? "ok" : "FEHLT");
#endif
    for (k = 1; k < NM && mus[k]; k++);
    if (!mem || k == NM) { free(mem); RET(0); return; }
    Mus *m = calloc(1, sizeof *m); if (!m) { free(mem); RET(0); return; } m->mem = mem; m->len = len;
    ov_callbacks cb = {mr, ms, 0, mt};
    if (ov_open_callbacks(m, &m->vf, 0, 0, cb)) { z_log("Musik defekt: %s", n); free(m->mem); free(m); RET(0); return; }
    vorbis_info *vi = ov_info(&m->vf, -1); m->chn = vi->channels; m->rate = vi->rate; mus[k] = m; RET(0x2000 + k);
}
static Mus *mh(u32 h) { return h > 0x2000 && h < 0x2000 + NM ? mus[h - 0x2000] : 0; }
void imp_Mix_PlayMusic(void) { Mus *m = mh(A(0)); plat_audio_lock(); cur = 0; if (m) { m->n = m->i = 0; m->frac = 44100; m->a[0] = m->a[1] = m->b[0] = m->b[1] = 0; m->eof = 0; ov_raw_seek(&m->vf, 0); cloops = (s32)A(1); cur = m; mpos = 0; mon = 1; } plat_audio_unlock(); RET(m ? 0 : -1); }
void imp_Mix_HaltMusic(void) { plat_audio_lock(); cur = 0; mon = 0; plat_audio_unlock(); RET(0); }
void imp_Mix_FreeMusic(void) { u32 h = A(0); Mus *m = mh(h); if (m) { plat_audio_lock(); if (cur == m) cur = 0; mon = 0; mus[h - 0x2000] = 0; plat_audio_unlock(); ov_clear(&m->vf); free(m->mem); free(m); } RET(0); }
static int mus_next(Mus *m, int *l, int *r) {      /* naechster Originalwert */
    while (m->i >= m->n) {
        int bs; long b = ov_read(&m->vf, (char *)m->pcm, sizeof m->pcm, 0, 2, 1, &bs);
        if (b <= 0) { if (m->eof++ > 2 || cloops == 0 || cloops == 1) return 0; if (cloops > 0) cloops--; ov_raw_seek(&m->vf, 0); continue; }
        m->eof = 0; m->i = 0; m->n = b / 2 / m->chn;
    }
    *l = m->pcm[m->i * m->chn]; *r = m->chn > 1 ? m->pcm[m->i * m->chn + 1] : *l; m->i++; return 1;
}
static int mus_frame(Mus *m, int *l, int *r) {     /* linear auf 44100 Hz */
    while (m->frac >= 44100) { m->frac -= 44100; m->a[0] = m->b[0]; m->a[1] = m->b[1]; if (!mus_next(m, &m->b[0], &m->b[1])) return 0; }
    int f = m->frac * 256 / 44100; *l = (m->a[0] * (256 - f) + m->b[0] * f) >> 8; *r = (m->a[1] * (256 - f) + m->b[1] * f) >> 8;
    m->frac += m->rate; return 1;
}
void z_mix(s16 *o, int fr) {
    int mv = zcfg.mus * 256 / 10, sv = zcfg.sfx * 256 / 10; if (z_paused) { if (MF(IMG + 0x9ccf4) < 13) { memset(o, 0, fr * 4); return; } }      /* Video: Ton mit anhalten */
    if (mon) mpos += fr;
    for (int i = 0; i < fr; i++) {
        int l = 0, r = 0; if (cur && !mus_frame(cur, &l, &r)) cur = 0; l = l * mv >> 8; r = r * mv >> 8;
        if (!z_paused) for (int k = 0; k < NCH; k++) if (ch[k].p) {
            u32 q = ch[k].pos >> 1; int s = ch[k].p[q]; if (ch[k].pos & 1) s = (s + (q + 1 < ch[k].n ? ch[k].p[q + 1] : s)) / 2;
            s = s * sv >> 8; l += s; r += s; if (++ch[k].pos >= ch[k].n * 2) { ch[k].pos = 0; if (ch[k].loops == 0) ch[k].p = 0; else if (ch[k].loops > 0) ch[k].loops--; } }
        o[2 * i] = l > 32767 ? 32767 : l < -32768 ? -32768 : l; o[2 * i + 1] = r > 32767 ? 32767 : r < -32768 ? -32768 : r;
    }
}
/* ---- Netzwerk: vorerst aus */
void imp_WSAStartup(void) { RETS(-1, 2); } void imp_socket(void) { RETS(-1, 3); } void imp_bind(void) { RETS(-1, 3); } void imp_connect(void) { RETS(-1, 3); }
void imp_send(void) { RETS(-1, 4); } void imp_recv(void) { RETS(-1, 4); } void imp_ioctlsocket(void) { RETS(-1, 3); } void imp_inet_addr(void) { RETS(-1, 1); }
void imp_htons(void) { u32 v = A(0); RETS((v & 0xff) << 8 | (v >> 8 & 0xff), 1); }
