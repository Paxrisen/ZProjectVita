/* Ersatz fuer MSVCR110, MSVCP110, KERNEL32, WS2_32 */
#include "z_host.h"
#include <stdlib.h>
#include <time.h>
/* ---- printf mit Argumenten vom Spielstapel */
int z_vformat(char *o, size_t cap, const char *f, u32 va) {
    size_t n = 0; char t[400], s[32];
#define PUT(c) do { if (n + 1 < cap) o[n] = (c); n++; } while (0)
    while (*f) {
        if (*f != '%') { PUT(*f++); continue; }
        if (f[1] == '%') { PUT('%'); f += 2; continue; }
        int k = 0, w = -1, p = -1; s[k++] = *f++;
        while (*f && strchr("-+ #0", *f) && k < 8) s[k++] = *f++;
        if (*f == '*') { w = (s32)M32(va); va += 4; f++; } else if (*f >= '0' && *f <= '9') { w = 0; while (*f >= '0' && *f <= '9') w = w * 10 + *f++ - '0'; }
        if (*f == '.') { f++; p = 0; if (*f == '*') { p = (s32)M32(va); va += 4; f++; } else while (*f >= '0' && *f <= '9') p = p * 10 + *f++ - '0'; }
        if (w >= 0) k += snprintf(s + k, 8, "%d", w > 300 ? 300 : w);
        if (p >= 0) k += snprintf(s + k, 8, ".%d", p > 300 ? 300 : p);
        int l = 0; while (*f && strchr("hlLIw", *f)) { if (*f == 'l') l++; if (f[0] == 'I' && f[1] == '6') { l = 2; f += 2; } f++; }
        char c = *f ? *f++ : 0; *t = 0;
        switch (c) {
        case 'd': case 'i': if (l > 1) { snprintf(s + k, 8, "lld"); snprintf(t, sizeof t, s, (long long)M64(va)); va += 8; } else { snprintf(s + k, 8, "d"); snprintf(t, sizeof t, s, (int)M32(va)); va += 4; } break;
        case 'u': case 'x': case 'X': case 'o': snprintf(s + k, 8, "%c", c); snprintf(t, sizeof t, s, (unsigned)M32(va)); va += 4; if (l > 1) va += 4; break;
        case 'c': snprintf(s + k, 8, "c"); snprintf(t, sizeof t, s, (int)M32(va)); va += 4; break;
        case 'p': snprintf(t, sizeof t, "%08X", (unsigned)M32(va)); va += 4; break;
        case 'f': case 'g': case 'e': case 'G': case 'E': snprintf(s + k, 8, "%c", c); snprintf(t, sizeof t, s, u2d(M64(va))); va += 8; break;
        case 's': { const char *q = M32(va) ? STR(M32(va)) : "(null)"; va += 4; size_t len = 0; while ((p < 0 || len < (size_t)p) && q[len]) len++;
            int left = strchr(s, '-') != 0, pad = w > (int)len ? w - (int)len : 0;
            if (!left) while (pad-- > 0) PUT(' ');
            for (size_t j = 0; j < len; j++) PUT(q[j]);
            if (left) while (pad-- > 0) PUT(' ');
            continue; }
        default: z_log("printf: unbekanntes Format %%%c", c); break;
        }
        for (char *q = t; *q; q++) PUT(*q);
    }
    if (cap) o[n < cap ? n : cap - 1] = 0;
    return (int)n;
}
void imp_sprintf(void) { static char b[16384]; int n = z_vformat(b, sizeof b, STR(A(1)), cpu.esp + 12); if (n >= (int)sizeof b) n = sizeof b - 1; memcpy(PTR(A(0)), b, n + 1); RET(n); }
void imp__vsnprintf(void) { u32 cap = A(1); static char b[16384]; int n = z_vformat(b, sizeof b, STR(A(2)), A(3)); u8 *o = PTR(A(0));
    if (n >= (int)sizeof b) n = sizeof b - 1;
    if ((u32)n < cap) memcpy(o, b, n + 1); else { memcpy(o, b, cap); if ((u32)n > cap) n = -1; } RET(n); }
