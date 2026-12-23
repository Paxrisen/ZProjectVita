/* PNG-Dateien schnell auspacken (zlib + eigene Filter) statt mit dem uebersetzten Byte-fuer-Byte-Code des Spiels.
 * Haken 0x46f6d0(ecx = PNG, edx = Ergebnis {Format, Breite, Hoehe, Daten, Palette}, Stapel: Laenge) -> 0 = gut.
 * Nur 8 Bit RGB/RGBA ohne Zeilensprung; alles andere macht weiter das Original. Z_PNGTEST vergleicht beide. */
#include "z_port.h"
#include <stdlib.h>
int uncompress(unsigned char *d, unsigned long *dn, const unsigned char *s, unsigned long sn);
static u32 be(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static u8 *decode(const u8 *p, u32 n, u32 *pw, u32 *ph) {
    if (n < 45 || memcmp(p, "\x89PNG\r\n\x1a\n", 8) || memcmp(p + 12, "IHDR", 4) || p[24] != 8 || (p[25] != 6 && p[25] != 2) || p[26] || p[27] || p[28]) return 0;
    u32 w = be(p + 16), h = be(p + 20), b = p[25] == 6 ? 4 : 3, row = w * b, zn = 0; if (!w || !h || w > 4096 || h > 4096) return 0;
    u8 *z = malloc(n), *raw = malloc((row + 1) * h), *out = 0; if (!z || !raw) goto end;
    for (u32 q = 8; q + 12 <= n;) { u32 l = be(p + q); if (l > n - q - 12) goto end; if (!memcmp(p + q + 4, "IDAT", 4)) { memcpy(z + zn, p + q + 8, l); zn += l; } if (!memcmp(p + q + 4, "IEND", 4)) break; q += l + 12; }
    unsigned long rn = (row + 1) * h; if (uncompress(raw, &rn, z, zn) || rn != (row + 1) * h) goto end;
    for (u32 y = 0; y < h; y++) {
        u8 *c = raw + y * (row + 1) + 1, *u = y ? c - row - 1 : 0; int f = c[-1]; u32 x;
        if (f > 4) goto end;
        if (f == 1) for (x = b; x < row; x++) c[x] += c[x - b];
        else if (f == 2) { if (u) for (x = 0; x < row; x++) c[x] += u[x]; }
        else if (f == 3) for (x = 0; x < row; x++) c[x] += ((x >= b ? c[x - b] : 0) + (u ? u[x] : 0)) >> 1;
        else if (f == 4) for (x = 0; x < row; x++) { int A_ = x >= b ? c[x - b] : 0, B_ = u ? u[x] : 0, C_ = x >= b && u ? u[x - b] : 0, pa = abs(B_ - C_), pb = abs(A_ - C_), pc = abs(A_ + B_ - 2 * C_); c[x] += pa <= pb && pa <= pc ? A_ : pb <= pc ? B_ : C_; }
    }
    if ((out = z_malloc(w * h * 4))) {
        u8 *o = out; for (u32 y = 0; y < h; y++) { const u8 *c = raw + y * (row + 1) + 1;
            if (b == 4) for (u32 x = 0; x < w; x++, c += 4, o += 4) { u32 a = c[3]; o[0] = c[0] * a >> 8; o[1] = c[1] * a >> 8; o[2] = c[2] * a >> 8; o[3] = a; }      /* Farbe mal Deckung, wie das Spiel */
            else for (u32 x = 0; x < w; x++, c += 3, o += 4) { o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = 255; } }
    }
    *pw = w; *ph = h;
end: free(z); free(raw); return out;
}
void f_46f6d0(void) {
    u32 src = cpu.ecx, t = cpu.edx, n = M32(cpu.esp + 4), w, h; u8 *o = n ? decode(PTR(src), n, &w, &h) : 0;
#ifdef Z_PNGTEST
    o_46f6d0(); static int k; int same = o && !(cpu.eax & 0xff) && M32(t + 4) == w && M32(t + 8) == h && !memcmp(PTR(M32(t + 12)), o, w * h * 4);
    fprintf(stderr, "PNG %d %ux%u %s\n", ++k, M32(t + 4), M32(t + 8), !o ? "Original" : same ? "gleich" : "UNGLEICH"); return;
#endif
    if (!o) { o_46f6d0(); return; }
    M32(t) = 0x1908; M32(t + 4) = w; M32(t + 8) = h; M32(t + 12) = G(o); M32(t + 16) = 0; cpu.eax = 0; cpu.esp += 4;
}
