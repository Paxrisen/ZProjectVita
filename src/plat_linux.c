/* Testlauf ohne Bildschirm: Mesa-Software, simulierte Uhr, Eingaben per Z_SCRIPT, Bilder als PPM.
 * Z_SCRIPT="bild:aktion;..."  aktion: c,x,y (Klick) r,x,y (Rechtsklick) m,x,y (Maus) k,code (Taste) s,datei (Bild) q (Ende); x,y in 960x544 */
#define _GNU_SOURCE
#include "z_net.h"
#include "z_chat.h"
#include <stdlib.h>
#include <signal.h>
#include <sys/time.h>
#include <ucontext.h>
#include <time.h>
#include <sys/personality.h>
#include <unistd.h>
typedef void *E_; E_ eglGetPlatformDisplay(unsigned, void *, const intptr_t *); unsigned eglInitialize(E_, int *, int *), eglChooseConfig(E_, const int *, E_ *, int, int *), eglBindAPI(unsigned), eglMakeCurrent(E_, E_, E_, E_);
E_ eglCreatePbufferSurface(E_, E_, const int *), eglCreateContext(E_, E_, E_, const int *); int eglGetError(void);
void glReadPixels(int, int, int, int, unsigned, unsigned, void *); void glFinish(void); unsigned glGetError(void);
int plat_w = 960, plat_h = 544; static int frame, lx = -1, ly; static u32 clk; static ZEvent q[256]; static int qh, qt; static char *scr;
void plat_init(void) { scr = getenv("Z_SCRIPT"); if (getenv("Z_DATA")) z_base = getenv("Z_DATA"); }
static void prof_end(void);
extern void z_ende(void) __attribute__((weak));      /* tests/original: Beobachtungen ausgeben */
void plat_exit(int c) { prof_end(); z_log("Ende nach %d Bildern, Code %d", frame, c); if (z_ende) z_ende(); fflush(0); _Exit(c); }
void plat_gl_init(void) {
    E_ d = eglGetPlatformDisplay(0x31DD, 0, 0), cf, s, c; int n = 0; eglInitialize(d, 0, 0); eglBindAPI(0x30A2);
    int a[] = {0x3033, 1, 0x3040, 8, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3021, 8, 0x3038}; eglChooseConfig(d, a, &cf, 1, &n);
    int b[] = {0x3057, plat_w, 0x3056, plat_h, 0x3038}; s = eglCreatePbufferSurface(d, cf, b); c = eglCreateContext(d, cf, 0, 0);
    if (!n || !eglMakeCurrent(d, s, s, c)) { z_log("EGL-Fehler %x", eglGetError()); plat_exit(3); }
}
/* Z_PROF=bild: ab diesem Bild Stichproben nehmen, Adressen nach build/prof.txt */
static u64 smp[1 << 20]; static int nsm;
static void onprof(int s, siginfo_t *i, void *u) { (void)s; (void)i; if (nsm < 1 << 20) smp[nsm++] = ((ucontext_t *)u)->uc_mcontext.gregs[REG_RIP]; }
static void prof_start(void) { struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = onprof; a.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &a, 0); struct itimerval t = {{0, 1000}, {0, 1000}}; setitimer(ITIMER_PROF, &t, 0); }
static void prof_end(void) { if (!nsm) return; FILE *f = fopen("build/prof.txt", "w"); for (int k = 0; k < nsm; k++) fprintf(f, "%llx\n", (unsigned long long)smp[k]); fclose(f); }
static void push(int t, int x, int y, int b, int s) { q[qt++ & 255] = (ZEvent){t, x * Z_VW / plat_w, y * Z_VH / plat_h, b, s}; }
static void shot(const char *n) {
    static u8 b[960 * 544 * 4]; glFinish(); glReadPixels(0, 0, plat_w, plat_h, 0x1908, 0x1401, b);
    FILE *f = fopen(n, "wb"); if (!f) return; fprintf(f, "P6\n%d %d\n255\n", plat_w, plat_h);
    for (int y = plat_h - 1; y >= 0; y--) for (int x = 0; x < plat_w; x++) fwrite(b + (y * plat_w + x) * 4, 1, 3, f);
    fclose(f);
}
/* Mehrspieler-Test: Z_NET=eigener Port,Port der Gegenstelle[,Verlust in %] auf 127.0.0.1 */
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
static int us = -1, nloss, host, nst, nlost; int vn_mode = 1; static struct sockaddr_in npeer;
static void net_open(void) { int a = 0, b = 0; char *e = getenv("Z_NET"); if (us >= 0 || !e) return; sscanf(e, "%d,%d,%d", &a, &b, &nloss); us = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
    struct sockaddr_in m = {.sin_family = AF_INET, .sin_port = htons(a), .sin_addr.s_addr = inet_addr("127.0.0.1")}; if (bind(us, (void *)&m, sizeof m)) z_log("bind geht nicht"); npeer = m; npeer.sin_port = htons(b); srand48(a); host = a < b; }
