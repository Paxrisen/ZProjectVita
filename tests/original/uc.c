/* Vergleichslauf: fuehrt den ORIGINALEN Maschinencode der Z.exe aus (Emulator unicorn) statt der Uebersetzung.
 * Betriebssystem-Schicht (imp_*), Haken und Skripte sind dieselben wie in build/z_linux -> der Spielstand muss Byte fuer Byte gleich sein. */
#include <unicorn/unicorn.h>
#include <stdio.h>
#include <stdlib.h>
#include "z_rt.h"
#include "z_table.h"
#define MAGIC 0x31100000u
#define SL 0x31230000u
static uc_engine *uc; static int depth; static u32 hookrva[64]; static int nh; static u32 skip;
static const int UR[8] = {UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_ESI, UC_X86_REG_EDI};
static u32 stopat;
static void onhook(uc_engine *u, uint64_t a, uint32_t s, void *d) { if ((u32)a == skip) { skip = 0; return; } stopat = (u32)a; uc_emu_stop(u); }
static void die(const char *w, u32 eip, int e) { fprintf(stderr, "UC %s bei %x: %s\n", w, eip - IMG + 0x400000, uc_strerror(e)); exit(9); }
/* Z_WACHE=von,bis,r|w : welche Befehle lesen/schreiben diesen Speicherbereich? Ausgabe am Ende */
static struct { u32 pc, ad, n, v; } wt[4096]; static int nw;
static void onmem(uc_engine *u, uc_mem_type ty, uint64_t a, int sz, int64_t v, void *d) { u32 pc; uc_reg_read(u, UC_X86_REG_EIP, &pc); for (int k = 0; k < nw; k++) if (wt[k].pc == pc && wt[k].ad == (u32)a) { wt[k].n++; wt[k].v = v; return; } if (nw < 4096) { wt[nw].pc = pc; wt[nw].ad = a; wt[nw].v = v; wt[nw++].n = 1; } }
/* Z_PUNKT=adr[,adr..] : Register ausgeben, wenn der Befehl erreicht wird */
static void onpt(uc_engine *u, uint64_t a, uint32_t s, void *d) { u32 r[8]; for (int k = 0; k < 8; k++) uc_reg_read(u, UR[k], &r[k]); fprintf(stderr, "PUNKT %x eax=%x ecx=%x edx=%x ebx=%x esi=%x edi=%x\n", (u32)a - IMG + 0x400000, r[0], r[1], r[2], r[3], r[6] - IMG + 0x400000, r[7]); }
void z_ende(void) { for (int k = 0; k < nw; k++) fprintf(stderr, "WACHE %x adr %x mal %u wert %x\n", wt[k].pc - IMG + 0x400000, wt[k].ad - IMG + 0x400000, wt[k].n, wt[k].v); }
static void init(void) {
    uc_err e; if ((e = uc_open(UC_ARCH_X86, UC_MODE_32, &uc))) die("open", 0, e);
    if ((e = uc_mem_map_ptr(uc, IMG, (Z_IMAGE_SIZE + 0xfff) & ~0xfffu, UC_PROT_ALL, (void *)P(IMG)))) die("map", 0, e);
    if ((e = uc_mem_map_ptr(uc, 0x40000000u, 0x20000000u, UC_PROT_READ | UC_PROT_WRITE, (void *)P(0x40000000u)))) die("map2", 0, e);
    static u8 mg[4096] __attribute__((aligned(4096))); memset(mg, 0xf4, sizeof mg); if ((e = uc_mem_map_ptr(uc, MAGIC, 4096, UC_PROT_ALL, mg))) die("map3", 0, e);
    static u8 teb[4096] __attribute__((aligned(4096))); memset(teb, 0xff, 4); uc_mem_map_ptr(uc, 0, 4096, UC_PROT_READ | UC_PROT_WRITE, teb);      /* fs = 0 -> Seite 0 ist der TEB */
    static uc_hook h[600]; int n = 0; extern const u32 z_hookrva[]; extern const int z_nhooks;
    for (int k = 0; k < z_nhooks; k++) uc_hook_add(uc, &h[n++], UC_HOOK_CODE, onhook, 0, IMG + z_hookrva[k], IMG + z_hookrva[k]);
    for (u32 k = 0; k < z_nimports; k++) uc_hook_add(uc, &h[n++], UC_HOOK_CODE, onhook, 0, IMG + z_imptab[k].slot, IMG + z_imptab[k].slot);
    uc_hook_add(uc, &h[n++], UC_HOOK_CODE, onhook, 0, MAGIC, MAGIC);
    { char *w = getenv("Z_PUNKT"); u32 a; while (w && sscanf(w, "%x", &a) == 1) { uc_hook_add(uc, &h[n++], UC_HOOK_CODE, onpt, 0, (uint64_t)IMG + a - 0x400000, (uint64_t)IMG + a - 0x400000); if ((w = strchr(w, ','))) w++; } }
    { char *w = getenv("Z_WACHE"); u32 a, b; char m = 'w'; if (w && sscanf(w, "%x,%x,%c", &a, &b, &m) >= 2) { uc_hook_add(uc, &h[n++], m == 'r' ? UC_HOOK_MEM_READ : UC_HOOK_MEM_WRITE, onmem, 0, (uint64_t)IMG + a - 0x400000, (uint64_t)IMG + b - 0x400000); } }
}
static void put(void) { u32 *g = &cpu.eax; for (int k = 0; k < 8; k++) { uc_reg_write(uc, UR[k], &g[k]); uc_reg_write(uc, UC_X86_REG_XMM0 + k, &cpu.x[k]); } u32 fl = 0x202; uc_reg_write(uc, UC_X86_REG_EFLAGS, &fl); }
static void get(void) { u32 *g = &cpu.eax; for (int k = 0; k < 8; k++) { uc_reg_read(uc, UR[k], &g[k]); uc_reg_read(uc, UC_X86_REG_XMM0 + k, &cpu.x[k]); } }
static zfn impfn(u32 a) { for (u32 k = 0; k < z_nimports; k++) if (IMG + z_imptab[k].slot == a) return z_imptab[k].fn; return 0; }
static zfn tabfn(u32 rva) { int l = 0, h = z_nfuncs - 1; while (l <= h) { int m = (l + h) / 2; if (z_functab[m].rva == rva) return z_functab[m].fn; if (z_functab[m].rva < rva) l = m + 1; else h = m - 1; } return 0; }
/* wie ein Aufruf der uebersetzten Funktion: esp zeigt auf den Platz der Ruecksprungadresse */
void z_uc_call(u32 rva) {
    if (!uc) init();
    u32 sp0 = cpu.esp, keep = M32(sp0), pc = IMG + rva; M32(sp0) = MAGIC; put(); depth++;
    for (;;) {
        skip = pc; stopat = 0; uc_err e = uc_emu_start(uc, pc, 0xffffffffu, 0, 0); if (e || !stopat) { uc_reg_read(uc, UC_X86_REG_EIP, &pc); die("Fehler", pc, e); }
        pc = stopat; get();
        if (pc == MAGIC && cpu.esp > sp0) break;
        zfn f = impfn(pc); if (!f) f = tabfn(pc - IMG); if (!f) die("ohne Ziel", pc, 0);
        u32 ret = M32(cpu.esp); f(); if (ret == MAGIC && cpu.esp > sp0) break; pc = ret; put();
    }
    skip = 0; depth--; (void)keep;
}
