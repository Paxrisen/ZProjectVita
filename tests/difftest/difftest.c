/* Vergleichstest: fuehrt jede Funktion der echten Z.exe in unicorn und die C-Uebersetzung nativ aus
 * (gleicher zufaelliger Startzustand) und vergleicht Register, Speicher und Importaufrufe.
 * Aufruf: difftest Z.exe [laeufe] [teil] [teile] [nur-funktion-hex] */
#define _GNU_SOURCE
#include <unicorn/unicorn.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include "z_rt.h"
#include "z_table.h"
CPU cpu;
#define STK 0x10000000u
#define SCR 0x20000000u
#define RET 0x7ffe0000u
#define SSZ 0x40000u
typedef struct { u32 at, sz; u8 *uc, *init; } Reg;
static Reg R[] = {{0, 0x10000, 0, 0}, {STK, SSZ, 0, 0}, {SCR, SSZ, 0, 0}, {Z_FIXED_IMG, (Z_IMAGE_SIZE + 0xfff) & ~0xfffu, 0, 0}};
#define NR 4
static struct { const char *n; int w; } SC[] = {
 {"glScissor",4},{"glBindTexture",2},{"glTexImage2D",9},{"glTexParameteri",3},{"glBlendFunc",2},{"glEnable",1},{"glGenTextures",2},
 {"glEnableClientState",1},{"glClear",1},{"glClearColor",4},{"glDrawElements",4},{"glOrtho",12},{"glDisable",1},{"glColor4f",4},
 {"glRotatef",4},{"glMatrixMode",1},{"glViewport",4},{"glLineWidth",1},{"glVertexPointer",4},{"glDrawArrays",3},{"glColor4ub",4},
 {"glTexCoordPointer",4},{"glTranslatef",3},{"glDeleteTextures",2},{"EncodePointer",1},{"DecodePointer",1},{"QueryPerformanceCounter",1},
 {"IsProcessorFeaturePresent",1},{"GetSystemTimeAsFileTime",1},{0,0}};