void imp_printf(void) { char b[1000]; int n = z_vformat(b, sizeof b, STR(A(0)), cpu.esp + 8); if (b[0] && b[0] != '\n' && !strstr(b, "Loaded:")) z_log("spiel: %s", b); RET(n); }
void imp_fprintf(void);
/* ---- Dateien: Spiel bekommt kleine Nummern statt FILE* */
#define NF 64
static FILE *ft[NF];
static u32 iob;
static FILE *fh(u32 h) { return h > 0x1000 && h < 0x1000 + NF ? ft[h - 0x1000] : 0; }
void imp___iob_func(void) { if (!iob) { iob = G(z_malloc(96)); memset(PTR(iob), 0, 96); } RET(iob); }
void imp_fprintf(void) { char b[4000]; int n = z_vformat(b, sizeof b, STR(A(1)), cpu.esp + 12); FILE *f = fh(A(0)); if (f) fputs(b, f); else z_log("spiel: %s", b); RET(n); }
void imp_fopen(void) {
    char p[700]; const char *n = STR(A(0)), *m = STR(A(1)); int w = strpbrk(m, "wa+") != 0; FILE *f = 0; int k;
    char md[8]; snprintf(md, sizeof md, "%s%s", m, strchr(m, 'b') ? "" : "b");
    for (k = 1; k < NF && ft[k]; k++);
    if (k < NF && *n) f = fopen(z_path(n, p, sizeof p, w), md);
#ifdef Z_TRACE_FILES
    fprintf(stderr, "fopen %s %s -> %s\n", n, m, f ? "ok" : "FEHLT");
#endif
    if (!f) { RET(0); return; }
    ft[k] = f; RET(0x1000 + k);
}
void imp_fclose(void) { u32 h = A(0); FILE *f = fh(h); if (f) { fclose(f); ft[h - 0x1000] = 0; } RET(f ? 0 : -1); }
void imp_fread(void) { FILE *f = fh(A(3)); RET(f ? fread(PTR(A(0)), A(1), A(2), f) : 0); }
void imp_fwrite(void) { FILE *f = fh(A(3)); RET(f ? fwrite(PTR(A(0)), A(1), A(2), f) : A(2)); }
void imp_fseek(void) { FILE *f = fh(A(0)); RET(f ? fseek(f, (s32)A(1), (int)A(2)) : -1); }
void imp_ftell(void) { FILE *f = fh(A(0)); RET(f ? ftell(f) : -1); }
void imp_rewind(void) { FILE *f = fh(A(0)); if (f) rewind(f); RET(0); }
void imp_fgets(void) { FILE *f = fh(A(2)); u32 b = A(0); if (!f || !fgets(PTR(b), (int)A(1), f)) { RET(0); return; } char *s = PTR(b); size_t n = strlen(s); if (n > 1 && s[n - 2] == '\r') { s[n - 2] = '\n'; s[n - 1] = 0; } RET(b); }
/* ---- Speicher, Zeichenketten */
void imp_malloc(void) { RET(G(z_malloc(A(0)))); }
void imp_op_new(void) { RET(G(z_malloc(A(0)))); }
void imp_free(void) { z_free(PTR(A(0))); RET(0); }
void imp_op_delete(void) { z_free(PTR(A(0))); RET(0); }
void imp_realloc(void) { RET(G(z_realloc(A(0) ? PTR(A(0)) : 0, A(1)))); }
void imp__calloc_crt(void) { u32 n = A(0) * A(1); void *p = z_malloc(n); if (p) memset(p, 0, n); RET(G(p)); }
void imp_memset(void) { u32 d = A(0); memset(PTR(d), (int)A(1), A(2)); RET(d); }
void imp_memcpy(void) { u32 d = A(0); memmove(PTR(d), PTR(A(1)), A(2)); RET(d); }
void imp_memmove(void) { imp_memcpy(); }
void imp_strncpy(void) { u32 d = A(0); strncpy(PTR(d), STR(A(1)), A(2)); RET(d); }
/* ---- Zufall wie im Original (MSVC), damit sich das Spiel gleich verhaelt */
static u32 seed = 1;
void imp_srand(void) { seed = A(0); RET(0); }
void imp_rand(void) { seed = seed * 214013u + 2531011u; RET(seed >> 16 & 0x7fff); }
/* ---- Sortieren/Suchen mit Vergleichsfunktion des Spiels */
void imp_qsort(void) {
    u32 b = A(0), n = A(1), w = A(2), c = A(3); u8 t[256]; if (w > sizeof t) z_trap(0, "qsort");
    u32 tmp = G(z_malloc(w));
    for (u32 i = 1; i < n; i++) { memcpy(PTR(tmp), PTR(b + i * w), w); u32 j = i;
        while (j) { u32 a[2] = {b + (j - 1) * w, tmp}; if ((s32)z_guest_call(c, 2, a) <= 0) break; memcpy(PTR(b + j * w), PTR(b + (j - 1) * w), w); j--; }
        memcpy(PTR(b + j * w), PTR(tmp), w); }
    z_free(PTR(tmp)); RET(0);
}
void imp_bsearch(void) {
    u32 k = A(0), b = A(1), n = A(2), w = A(3), c = A(4), r = 0; s32 l = 0, h = (s32)n - 1;
    while (l <= h) { s32 m = l + (h - l) / 2; u32 a[2] = {k, b + m * w}; s32 q = (s32)z_guest_call(c, 2, a); if (!q) { r = a[1]; break; } if (q < 0) h = m - 1; else l = m + 1; }
    RET(r);
}
/* ---- Zeit */
void imp__time64(void) { s64 t = (s64)time(0); u32 p = A(0); if (p) M64(p) = (u64)t; cpu.edx = (u32)((u64)t >> 32); RET((u32)t); }
static u32 gtm;
void imp__localtime64(void) { time_t t = (time_t)M64(A(0)); struct tm *q = localtime(&t); if (!q) { RET(0); return; } if (!gtm) gtm = G(z_malloc(36));
    int v[9] = {q->tm_sec, q->tm_min, q->tm_hour, q->tm_mday, q->tm_mon, q->tm_year, q->tm_wday, q->tm_yday, q->tm_isdst}; memcpy(PTR(gtm), v, 36); RET(gtm); }
