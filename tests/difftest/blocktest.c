/* Abschnittstest: springt jeden Codeabschnitt mit zufaelligem Zustand an, Original (unicorn) gegen Uebersetzung.
 * Ein Abschnitt endet vor call/ret/indirektem Sprung oder nach einigen Sprungzielen. Aufruf: blocktest Z.exe laeufe teil teile */
#define _GNU_SOURCE
#include <unicorn/unicorn.h>
#include <sys/mman.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include "z_rt.h"
#include "z_table.h"
#include "z_funcs.h"
CPU cpu;
#define STK 0x10000000u
#define SCR 0x20000000u
#define SSZ 0x40000u
static struct { u32 rva; zfn fn; } ST[] = {
#include "starts.inc"
};
static struct { u32 rva; int m; } MK[] = {
#include "marks.inc"
};
#define NST (sizeof ST / sizeof ST[0])
static u8 shown[NST];
static u8 mk[Z_TEXT_HI + 16], cov[Z_TEXT_HI + 16];
typedef struct { u32 at, sz; u8 *uc, *init; } Reg;
static Reg R[] = {{0, 0x10000, 0, 0}, {STK, SSZ, 0, 0}, {SCR, SSZ, 0, 0}, {Z_FIXED_IMG, (Z_IMAGE_SIZE + 0xfff) & ~0xfffu, 0, 0}};
#define NR 4
static u64 rs; static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (u32)(rs >> 16); }
static u32 val(void) {
    u32 k = rnd() % 100;
    if (k < 38) return SCR + 0x4000 + (rnd() % (SSZ - 0x10000) & ~3u);
    if (k < 46) return IMG + 0x77000 + (rnd() % 0x200000 & ~3u);
    if (k < 74) return rnd() % 40;
    if (k < 80) return f2u((float)(s32)(rnd() % 2000 - 1000) / 8);
    if (k < 84) return (u32) - (s32)(rnd() % 300);
    if (k < 89) { static const u32 e[] = {0x8000, 0xffff, 0x7fff, 0x80, 0xff, 0x7f, 0x80000000, 0x7fffffff, 0xffffffff, 0xff80, 0xc000, 0x80008000}; return e[rnd() % 12] ^ (rnd() & 1); }
    if (k < 92) return (rnd() % 60) | (rnd() % 60) << 16;
    if (k < 96) return rnd() & 0x07070707;
    return rnd();
}
u32 z_start; int z_budget; static u32 stopva;
static jmp_buf jb; static volatile int jwhy; static const char *twhy; static u32 tva;
void z_stop(u32 va) { stopva = va; }
void z_trap(u32 va, const char *w) { twhy = w; tva = va; jwhy = 1; siglongjmp(jb, 1); }
void z_imp_call(int i) { (void)i; } void z_call_ind(u32 t) { (void)t; }
static void onsig(int s) { jwhy = 2 + s; siglongjmp(jb, 1); }
static int ubud, ustop, nin, first; static u32 ua, tr[4096][2];
static void on_code(uc_engine *uc, uint64_t a, uint32_t sz, void *u) {
    u32 v = (u32)a - IMG;
    if (v < Z_TEXT_LO || v >= Z_TEXT_HI || nin >= 4000) { ustop = 2; uc_emu_stop(uc); return; }
    int m = mk[v];
    if ((m & 4) && !first) { ustop = 1; ua = v; uc_emu_stop(uc); return; }
    if ((m & 1) && ubud-- <= 0) { ustop = 1; ua = v; uc_emu_stop(uc); return; }
    if (m & 2) { ustop = 1; ua = v; uc_emu_stop(uc); return; }
    first = 0; tr[nin][0] = v; tr[nin++][1] = sz;
}
static const int UR[8] = {UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_ESI, UC_X86_REG_EDI};
static int nan32(u32 a) { return (a & 0x7fffffff) > 0x7f800000; }
static int same32(u32 a, u32 b) { return a == b || (nan32(a) && nan32(b)); }
static int samex(X q, X n) { for (int j = 0; j < 4; j++) if (!same32(q.u[j], n.u[j]) && !(q.d[j / 2] != q.d[j / 2] && n.d[j / 2] != n.d[j / 2])) return 0; return 1; }
int main(int c, char **v) {
    int runs = atoi(v[2]), part = atoi(v[3]), parts = atoi(v[4]); (void)c;
    for (u32 k = 0; k < sizeof MK / sizeof MK[0]; k++) mk[MK[k].rva] = MK[k].m;
    FILE *f = fopen(v[1], "rb"); static u8 exe[1 << 20]; size_t n = fread(exe, 1, sizeof exe, f); (void)n; fclose(f);
    uc_engine *uc; uc_open(UC_ARCH_X86, UC_MODE_32, &uc);
    for (int k = 0; k < NR; k++) {
        if (mmap((void *)P(R[k].at), R[k].sz, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) { perror("mmap"); return 1; }
        R[k].uc = mmap(0, R[k].sz, 7, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); R[k].init = calloc(R[k].sz, 1);
        if (uc_mem_map_ptr(uc, R[k].at, R[k].sz, k == 3 ? UC_PROT_ALL : 3, R[k].uc)) return 2;
    }
    u8 *im = R[3].init; u32 pe = *(u32 *)(exe + 0x3c), ns = *(u16 *)(exe + pe + 6), sh = pe + 24 + *(u16 *)(exe + pe + 20);
    for (u32 k = 0; k < ns; k++, sh += 40) { u32 *s = (u32 *)(exe + sh + 8); memcpy(im + s[1], exe + s[3], s[2]); }
    u32 rr = *(u32 *)(exe + pe + 24 + 96 + 40), re = rr + *(u32 *)(exe + pe + 24 + 96 + 44); u8 *rb = malloc(re - rr); memcpy(rb, im + rr, re - rr);
    for (u32 p = 0; p < re - rr;) { u32 pg = *(u32 *)(rb + p), s = *(u32 *)(rb + p + 4); if (!s) break; for (u32 q = 8; q < s; q += 2) { u16 e = *(u16 *)(rb + p + q); if (e >> 12 == 3) *(u32 *)(im + pg + (e & 0xfff)) += IMG - Z_PREF_BASE; } p += s; }
    u8 *im0 = malloc(R[3].sz); memcpy(im0, im, R[3].sz);
    uc_hook hh; uc_hook_add(uc, &hh, UC_HOOK_CODE, on_code, 0, 1, 0);
    static u8 alt[65536]; stack_t ss = {.ss_sp = alt, .ss_size = sizeof alt}; sigaltstack(&ss, 0);
    struct sigaction sa = {.sa_handler = onsig, .sa_flags = SA_ONSTACK | SA_NODEFER}; sigaction(SIGSEGV, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0);
    long ok = 0, skip = 0, fail = 0, never = 0, tot = 0; int since = 1 << 30, dirty = 1, round = 0;
    for (int t = 0; t < runs; t++) for (u32 si = part; si < NST; si += parts) {
        if (!t) tot++;
        rs = 0x9E3779B97F4A7C15ull * (si * 100003ull + t + 1);
        if (++since > 400) {
            since = 0; round++; for (int k = 0; k < 3; k++) for (u32 j = 0; j < R[k].sz; j += 4) *(u32 *)(R[k].init + j) = k ? val() : rnd() % 9 ? 0 : val();
            memcpy(im + 0x77000, im0 + 0x77000, R[3].sz - 0x77000);
            if (round % 3) { int d = round % 3 == 1 ? 3 : 20; for (u32 k = 0xa6200; k < 0x283000; k += 4 * (1 + rnd() % d)) *(u32 *)(im + k) = val(); }
            for (int k = 0; k < NR; k++) { memcpy(R[k].uc, R[k].init, R[k].sz); memcpy((void *)P(R[k].at), R[k].init, R[k].sz); } dirty = 0;
        }
        if (dirty) { for (int k = 0; k < NR; k++) memcpy((void *)P(R[k].at), R[k].uc, R[k].sz); dirty = 0; }
        CPU s; memset(&s, 0, sizeof s); u32 *g = &s.eax; for (int k = 0; k < 8; k++) g[k] = val();
        if (t % 3 == 0) for (int k = 0; k < 8; k++) if (rnd() & 1) g[k] = rnd() % 20;
        if (t % 5 == 4) for (int k = 0; k < 8; k++) if (rnd() & 1) g[k] = SCR + 0x4000 + (rnd() % 0x30000 & ~3u);
        if (rnd() % 3 == 0) g[rnd() % 8] = g[rnd() % 8];                       /* Gleichstand */
        if (rnd() % 4 == 0) { int k = rnd() % 8; g[k] = (g[k] & 0xffff0000u) | 0x8000 | (rnd() & 0x7fff); }
        s.esp = STK + 0x20000 + (rnd() % 0x1000 & ~3u); if (rnd() % 8) s.ebp = s.esp + (rnd() % 0x800 & ~3u);
        for (int k = 0; k < 8; k++) switch (rnd() % 4) { case 0: s.x[k].d[0] = (double)(s32)(rnd() % 1000 - 300) / 4; break; case 1: for (int j = 0; j < 4; j++) s.x[k].u[j] = val(); break; default: s.x[k].f[0] = (float)(s32)(rnd() % 1000 - 300) / 4; }
        int bud = 1 + (t ? rnd() % 5 : 0);
        for (int k = 0; k < 8; k++) { uc_reg_write(uc, UR[k], &g[k]); uc_reg_write(uc, UC_X86_REG_XMM0 + k, &s.x[k]); }
        u32 efl = 0x202; uc_reg_write(uc, UC_X86_REG_EFLAGS, &efl);
        ubud = bud; ustop = 0; nin = 0; first = 1;
        uc_err e = uc_emu_start(uc, IMG + ST[si].rva, 0xfffffff0u, 0, 0);
        if (e || ustop != 1) { skip++; dirty = 1; continue; }
        cpu = s; z_start = ST[si].rva + Z_PREF_BASE; z_budget = bud; stopva = 0; jwhy = 0;
        if (!sigsetjmp(jb, 1)) ST[si].fn();
        char why[200] = "";
        if (jwhy) snprintf(why, 200, "abbruch %d %s %x", jwhy, jwhy == 1 ? twhy : "", jwhy == 1 ? tva : 0);
        else if (stopva != ua + Z_PREF_BASE) snprintf(why, 200, "Ende orig=%x neu=%x", ua + Z_PREF_BASE, stopva);
        else {
            u32 *o = &cpu.eax; for (int k = 0; k < 8; k++) { u32 q; uc_reg_read(uc, UR[k], &q); if (q != o[k] ) snprintf(why, 200, "reg%d orig=%x neu=%x", k, q, o[k]); }
            for (int k = 0; k < 8 && !*why; k++) { X q; uc_reg_read(uc, UC_X86_REG_XMM0 + k, &q); if (!samex(q, cpu.x[k])) snprintf(why, 200, "xmm%d orig=%x:%x neu=%x:%x", k, q.u[1], q.u[0], cpu.x[k].u[1], cpu.x[k].u[0]); }
            for (int k = 0; k < NR && !*why; k++) if (memcmp(R[k].uc, (void *)P(R[k].at), R[k].sz)) { dirty = 1; for (u32 j = 0; j < R[k].sz; j += 4) { u32 x = *(u32 *)(R[k].uc + j), y = M32(R[k].at + j); if (!same32(x, y)) { snprintf(why, 200, "speicher %x orig=%x neu=%x", R[k].at + j, x, y); break; } } }
        }
        if (*why) { fail++; dirty = 1; if (!shown[si]) shown[si] = 1, printf("FEHLER Abschnitt %x lauf %d: %s\n", ST[si].rva + Z_PREF_BASE, t, why); }
        else { ok++; for (int k = 0; k < nin; k++) memset(cov + tr[k][0], 1, tr[k][1]); }
    }
    for (u32 si = part; si < NST; si += parts) if (!cov[ST[si].rva]) never++;
    printf("Teil %d: Abschnitte %ld, nie auswertbar %ld | gleich %ld, abweichend %ld, nicht auswertbar %ld\n", part, tot, never, ok, fail, skip);
    char nm[64]; snprintf(nm, 64, "build/bcov_%d.bin", part); f = fopen(nm, "wb"); if (f) { fwrite(cov, 1, Z_TEXT_HI, f); fclose(f); }
    return fail != 0;
}
