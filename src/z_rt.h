/* Laufzeit-Kopf fuer den aus Z.exe uebersetzten Code (tools/recomp_z.py).
 * Speicher: Zeiger des Spiels = echte 32-Bit-Zeiger. IMG = Ladeadresse des EXE-Abbilds.
 * ZTEST: Vergleichstest auf x86-64 (Ruecksprungadressen werden mitgeschrieben). */
#ifndef Z_RT_H
#define Z_RT_H
#include <stdint.h>
#include <string.h>
#include <math.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef union { float f[4]; double d[2]; u32 u[4]; s32 i[4]; u64 q[2]; } X;
typedef struct { u32 eax, ecx, edx, ebx, esp, ebp, esi, edi, fs; X x[8]; } CPU;
extern CPU cpu; extern u32 z_delay;
typedef void (*zfn)(void);

#ifdef Z_FIXED_IMG
#define IMG ((u32)Z_FIXED_IMG)
#else
extern u8 z_image[];
#define IMG ((u32)(uintptr_t)z_image)
#endif
#ifdef ZTEST   /* Test: Seite 0 liegt als Schatten woanders (Linux erlaubt kein mmap auf 0) */
#define Z_SHADOW0 0x30000000u
static inline uintptr_t P(u32 a) { return a < 0x10000u ? a + Z_SHADOW0 : a; }
#else
#define P(a) ((uintptr_t)(u32)(a))
#endif
/* packed: x86 erlaubt unausgerichtete Zugriffe, auch bei float/double */
typedef struct { u16 v; } __attribute__((packed, may_alias)) pu16;
typedef struct { u32 v; } __attribute__((packed, may_alias)) pu32;
typedef struct { u64 v; } __attribute__((packed, may_alias)) pu64;
#define M8(a)  (*(u8 *)P(a))
#define M16(a) (((pu16 *)P(a))->v)
#define M32(a) (((pu32 *)P(a))->v)
#define M64(a) (((pu64 *)P(a))->v)
static inline float  u2f(u32 v) { float f; memcpy(&f, &v, 4); return f; }
static inline u32    f2u(float f) { u32 v; memcpy(&v, &f, 4); return v; }
static inline double u2d(u64 v) { double f; memcpy(&f, &v, 8); return f; }
static inline u64    d2u(double f) { u64 v; memcpy(&v, &f, 8); return v; }
#define MF(a) u2f(M32(a))
#define MD(a) u2d(M64(a))
static inline X MX(u32 a) { X x; memcpy(&x, (void *)P(a), 16); return x; }
static inline void SX(u32 a, X x) { memcpy((void *)P(a), &x, 16); }

void z_trap(u32 va, const char *why) __attribute__((noreturn, cold));
void z_call_ind(u32 target);            /* esp zeigt schon auf die Ruecksprungadresse */
#ifdef ZTEST
void z_imp_call(int idx);
extern u32 z_start; extern int z_budget; void z_stop(u32 va);   /* Abschnittstest */
#define IMP(idx, name) z_imp_call(idx)
#define RA(va) (M32(esp) = IMG + (va))
#else
#define IMP(idx, name) name()
#define RA(va) ((void)0)
#endif

static inline u32 cvtt_f(float f) { return (f >= -2147483648.0f && f < 2147483648.0f) ? (u32)(s32)f : 0x80000000u; }
static inline u32 cvtt_d(double f) { return (f > -2147483649.0 && f < 2147483648.0) ? (u32)(s32)f : 0x80000000u; }
static inline void z_paddb(X *a, const X *b) { u8 *p = (u8 *)a; const u8 *q = (const u8 *)b; for (int k = 0; k < 16; k++) p[k] += q[k]; }
#define PAR(r) (!__builtin_parity((u8)(r)))
static inline void z_idiv(u32 *a, u32 *d, u32 b, u32 va) {
    if (!b) z_trap(va, "Division durch 0");
    if ((u32)((s32)*a >> 31) == *d && !(b == 0xffffffffu && *a == 0x80000000u)) {
        s32 n = (s32)*a, m = (s32)b; *a = (u32)(n / m); *d = (u32)(n % m);
    } else {
        s64 n = (s64)(((u64)*d << 32) | *a), q;
        if (b == 0xffffffffu && n == INT64_MIN) z_trap(va, "Divisionsueberlauf");
        q = n / (s32)b;
        if (q != (s32)q) z_trap(va, "Divisionsueberlauf");
        *a = (u32)q; *d = (u32)(n % (s32)b);
    }
}
static inline void z_div(u32 *a, u32 *d, u32 b, u32 va) {
    if (*d >= b) z_trap(va, "Divisionsueberlauf");
    if (!*d) { u32 n = *a; *a = n / b; *d = n % b; }
    else { u64 n = ((u64)*d << 32) | *a; *a = (u32)(n / b); *d = (u32)(n % b); }
}
#endif