static int sargs[512], noret[512];
static u64 rs; static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (u32)(rs >> 16); }
static u32 val(int globals) {
    u32 k = rnd() % 100;
    if (k < 34) return SCR + (rnd() % (SSZ / 2) & ~3u);
    if (k < 38) return z_functab[rnd() % z_nfuncs].rva + IMG;
    if (k < 46) return globals ? IMG + 0x77000 + (rnd() % 0x20c000 & ~3u) : 0;
    if (k < 74) return rnd() % 40;
    if (k < 80) return f2u((float)(s32)(rnd() % 2000 - 1000) / 8);
    if (k < 84) return (u32) - (s32)(rnd() % 300);
    if (k < 92) return (rnd() % 60) | (rnd() % 60) << 16;
    if (k < 97) return (rnd() & 0x07070707);
    return rnd();
}
/* ---- Importe: auf beiden Seiten gleich simuliert */
static u32 iseed; static u64 ihash; static int icount, bad;
static u32 imp_common(int idx, const u8 *stk, u32 esp) {
    u32 a[4]; memcpy(a, stk + (esp + 4 - STK), 16);
    ihash = (ihash ^ (u32)idx ^ esp) * 0x100000001b3ull;
    for (int k = 0; k < 4; k++) ihash = (ihash ^ a[k]) * 0x100000001b3ull;
    if (noret[idx] || ++icount > 3000) bad = 1;
    u32 h = (iseed + icount) * 2654435761u; h ^= h >> 15;
    return h % 10 < 5 ? SCR + SSZ / 2 + (h >> 8) % (SSZ / 4) * 1u / 16 * 16 : h % 10 < 8 ? 0 : (h >> 8) % 50;
}
static jmp_buf jb; static volatile int jwhy; static const char *twhy; static u32 tva;
void z_trap(u32 va, const char *w) { twhy = w; tva = va; jwhy = 1; siglongjmp(jb, 1); }
void z_imp_call(int idx) {
    if (cpu.esp < STK || cpu.esp > STK + SSZ - 64) z_trap(0, "esp");
    u32 r = imp_common(idx, (u8 *)P(STK), cpu.esp);
    if (bad) z_trap(0, "import-ende");
    if (strstr(z_imptab[idx].name, "libm")) cpu.x[0].d[0] = 1.25;
    else { cpu.eax = r; cpu.ecx = r ^ 5; cpu.edx = r + 9; }
    cpu.esp += 4 + 4 * sargs[idx];
}
static int find(u32 rva) { int l = 0, h = z_nfuncs - 1; while (l <= h) { int m = (l + h) / 2; if (z_functab[m].rva == rva) return m; if (z_functab[m].rva < rva) l = m + 1; else h = m - 1; } return -1; }
static int find_imp(u32 rva) { for (u32 k = 0; k < z_nimports; k++) if (z_imptab[k].slot == rva) return k; return -1; }
void z_call_ind(u32 t) {
    int k = find(t - IMG); if (k >= 0) { z_functab[k].fn(); return; }
    k = find_imp(t - IMG); if (k >= 0) { z_imp_call(k); return; }
    jwhy = 2; siglongjmp(jb, 1);
}
static void onsig(int s) { jwhy = s == SIGALRM ? 3 : 4; siglongjmp(jb, 1); }
/* ---- unicorn */
static u32 blk[200000][2]; static int nblk; static u8 cov[Z_TEXT_HI];
static u32 ISLO, ISHI;
static void on_block(uc_engine *uc, uint64_t a, uint32_t sz, void *u) {
    u32 v = (u32)a - IMG;
    if (v >= Z_TEXT_LO && v < Z_TEXT_HI) { if (nblk < 30000) { blk[nblk][0] = v; blk[nblk++][1] = sz; return; } }
    else if (v >= ISLO && v < ISHI) {
        int idx = find_imp(v); u32 esp, ra; uc_reg_read(uc, UC_X86_REG_ESP, &esp);
        if (idx >= 0 && esp >= STK && esp < STK + SSZ - 64) {
            u32 r = imp_common(idx, R[1].uc, esp);
            if (!bad) {
                memcpy(&ra, R[1].uc + (esp - STK), 4);
                if (strstr(z_imptab[idx].name, "libm")) { X x; uc_reg_read(uc, UC_X86_REG_XMM0, &x); x.d[0] = 1.25; uc_reg_write(uc, UC_X86_REG_XMM0, &x); }
                else { u32 c = r ^ 5, d = r + 9; uc_reg_write(uc, UC_X86_REG_EAX, &r); uc_reg_write(uc, UC_X86_REG_ECX, &c); uc_reg_write(uc, UC_X86_REG_EDX, &d); }
                esp += 4 + 4 * sargs[idx]; uc_reg_write(uc, UC_X86_REG_ESP, &esp); uc_reg_write(uc, UC_X86_REG_EIP, &ra);
                return;
            }
        }
    }
    bad = 1; uc_emu_stop(uc);
}
static const int UR[8] = {UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_ESI, UC_X86_REG_EDI};
static int same32(u32 a, u32 b) { return a == b || ((a & 0x7fffffff) > 0x7f800000 && (b & 0x7fffffff) > 0x7f800000); }
int main(int c, char **v) {
    int runs = c > 2 ? atoi(v[2]) : 60, part = c > 3 ? atoi(v[3]) : 0, parts = c > 4 ? atoi(v[4]) : 1; u32 only = c > 5 ? strtoul(v[5], 0, 16) - Z_PREF_BASE : 0;
    setvbuf(stdout, 0, _IOLBF, 0);
    FILE *f = fopen(v[1], "rb"); static u8 exe[1 << 20]; size_t n = fread(exe, 1, sizeof exe, f); (void)n; fclose(f);
    for (u32 k = 0; k < z_nimports; k++) {
        for (int j = 0; SC[j].n; j++) if (!strcmp(SC[j].n, z_imptab[k].name)) sargs[k] = SC[j].w;
        if (strstr(z_imptab[k].name, "exit") && !strstr(z_imptab[k].name, "onexit")) noret[k] = 1;
        if (strstr(z_imptab[k].name, "_Xl") || strstr(z_imptab[k].name, "_Xo") || strstr(z_imptab[k].name, "_Xb") || strstr(z_imptab[k].name, "Throw") || strstr(z_imptab[k].name, "terminate") || strstr(z_imptab[k].name, "Terminate")) noret[k] = 1;
    }
    ISLO = z_imptab[0].slot; ISHI = z_imptab[z_nimports - 1].slot + 4;
    uc_engine *uc; uc_open(UC_ARCH_X86, UC_MODE_32, &uc);
    for (int k = 0; k < NR; k++) {
        if (mmap((void *)P(R[k].at), R[k].sz, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) { perror("mmap"); return 1; }
        R[k].uc = mmap(0, R[k].sz, 7, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); R[k].init = calloc(R[k].sz, 1);
        if (uc_mem_map_ptr(uc, R[k].at, R[k].sz, UC_PROT_ALL, R[k].uc)) return 2;
    }
    uc_mem_map(uc, RET, 0x1000, UC_PROT_ALL);
    /* EXE laden + verschieben */
    u8 *im = R[3].init; u32 pe = *(u32 *)(exe + 0x3c), ns = *(u16 *)(exe + pe + 6), sh = pe + 24 + *(u16 *)(exe + pe + 20);
    for (u32 k = 0; k < ns; k++, sh += 40) { u32 *s = (u32 *)(exe + sh + 8); memcpy(im + s[1], exe + s[3], s[2]); }
    u32 rr = *(u32 *)(exe + pe + 24 + 96 + 40), re = rr + *(u32 *)(exe + pe + 24 + 96 + 44); u8 *rb = malloc(re - rr); memcpy(rb, im + rr, re - rr);
    for (u32 p = 0; p < re - rr;) { u32 pg = *(u32 *)(rb + p), s = *(u32 *)(rb + p + 4); if (!s) break; for (u32 q = 8; q < s; q += 2) { u16 e = *(u16 *)(rb + p + q); if (e >> 12 == 3) *(u32 *)(im + pg + (e & 0xfff)) += IMG - Z_PREF_BASE; } p += s; }
    for (u32 k = 0; k < z_nimports; k++) *(u32 *)(im + z_imptab[k].slot) = IMG + z_imptab[k].slot;
    u8 *im0 = malloc(R[3].sz); memcpy(im0, im, R[3].sz);
    uc_hook hh; uc_hook_add(uc, &hh, UC_HOOK_BLOCK, on_block, 0, 1, 0);
    static u8 alt[65536]; stack_t ss = {.ss_sp = alt, .ss_size = sizeof alt}; sigaltstack(&ss, 0);
    struct sigaction sa = {.sa_handler = onsig, .sa_flags = SA_ONSTACK | SA_NODEFER}; sigaction(SIGSEGV, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0); sigaction(SIGALRM, &sa, 0);
    long ok = 0, skip = 0, fail = 0; int ffail = 0, never = 0, ftot = 0;
    for (u32 fi = 0; fi < z_nfuncs; fi++) {
        u32 rva = z_functab[fi].rva; if (only ? rva != only : (int)(fi % parts) != part) continue;
        int good = 0, shown = 0; ftot++;
        for (int t = 0; t < runs; t++) {
            rs = 0x9E3779B97F4A7C15ull * (fi * 1000003ull + t + 1);
            for (u32 k = 0; k < SSZ; k += 4) { *(u32 *)(R[2].init + k) = val(1); }
            for (u32 k = SSZ - 0x4000; k < SSZ; k += 4) *(u32 *)(R[1].init + k) = val(1);
            memcpy(im + 0x77000, im0 + 0x77000, R[3].sz - 0x77000);
            if (t & 1) { int d = t & 2 ? 3 : 25; for (u32 k = 0xa6200; k < 0x283000; k += 4 * (1 + rnd() % d)) *(u32 *)(im + k) = val(1); }
            for (int k = 0; k < NR; k++) { memcpy(R[k].uc, R[k].init, R[k].sz); memcpy((void *)P(R[k].at), R[k].init, R[k].sz); }
            CPU s; memset(&s, 0, sizeof s); u32 *g = &s.eax; for (int k = 0; k < 8; k++) g[k] = val(1);
            if (t % 3 == 0) for (int k = 0; k < 8; k++) if (rnd() & 1) g[k] = rnd() % 20;
            s.esp = STK + SSZ - 0x2000; for (int k = 0; k < 8; k++) for (int j = 0; j < 4; j++) s.x[k].f[j] = j ? 0 : (float)(s32)(rnd() % 1000 - 300) / 4;
            u32 ra = RET; memcpy(R[1].uc + (s.esp - STK), &ra, 4); M32(s.esp) = ra;
            iseed = rnd(); ihash = 0; icount = 0; bad = 0; nblk = 0;
            for (int k = 0; k < 8; k++) { uc_reg_write(uc, UR[k], &g[k]); uc_reg_write(uc, UC_X86_REG_XMM0 + k, &s.x[k]); }
            u32 efl = 0x202; uc_reg_write(uc, UC_X86_REG_EFLAGS, &efl);
            uc_err e = uc_emu_start(uc, IMG + rva, RET, 0, 0);
            u32 eip; uc_reg_read(uc, UC_X86_REG_EIP, &eip);
            if (e || bad || eip != RET) { skip++; if (only && t < 20) printf("  uebersprungen: %s bad=%d eip=%x\n", uc_strerror(e), bad, eip - IMG + Z_PREF_BASE); continue; }
            u64 uh = ihash; int uic = icount;
            cpu = s; ihash = 0; icount = 0; bad = 0; jwhy = 0;
            struct itimerval it = {{0, 0}, {2, 0}}, z0 = {{0, 0}, {0, 0}}; setitimer(ITIMER_REAL, &it, 0);
            if (!sigsetjmp(jb, 1)) z_functab[fi].fn();
            setitimer(ITIMER_REAL, &z0, 0);
            if (jwhy == 2) { skip++; continue; }
            char why[200] = "";
            if (jwhy) snprintf(why, 200, "abbruch %d %s %x", jwhy, jwhy == 1 ? twhy : "", jwhy == 1 ? tva : 0);
            else {
                u32 *o = &cpu.eax; for (int k = 0; k < 8; k++) { u32 q; uc_reg_read(uc, UR[k], &q); if (q != o[k]) snprintf(why, 200, "reg%d orig=%x neu=%x", k, q, o[k]); }
                for (int k = 0; k < 8 && !*why; k++) { X q; uc_reg_read(uc, UC_X86_REG_XMM0 + k, &q); if (memcmp(&q, &cpu.x[k], 16)) for (int j = 0; j < 4; j++) if (!same32(q.u[j], cpu.x[k].u[j]) && !(q.d[j / 2] != q.d[j / 2] && cpu.x[k].d[j / 2] != cpu.x[k].d[j / 2])) snprintf(why, 200, "xmm%d.%d orig=%x neu=%x", k, j, q.u[j], cpu.x[k].u[j]); }
                if (!*why && (uh != ihash || uic != icount)) snprintf(why, 200, "importe %d/%d", uic, icount);
                for (int k = 0; k < NR && !*why; k++) if (memcmp(R[k].uc, (void *)P(R[k].at), R[k].sz)) for (u32 j = 0; j < R[k].sz; j += 4) { u32 x = *(u32 *)(R[k].uc + j), y = M32(R[k].at + j); if (!same32(x, y)) { snprintf(why, 200, "speicher %x orig=%x neu=%x", R[k].at + j, x, y); break; } }
            }
            if (*why) { fail++; if (!shown++) { ffail++; printf("FEHLER f_%x lauf %d: %s\n", rva + Z_PREF_BASE, t, why); } }
            else { ok++; good++; for (int k = 0; k < nblk; k++) memset(cov + blk[k][0], 1, blk[k][1]); }
        }
        if (!good) never++;
    }
    long cv = 0; for (u32 k = Z_TEXT_LO; k < Z_TEXT_HI; k++) cv += cov[k];
    printf("Teil %d: Funktionen %d, davon fehlerhaft %d, ohne auswertbaren Lauf %d | Laeufe gleich %ld, abweichend %ld, nicht auswertbar %ld | gepruefte Codebytes %ld\n", part, ftot, ffail, never, ok, fail, skip, cv);
    char nm[64]; snprintf(nm, 64, "build/cov_%d.bin", part); f = fopen(nm, "wb"); if (f) { fwrite(cov, 1, sizeof cov, f); fclose(f); }
    return fail != 0;
}
