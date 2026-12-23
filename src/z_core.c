/* Kern: Abbild laden, Speicher, indirekte Aufrufe, Start */
#include "z_port.h"
#include <stdarg.h>
#include <stdlib.h>
#ifndef __vita__
#include <sys/mman.h>
#include <strings.h>
#include <dirent.h>
#endif
CPU cpu;
#ifndef Z_FIXED_IMG
u8 z_image[Z_IMAGE_SIZE] __attribute__((aligned(4096)));
#endif
const char *z_base = "./";
static FILE *logf_;
void z_log(const char *fmt, ...) {
    char b[1024]; va_list v; va_start(v, fmt); vsnprintf(b, sizeof b, fmt, v); va_end(v);
    if (!logf_) { char p[300]; snprintf(p, sizeof p, "%sz-vita.log", z_base); logf_ = fopen(p, "w"); }
    size_t n = strlen(b); while (n && b[n - 1] == '\n') b[--n] = 0;
    if (logf_) { fprintf(logf_, "[%u.%02u] %s\n", (unsigned)(plat_real_ms() / 1000), (unsigned)(plat_real_ms() / 10 % 100), b); fflush(logf_); }
#ifndef __vita__
    fprintf(stderr, "%s\n", b);
#endif
}
/* ---- Speicher. Unter Linux (64 Bit) eigener Bereich unterhalb 4 GB */
#ifdef __vita__
void *z_malloc(size_t n) { return malloc(n ? n : 1); }
void z_free(void *p) { free(p); }
void *z_realloc(void *p, size_t n) { return realloc(p, n ? n : 1); }
#else
#define ARENA 0x40000000u
#define ARENA_SZ 0x20000000u
static u32 top_; static void *freel[32]; u32 z_heap_live, z_heap_n;
static int cls(size_t n) { int c = 5; while (((size_t)1 << c) < n + 16) c++; return c; }
void *z_malloc(size_t n) {
    if (!top_) { if (mmap((void *)(uintptr_t)ARENA, ARENA_SZ, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED | MAP_NORESERVE, -1, 0) == MAP_FAILED) abort(); top_ = ARENA; }
    int c = cls(n); u8 *p = freel[c];
    if (p) freel[c] = *(void **)(p + 16);
    else { if (top_ + (1u << c) > ARENA + ARENA_SZ) return 0; p = (u8 *)(uintptr_t)top_; top_ += 1u << c; }
    z_heap_live += n; z_heap_n++; *(u64 *)p = c; *(u64 *)(p + 8) = n; memset(p + 16, 0xCD, n < 256 ? n : 256); return p + 16;
}
void z_free(void *v) { if (!v) return; u8 *p = (u8 *)v - 16; int c = *(u64 *)p; z_heap_live -= *(u64 *)(p + 8); z_heap_n--; *(void **)(p + 16) = freel[c]; freel[c] = p; }
void *z_realloc(void *v, size_t n) { if (!v) return z_malloc(n); size_t o = *(u64 *)((u8 *)v - 8); void *q = z_malloc(n); if (q) { memcpy(q, v, o < n ? o : n); z_free(v); } return q; }
#endif
/* ---- Spielpfad -> echter Pfad */
const char *z_path(const char *g, char *b, size_t cap, int write) {
    while (g[0] == '.' && (g[1] == '/' || g[1] == '\\')) g += 2;
    snprintf(b, cap, "%s%s", z_base, g);
    for (char *p = b; *p; p++) if (*p == '\\') *p = '/';
#ifndef __vita__      /* Linux: Gross-/Kleinschreibung ignorieren */
    FILE *f = fopen(b, "rb"); if (f) { fclose(f); return b; }
    size_t s = strlen(z_base); char *p = b + s;
    while (*p) {
        char *e = strchr(p, '/'); size_t l = e ? (size_t)(e - p) : strlen(p); char dir[600]; memcpy(dir, b, p - b); dir[p - b] = 0;
        DIR *d = opendir(*dir ? dir : "."); struct dirent *q; int ok = 0;
        if (d) { while ((q = readdir(d))) if (strlen(q->d_name) == l && !strncasecmp(q->d_name, p, l)) { memcpy(p, q->d_name, l); ok = 1; break; } closedir(d); }
        if (!ok || !e) break;
        p = e + 1;
    }
#endif
    (void)write; return b;
}
/* ---- EXE laden: nur Daten und Tabellen werden gebraucht, der Code ist uebersetzt */
int z_load_image(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { z_log("FEHLER: %s fehlt", path); return 0; }
    static u8 h[4096]; if (fread(h, 1, sizeof h, f) != sizeof h) { fclose(f); return 0; }
#ifdef Z_FIXED_IMG
    if (mmap(PTR(IMG), Z_IMAGE_SIZE, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) { fclose(f); return 0; }
#endif
    u32 pe, v[10]; memcpy(&pe, h + 0x3c, 4);
    if (pe > 2048 || memcmp(h + pe, "PE\0\0", 4)) { z_log("FEHLER: %s ist keine gueltige EXE", path); fclose(f); return 0; }
    u32 opt = pe + 24, base, ep; memcpy(&ep, h + opt + 16, 4); memcpy(&base, h + opt + 28, 4); memcpy(v, h + opt + 56, 4);
    if (base != Z_PREF_BASE || ep != Z_ENTRY || v[0] != Z_IMAGE_SIZE) { z_log("FEHLER: andere Z.exe als erwartet"); fclose(f); return 0; }
    u16 ns, os; memcpy(&ns, h + pe + 6, 2); memcpy(&os, h + pe + 20, 2);
    u8 *im = PTR(IMG); memcpy(im, h, 0x400);
    for (int k = 0; k < ns; k++) { memcpy(v, h + opt + os + 40 * k + 8, 16); if (v[1] + v[2] > Z_IMAGE_SIZE) continue; fseek(f, v[3], SEEK_SET); if (fread(im + v[1], 1, v[2], f) != v[2]) z_log("Abschnitt %d unvollstaendig", k); }
    fclose(f);
    u32 rva, len; memcpy(&rva, h + opt + 96 + 40, 4); memcpy(&len, h + opt + 96 + 44, 4);
    u8 *r = malloc(len); memcpy(r, im + rva, len); u32 n = 0;
    for (u32 p = 0; p + 8 <= len;) { u32 pg, sz; memcpy(&pg, r + p, 4); memcpy(&sz, r + p + 4, 4); if (sz < 8) break;
        for (u32 q = 8; q < sz; q += 2) { u16 e; memcpy(&e, r + p + q, 2); if (e >> 12 == 3) { M32(IMG + pg + (e & 0xfff)) += IMG - Z_PREF_BASE; n++; } } p += sz; }
    free(r);
    for (u32 k = 0; k < z_nimports; k++) M32(IMG + z_imptab[k].slot) = IMG + z_imptab[k].slot;
    z_log("Z.exe geladen nach %08x, %u Zeiger angepasst", (unsigned)IMG, (unsigned)n);
    return 1;
}
/* ---- Aufrufe ueber Zeiger */
void z_call_ind(u32 t) {
    u32 r = t - IMG;
    if (r >= Z_TEXT_LO && r < Z_TEXT_HI) {
        static u16 idx[(Z_TEXT_HI >> 4) + 1]; static int init;   /* fast alle Funktionen liegen auf 16er-Grenzen */
        if (!init) { init = 1; for (u32 k = 0; k < z_nfuncs; k++) if (!(z_functab[k].rva & 15)) idx[z_functab[k].rva >> 4] = k + 1; }
        if (!(r & 15) && idx[r >> 4]) { z_functab[idx[r >> 4] - 1].fn(); return; }
        int l = 0, h = z_nfuncs - 1;
        while (l <= h) { int m = (l + h) / 2; if (z_functab[m].rva == r) { z_functab[m].fn(); return; } if (z_functab[m].rva < r) l = m + 1; else h = m - 1; }
    } else for (u32 k = 0; k < z_nimports; k++) if (z_imptab[k].slot == r) { z_imptab[k].fn(); return; }
    z_log("Aufruf ins Leere: %08x (Offset %x), esp=%08x", (unsigned)t, (unsigned)r, (unsigned)cpu.esp); z_trap(0, "indirekter Aufruf");
}
u32 z_guest_call(u32 fn, int n, const u32 *a) {
    u32 sp = cpu.esp; for (int k = n - 1; k >= 0; k--) { cpu.esp -= 4; M32(cpu.esp) = a[k]; }
    cpu.esp -= 4; M32(cpu.esp) = 0; z_call_ind(fn); cpu.esp = sp; return cpu.eax;
}
void z_trap(u32 va, const char *why) {
    z_log("ABBRUCH bei %x: %s", (unsigned)va, why);
    z_log("eax=%08x ecx=%08x edx=%08x ebx=%08x esp=%08x ebp=%08x esi=%08x edi=%08x", (unsigned)cpu.eax, (unsigned)cpu.ecx, (unsigned)cpu.edx, (unsigned)cpu.ebx, (unsigned)cpu.esp, (unsigned)cpu.ebp, (unsigned)cpu.esi, (unsigned)cpu.edi);
#ifdef Z_ABORT
    abort();
#endif
    plat_exit(1);
}
/* ---- Start: globale Konstruktoren (_initterm-Tabelle 0x474264..0x474284), dann WinMain (0x46daa0) */
void z_run(void) {
    z_port_init();
    u32 ss = 1 << 20; u8 *st = z_malloc(ss), *teb = z_malloc(0x1000); memset(st, 0, ss); memset(teb, 0, 0x1000);
    memset(&cpu, 0, sizeof cpu); cpu.fs = G(teb); M32(cpu.fs) = 0xffffffff; cpu.esp = (G(st) + ss - 256) & ~63u;
    for (u32 a = 0x74264; a < 0x74284; a += 4) { u32 f = M32(IMG + a); if (f) z_guest_call(f, 0, 0); }
    z_log("Konstruktoren fertig, starte WinMain");
    u32 a[4] = {IMG, 0, IMG + 0x74018, 1}; z_guest_call(IMG + 0x6daa0, 4, a);
    z_log("WinMain beendet");
}