int plat_net_send(const void *b, int n) { net_open(); if (drand48() * 100 < nloss) return n; return sendto(us, b, n, 0, (void *)&npeer, sizeof npeer); }
void plat_side_send(int kind, const void *b, int n) { u8 q[600] = "SIDE"; q[4] = kind; memcpy(q + 5, b, n); if (us >= 0) plat_net_send(q, n + 5); }
int plat_net_recv(void *b, int max) { net_open(); for (;;) { int r = recv(us, b, max, 0); if (r > 5 && !memcmp(b, "SIDE", 4)) { z_side_rx(((u8 *)b)[4], (u8 *)b + 5, r - 5); continue; } return r < 0 ? 0 : r; } }
int plat_mic(int on) { return !on || !getenv("Z_KEINMIK"); }       /* Test: Mikrofon liefert einen 400-Hz-Ton */
static void mic_frame(void) { static u32 n, l; u32 t = plat_real_ms(); if (!z_mic_on) { l = t; return; } while (t - l >= 16) { l += 16; s16 s[256]; for (int k = 0; k < 256; k++) s[k] = 8000 * sin((n++) * 2 * 3.14159265 * 400 / 16000); z_mic_in(s, 256); } }
/* Verbindung im Test: Z_NET gesetzt = Gegenstelle ist sofort da; weg, wenn 8 s nichts kommt */
static u32 heard; static int peek(void) { char c; return recv(us, &c, 1, MSG_PEEK) >= 0; }
int vn_state(void) { if (nst == VN_CONN) { u32 t = plat_real_ms(); if (peek() || !heard) heard = t; else if (t - heard > 8000) { nst = 0; nlost = 1; } } return nst; }
int vn_is_host(void) { return host; } int vn_lost(void) { return nlost; } const char *vn_peer(void) { return "Partner"; } const char *vn_code(void) { return vn_mode == 2 ? "ABCD-EFGH-JKL" : ""; } int vn_port_open(void) { return 0; } int vn_nat_sym(void) { return 0; }
int vn_hosts(void) { return nst == VN_SEARCH ? 2 : 0; } const char *vn_host_name(int i) { return i ? "VitaZwei" : "Paxrisen"; } int vn_prepare(void) { return 1; } int vn_host(void) { nst = VN_HOST; return 1; } int vn_search(void) { nst = vn_mode == 2 ? VN_OFF : VN_SEARCH; return 1; } void vn_join(int i) { (void)i; nst = VN_JOIN; }
int vn_enter_code(void) { nst = VN_JOIN; return 1; } void vn_stop(void) { nst = 0; nlost = 0; }
static struct { int t, x, y, b, sc, at; } later[64]; static int nl;
static ZPad pad; static int padoff;
void plat_pad(ZPad *p) { *p = pad; }
u32 plat_real_ms(void) { static int fest = -1; if (fest < 0) fest = getenv("Z_ZEIT") != 0; if (fest) return clk;      /* Vergleichslaeufe: keine echte Zeit */
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
void plat_swap(void) { z_overlay(); if (lx >= 0) z_draw_cursor(lx, ly); plat_present(); z_paused = 0; }
void plat_present(void) {
    { static int st = -1; if (st < 0) st = getenv("Z_STATS") ? atoi(getenv("Z_STATS")) : 0; if (st && frame % st == 0) fprintf(stderr, "stat %d uhr %u arrays %u/%u elem %u/%u upload %u/%uK bind %u gen %u echt %u\n", frame, clk, zst.ar, zst.arv, zst.el, zst.elv, zst.up, zst.upb >> 10, zst.bind, zst.gen, zst.real);  }
    if (getenv("Z_PROF") && atoi(getenv("Z_PROF")) == frame) prof_start();
#ifdef Z_TRACE_SEQ
    { extern int z_seq, z_bt; z_bt = getenv("Z_BT") && atoi(getenv("Z_BT")) == frame + 1; z_seq = getenv("Z_SEQ") && atoi(getenv("Z_SEQ")) == frame + 1; }
#endif
    if (us >= 0) { mic_frame(); glFinish(); usleep(3000); }      /* beide Programme etwa gleich schnell */
    if (padoff && frame >= padoff) { memset(&pad, 0, sizeof pad); padoff = 0; }
    if (getenv("Z_VID") && MF(IMG + 0x9ccf4) < 13) fprintf(stderr, "V %d uhr %u bild %d\n", frame, clk, M32(IMG + 0x2825a4));
    frame++; unsigned e = glGetError(); static int ge; if (e && ge++ < 5) z_log("GL-Fehler %x in Bild %d", e, frame);
    for (int k = 0; k < (nl > 64 ? 64 : nl); k++) if (later[k].at == frame) push(later[k].t, later[k].x, later[k].y, later[k].b, later[k].sc);
    for (char *p = scr; p && *p;) { int f, x = 0, y = 0, n = 0; char a; char nm[200] = "";
        if (sscanf(p, "%d:%c%n", &f, &a, &n) < 2) break;
        if (f == frame) {
            if (a == 's') { sscanf(p + n, ",%199[^;]", nm); shot(nm); }
            else if (a == 'p') { sscanf(p + n, ",%199[^;]", nm); char b[220]; snprintf(b, sizeof b, "%s.1", nm); shot(b); int r = z_gl_replay(); if (lx >= 0) z_draw_cursor(lx, ly); shot(nm); fprintf(stderr, "replay %d\n", r); }
            else if (a == 'g') { unsigned ad; char *z = p + n; fprintf(stderr, "g%d:", frame); while (sscanf(z, ",%x", &ad) == 1) { fprintf(stderr, " %x=%d", ad, *(s16 *)P(IMG + ad - 0x400000)); z = strchr(z + 1, ','); if (!z || (strchr(p, ';') && z > strchr(p, ';'))) break; } fprintf(stderr, "\n"); }   /* Werte anzeigen */
            else if (a == 'f') { unsigned ad; sscanf(p + n, ",%x", &ad); CPU sv = cpu; cpu.ecx = 0; z_guest_call(IMG + ad - 0x400000, 0, 0); cpu = sv; }   /* Spielfunktion rufen: 4228f0 = Sieg, 422850 = Niederlage */
            else if (a == 'l') { int v = 1; sscanf(p + n, ",%d", &v); *(s16 *)P(IMG + 0x222c7a) = v; }      /* Level setzen (waehrend des Videos vor dem Level) */
            else if (a == 'w') { unsigned ad, v; sscanf(p + n, ",%x,%x", &ad, &v); M32(IMG + ad - 0x400000) = v; }   /* Speicher setzen */
            else if (a == 'b') { int d = 2; sscanf(p + n, ",%x,%d", &pad.b, &d); padoff = frame + d; }      /* Vita-Tasten (Maske) fuer d Bilder */
            else if (a == 't') { sscanf(p + n, ",%d,%d", &x, &y); pad.touch = 1; pad.tx = x * 2; pad.ty = y * 2; padoff = frame + 2; }
            else if (a == 'n') { net_open(); nst = VN_CONN; heard = 0; z_mp_start(); }      /* Mehrspieler starten (im Hauptmenue) */
else if (a == 'u') z_want_ui = 1;
            else if (a == 'z') { sscanf(p + n, ",%d", &x); z_zoom_step(x); }
            else if (a == 'v') { fprintf(stderr, "v%d:", frame); for (u32 q = 0x222cb0; q < 0x222d20; q += 2) fprintf(stderr, " %d", *(s16 *)P(IMG + q)); fprintf(stderr, "\n"); }
            else if (a == 'h') { sscanf(p + n, ",%199[^;]", nm); FILE *f = fopen(nm, "wb"); fwrite((void *)P(IMG + 0x77000), 1, 0x20c400, f); fclose(f); }
            else if (a == 'q') plat_exit(0);
            else if (a == 'd') { int x2, y2; sscanf(p + n, ",%d,%d,%d,%d", &x, &y, &x2, &y2); push(0x401, x, y, 1, 0);   /* ziehen */
                for (int k = 1; k <= 8; k++) { later[nl & 63].t = 0x400; later[nl & 63].x = x + (x2 - x) * k / 8; later[nl & 63].y = y + (y2 - y) * k / 8; later[nl & 63].b = 1; later[nl++ & 63].at = frame + k; }
                later[nl & 63].t = 0x402; later[nl & 63].x = x2; later[nl & 63].y = y2; later[nl & 63].b = 1; later[nl++ & 63].at = frame + 10; }
            else { sscanf(p + n, ",%d,%d", &x, &y);
                if (a == 'k') { push(0x300, 0, 0, 0, x); later[nl & 63].t = 0x301; later[nl & 63].sc = x; later[nl++ & 63].at = frame + 3; }
                else { push(0x400, x, y, 0, 0); if (a != 'm') { int b = a == 'r' ? 3 : 1; later[nl & 63].t = 0x401; later[nl & 63].x = x; later[nl & 63].y = y; later[nl & 63].b = b; later[nl++ & 63].at = frame + 2; later[nl & 63] = later[(nl - 1) & 63]; later[nl & 63].t = 0x402; later[nl++ & 63].at = frame + 5; } } }
        }
        p = strchr(p, ';'); if (p) p++;
    }
    /* Z_GLEICH=1: Mehrspieler, je Spielschritt eine Pruefsumme ueber alle Einheiten (Ort, Art, Zustand, Gesundheit) */
    { static int on = -1, lt = -1; static u64 lh; if (on < 0) on = getenv("Z_GLEICH") != 0; if (on && M8(IMG + 0x222dc4)) { int t = M32(IMG + 0x281018); u64 h = 1469598103934665603ull; for (int u = 0; u < 400; u++) { const u8 *q = (const u8 *)P(IMG + 0x1e3008 + u * 0xC0); static const u8 of[] = {0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x35}; for (int k = 0; k < 7; k++) h = (h ^ q[of[k]]) * 1099511628211ull; }
      if (t != lt && lt >= 0) fprintf(stderr, "GL %d %016llx\n", lt, (unsigned long long)lh); lt = t; lh = h; } }
    /* Z_MPENDE=n: in Spielschritt n Rot gewinnen lassen (auf beiden Seiten gleich) */
    { static int n = -1; if (n < 0) n = getenv("Z_MPENDE") ? atoi(getenv("Z_MPENDE")) : 0; if (n && M8(IMG + 0x222dc4) && (int)M32(IMG + 0x281018) == n) { n = 0; CPU sv = cpu; cpu.ecx = 0; z_guest_call(IMG + 0x228f0, 0, 0); cpu = sv; } }
    /* Z_PRUEF=n: alle n Bilder Pruefsumme ueber alle Spieldaten (Vergleich mit build/z_original) */
    { static int n = -1; if (n < 0) n = getenv("Z_PRUEF") ? atoi(getenv("Z_PRUEF")) : 0; if (n && frame % n == 0) { u64 h = 14695981039346656037ull; const u64 *q = (const u64 *)P(IMG + 0x77000); for (int k = 0; k < 0x20c400 / 8; k++) h = (h ^ q[k]) * 1099511628211ull; fprintf(stderr, "PRUEF %d lv %d %016llx\n", frame, *(s16 *)P(IMG + 0x222c7a), (unsigned long long)h); } }
    /* Z_KETTE=bildmuster: ganze Kampagne durchlaufen. Je Level Z_LEVELBILDER Bilder spielen (mit Zufallsklicks), Bildschirmfoto, Sieg ausloesen, weiterklicken */
    { static int on = -1, n, w, last; static u32 z = 99; const char *pat = getenv("Z_KETTE"); if (on < 0) on = pat != 0; int dur = getenv("Z_LEVELBILDER") ? atoi(getenv("Z_LEVELBILDER")) : 400;
      if (on && frame > 240) {
        int lv = *(s16 *)P(IMG + 0x222c7a), x = -1, y = 0; char b[300];
        if (z_ui_can() && lv != last) { w = 0; n++; z = z * 1103515245u + 12345;
            if (n > 40 && n % 9 == 0 && n < dur - 40) { x = 150 + (z >> 8) % 640; y = 60 + (z >> 20) % 400; }
            if (n == dur - 20) { snprintf(b, sizeof b, pat, lv); shot(b); FILE *q = fopen("/proc/self/statm", "r"); long a1 = 0, a2 = 0; if (q) { if (fscanf(q, "%ld %ld", &a1, &a2)) {} fclose(q); } { extern u32 z_heap_live, z_heap_n, z_tex_live; extern int z_tex_count(int *); int own, tn = z_tex_count(&own); extern int z_files_open(size_t *); size_t fb; int fn = z_files_open(&fb); fprintf(stderr, "offene Dateien %d, %zu KB\n", fn, fb >> 10); fprintf(stderr, "KETTE Level %d Prozess %ld MB, Spiel %.1f MB in %u Stuecken, Texturen %d, davon %d grosse %.1f MB\n", lv, a2 / 256, z_heap_live / 1048576., z_heap_n, tn, own, z_tex_live / 1048576.); } }
            if (n == dur) { CPU sv = cpu; cpu.ecx = 0; z_guest_call(IMG + 0x228f0 , 0, 0); cpu = sv; }
            if (n > dur + 600) { fprintf(stderr, "KETTE Level %d haengt\n", lv); exit(3); }
        } else { if (n) { last = z_ui_can() ? last : lv - 1; n = 0; } w++; if (w % 60 == 10) { x = 480; y = 411; } if (w % 60 == 40) { x = 43; y = 33; }
            if (lv > 20 && w > 900) { snprintf(b, sizeof b, pat, 99); shot(b); fprintf(stderr, "KETTE fertig Bild %d\n", frame); exit(0); } if (w > 6000) { fprintf(stderr, "KETTE Ende ohne Level, lv %d\n", lv); shot("/tmp/lv/haengt.ppm"); exit(4); } }
        if (x >= 0) { push(0x400, x * plat_w / 960, y * plat_h / 544, 0, 0); later[nl++ % 64] = (typeof(later[0])){.at = frame + 2, .t = 0x401, .x = x * plat_w / 960, .y = y * plat_h / 544, .b = 1}; later[nl++ % 64] = (typeof(later[0])){.at = frame + 5, .t = 0x402, .x = x * plat_w / 960, .y = y * plat_h / 544, .b = 1}; }
      } }
    static int mk = -2; static u32 r; if (mk == -2) { char *m = getenv("Z_MONKEY"); mk = m ? atoi(m) : -1; r = mk * 7919 + 1; }   /* Stresstest */
    if (mk >= 0 && frame > 150 && frame % 7 == 0) {
#define RN(n) ((r = r * 1103515245u + 12345u, r >> 8) % (n))
        int x = RN(960), y = 40 + RN(500), b = RN(8) ? 1 : 3; push(0x400, x, y, 0, 0); push(0x401, x, y, b, 0);
        if (RN(4) == 0) { x = RN(960); y = RN(544); push(0x400, x, y, 1, 0); } push(0x402, x, y, b, 0);
        if (RN(3) == 0) push(0x400, RN(2) ? 0 : 959, RN(2) ? 0 : 543, 0, 0);
        if (RN(40) == 0) { pad.b = 1u << RN(12); if (RN(5) == 0) pad.b |= 0xc0; padoff = frame + 1 + RN(3); }
        if (RN(300) == 0) { push(0x300, 0, 0, 0, 41); push(0x301, 0, 0, 0, 41); }
    }
    static s16 au[2 * 20000]; static FILE *af; static u32 ac; u32 an = (clk - ac) * 441 / 10; ac = clk; if (an > 20000) an = 20000; z_mix(au, an); if (!af && getenv("Z_AUDIO")) af = fopen(getenv("Z_AUDIO"), "wb"); if (af) fwrite(au, 4, an, af);
}
int plat_poll(ZEvent *e) { static int lf = -1; if (lf != frame) { lf = frame; z_input(&pad, 1 / 17.f); } if (z_hold) return 0; if (qh == qt) { if (!z_ev_pop(e)) return 0; lx = z_cx; ly = z_cy; return 1; } *e = q[qh++ & 255]; if (e->type >= 0x400) { lx = e->x; ly = e->y; } return 1; }
u32 plat_ticks(void) { return clk += 4; }
u32 plat_lcid(void) { return getenv("Z_LCID") ? strtoul(getenv("Z_LCID"), 0, 0) : 0x407; }
void plat_audio_start(void) {} void plat_audio_lock(void) {} void plat_audio_unlock(void) {}
/* Ohne Zufallsadressen neu starten: sonst liegt der Heap selten (~1 von 60) genau auf der festen Spieladresse Z_FIXED_IMG */
int main(int ac, char **av) { (void)ac; int pe = personality(0xffffffff); if (pe >= 0 && !(pe & ADDR_NO_RANDOMIZE) && personality(pe | ADDR_NO_RANDOMIZE) >= 0) execv("/proc/self/exe", av);
    plat_init(); if (getenv("Z_PROF0")) prof_start();   /* Z_PROF0: ab Programmstart */
    if (!z_load_image(getenv("Z_EXE") ? getenv("Z_EXE") : "Z.exe")) return 1; z_run(); plat_exit(0); }