void imp_strftime(void) { int v[9]; struct tm q; memset(&q, 0, sizeof q); memcpy(v, PTR(A(3)), 36); q.tm_sec = v[0]; q.tm_min = v[1]; q.tm_hour = v[2]; q.tm_mday = v[3]; q.tm_mon = v[4]; q.tm_year = v[5]; q.tm_wday = v[6]; q.tm_yday = v[7]; q.tm_isdst = v[8]; RET(strftime(PTR(A(0)), A(1), STR(A(2)), &q)); }
/* ---- Mathematik (Argumente in xmm) */
void imp__libm_sse2_sin_precise(void) { cpu.x[0].d[0] = sin(cpu.x[0].d[0]); cpu.esp += 4; }
void imp__libm_sse2_cos_precise(void) { cpu.x[0].d[0] = cos(cpu.x[0].d[0]); cpu.esp += 4; }
void imp__libm_sse2_atan_precise(void) { cpu.x[0].d[0] = atan(cpu.x[0].d[0]); cpu.esp += 4; }
void imp__libm_sse2_sqrt_precise(void) { cpu.x[0].d[0] = sqrt(cpu.x[0].d[0]); cpu.esp += 4; }
void imp__libm_sse2_pow_precise(void) { cpu.x[0].d[0] = pow(cpu.x[0].d[0], cpu.x[1].d[0]); cpu.esp += 4; }
/* ---- Programmende */
void imp_exit(void) { z_log("exit(%d)", (int)A(0)); plat_exit((int)A(0)); }
void imp__exit(void) { imp_exit(); }
void imp__cexit(void) { RET(0); }
#define DEAD(n) void n(void) { z_trap(0, #n); }
DEAD(imp__purecall) DEAD(imp__CxxThrowException) DEAD(imp___CxxFrameHandler3) DEAD(imp__except_handler4_common) DEAD(imp__invoke_watson)
DEAD(imp__terminate__YAXXZ) DEAD(imp___crtTerminateProcess) DEAD(imp___crtUnhandledException) DEAD(imp__XcptFilter) DEAD(imp__amsg_exit)
DEAD(imp___Xbad_alloc_std__YAXXZ) DEAD(imp___Xout_of_range_std__YAXPBD_Z) DEAD(imp___Xlength_error_std__YAXPBD_Z)
/* ---- C-Startcode, wird nicht oder nur zum Schein gebraucht */
#define ZERO(n) void n(void) { RET(0); }
ZERO(imp___Syserror_map_std__YAPBDH_Z) ZERO(imp___Winerror_map_std__YAPBDH_Z)
ZERO(imp__lock) ZERO(imp__unlock) ZERO(imp__initterm) ZERO(imp__initterm_e) ZERO(imp___set_app_type) ZERO(imp___setusermatherr) ZERO(imp__configthreadlocale)
ZERO(imp___getmainargs) ZERO(imp__ismbblead) ZERO(imp___crtGetShowWindowMode) ZERO(imp___crtSetUnhandledExceptionFilter) ZERO(imp__controlfp_s)
ZERO(imp__crt_debugger_hook) ZERO(imp__acmdln) ZERO(imp__fmode) ZERO(imp__commode)
void imp__onexit(void) { RET(A(0)); }
void imp___dllonexit(void) { RET(A(0)); }
void imp_type_info_dtor(void) { RET(0); }
void imp_EncodePointer(void) { RETS(A(0), 1); }
void imp_DecodePointer(void) { RETS(A(0), 1); }
void imp_IsDebuggerPresent(void) { RETS(0, 0); }
void imp_IsProcessorFeaturePresent(void) { RETS(1, 1); }
void imp_GetCurrentProcessId(void) { RETS(1, 0); }
void imp_GetCurrentThreadId(void) { RETS(1, 0); }
void imp_GetUserDefaultLCID(void) { RETS(plat_lcid(), 0); }
void imp_QueryPerformanceCounter(void) { M64(A(0)) = plat_ticks(); RETS(1, 1); }
void imp_GetSystemTimeAsFileTime(void) { M64(A(0)) = 0; RETS(0, 1); }
