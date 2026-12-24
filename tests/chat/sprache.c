/* Sprachweg ohne Spiel: Mikrofon (16 kHz) -> Pakete -> Tonausgabe (44100 Hz) mit schwankender Laufzeit und Verlust.
 * gcc -w -Isrc -Igen -o build/sprache tests/chat/sprache.c -lm && build/sprache */
#include "../../src/z_chat.c"
u8 z_dummy; CPU cpu; ZCfg zcfg = {.voice = 10, .sfx = 10}; int z_mp = 1, vn_mode, z_in_main; static u32 now;
u32 plat_real_ms(void) { return now; } void z_log(const char *f, ...) { (void)f; } int z_de(void) { return 1; } int plat_mic(int on) { return on; } const char *vn_peer(void) { return "B"; } int vn_is_host(void) { return 1; }
void zd_box(float a, float b, float c, float d, u32 e, float f) {} void zd_frame(float a, float b, float c, float d, u32 e, float f) {} void zd_button(float a, float b, float c, float d, int e, int f) {} void zd_panel(float a, float b, float c, float d) {}
float zd_width(const char *s, float z) { return 0; } float zd_text(float x, float y, float z, u32 c, const char *s) { return x; } void zd_right(float x, float y, float z, u32 c, const char *s) {} 
static struct { u32 t; int k, n; u8 d[600]; } net[4096]; static int na, nb, jit, loss;
void plat_side_send(int k, const void *b, int n) { if (rand() % 100 < loss) return; net[nb % 4096].t = now + 5 + (jit ? rand() % jit : 0); if (nb > na && net[nb % 4096].t < net[(nb - 1) % 4096].t) net[nb % 4096].t = net[(nb - 1) % 4096].t; net[nb % 4096].k = k; net[nb % 4096].n = n; memcpy(net[nb++ % 4096].d, b, n); }
int main(void) {
    for (int c = 0; c < 3; c++) {
        jit = c ? 60 : 0; loss = c == 2 ? 5 : 0; vw = vp = 0; na = nb = 0; z_mic_on = 1; u32 ph = 0; double micd = 0, outd = 0; int starts = 0, quiet = 0, tot = 0, zc = 0, last = 0, first = 0; now = 1000;
        for (; now < 31000; now++) {
            for (micd += 16; micd >= 256; micd -= 256) { s16 s[256]; for (int k = 0; k < 256; k++) s[k] = 8000 * sin(ph++ * 2 * M_PI * 400 / 16000); z_mic_in(s, 256); }
            for (; na < nb && net[na % 4096].t <= now; na++) z_side_rx(net[na % 4096].k, net[na % 4096].d, net[na % 4096].n);
            for (outd += 44.1; outd >= 1024; outd -= 1024) { s16 o[2048] = {0}; z_voice_mix(o, 1024); int e = 0; for (int k = 0; k < 1024; k++) { e |= abs(o[2 * k]) > 500; if ((o[2 * k] >= 0) != (last >= 0)) zc++; last = o[2 * k]; } if (e && !first) first = now; if (first) { tot++; quiet += !e; } }
        }
        (void)starts; printf("Schwankung %d ms, Verlust %d %%: Beginn nach %d ms, stumme Bloecke %d von %d, Tonhoehe %.0f Hz\n", jit, loss, first - 1000, quiet, tot, zc / 2.0 / (tot * 1024 / 44100.0));
    } return 0;
}
