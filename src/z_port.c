/* Eigene Zusaetze zum Spiel: Zoom im Level, Umschalten der Oberflaeche, Einstellungen, Einheit bleibt ausgewaehlt.
 * Das Spiel rechnet mit einer "Szenenbreite" = min(Fensterbreite, 1500) (double bei 0x475dd0, nur von 0x46bc20 benutzt).
 * Sichtbar sind Szenenbreite * 2/3 Grafikpunkte. 1440 -> 960 Punkte = pixelgenau auf der Vita. */
#include "z_net.h"
#include <stdlib.h>
#define W16(a) (*(s16 *)P(IMG + (a)))
static const float step[] = {1, 1.25f, 1.5f, 2};
#define NS 4
int z_zoom_i = 0, z_want_zoom, z_want_ui, z_want_menu, z_in_main, z_paused;
static int inlevel, loaded, mainseen;
/* ---- Einstellungen: z-vita.cfg, eine Zeile je Wert */
ZCfg zcfg;
static const u8 defkey[8] = {AC_LEFT, AC_RIGHT, AC_ZOOMOUT, AC_ZOOMIN, AC_LEFT, AC_RIGHT, AC_UI, AC_PAUSE};
void z_cfg_default(int keys, int rest) {
    if (keys) for (int k = 0; k < 8; k++) zcfg.key[k] = defkey[k];
    if (rest) { zcfg.keep = zcfg.skipintro = zcfg.rstick = zcfg.dpad = zcfg.swap = zcfg.lang = 0; zcfg.cspeed = 100; zcfg.mus = zcfg.sfx = zcfg.voice = 10; }
}
static const struct { const char *n; int *v, lo, hi; } opt[] = {
    {"zoom", &z_zoom_i, 0, NS - 1}, {"original", &z_ui_on, 0, 1}, {"keep", &zcfg.keep, 0, 1}, {"skipintro", &zcfg.skipintro, 0, 1}, {"cspeed", &zcfg.cspeed, 40, 200},
    {"rstick", &zcfg.rstick, 0, 2}, {"dpad", &zcfg.dpad, 0, 2}, {"swap", &zcfg.swap, 0, 1}, {"music", &zcfg.mus, 0, 10}, {"sound", &zcfg.sfx, 0, 10}, {"voice", &zcfg.voice, 0, 10}, {"lang", &zcfg.lang, 0, 2},
    {"cross", &zcfg.key[0], 0, NAC - 1}, {"circle", &zcfg.key[1], 0, NAC - 1}, {"square", &zcfg.key[2], 0, NAC - 1}, {"triangle", &zcfg.key[3], 0, NAC - 1},
    {"l", &zcfg.key[4], 0, NAC - 1}, {"r", &zcfg.key[5], 0, NAC - 1}, {"select", &zcfg.key[6], 0, NAC - 1}, {"start", &zcfg.key[7], 0, NAC - 1}};
#define NOPT (int)(sizeof opt / sizeof *opt)
static void cfg(int save) {
    char p[300]; snprintf(p, sizeof p, "%sz-vita.cfg", z_base); FILE *f = fopen(p, save ? "w" : "r"); if (!f) return;
    if (save) for (int k = 0; k < NOPT; k++) fprintf(f, "%s=%d\n", opt[k].n, *opt[k].v);
    else { char l[80], n[32]; int v; while (fgets(l, sizeof l, f)) if (sscanf(l, "%31[^=]=%d", n, &v) == 2) for (int k = 0; k < NOPT; k++) if (!strcmp(n, opt[k].n) && v >= opt[k].lo && v <= opt[k].hi) *opt[k].v = v; }
    fclose(f);
}
void z_cfg_save(void) { cfg(1); }
void z_port_init(void) { if (loaded) return; loaded = 1; z_cfg_default(1, 1); cfg(0); }
static void apply(int mid) {
    int ow = W16(0x98c24), oh = W16(0x98c20), ui = z_ui_ready(); double w = 1500;
    if (inlevel) {      /* Punkte sollen quadratisch sein: Hoehe/Breite des Ausschnitts wie die Flaeche auf dem Bildschirm */
        z_tw = ui ? 851 : 960; z_th = ui ? 508 : 544; w = ceil(z_tw * 1.5 / step[z_zoom_i]) + .01; z_gh = (int)lround(1920.0 * z_th / z_tw * (2 / 3.0) / .625);
    } else { z_tw = 960; z_th = 544; z_gh = Z_VH; }
    M64(IMG + 0x75dd0) = d2u(w); M64(IMG + 0x281318) = d2u(Z_VW); M64(IMG + 0x281310) = d2u(z_gh);
    CPU s = cpu; z_guest_call(IMG + 0x6bc20, 0, 0); z_guest_call(IMG + 0x6f970, 0, 0); z_guest_call(IMG + 0x65400, 0, 0); cpu = s;
    if (mid) {      /* Bildmitte behalten. Kartenlage 0x622cb8/ba, Kartengroesse in Kacheln 0x586aa6/a8 */
        int nw = W16(0x98c24), nh = W16(0x98c20), x = W16(0x222cb8) + (ow - nw) / 2, y = W16(0x222cba) + (oh - nh) / 2;
        int mx = W16(0x186aa6) * 16 - 23 - nw, my = W16(0x186aa8) * 16 - 56 - nh;
        x = x > mx ? mx : x; y = y > my ? my : y; W16(0x222cb8) = x < 7 ? 7 : x; W16(0x222cba) = y < 7 ? 7 : y;
    }
    z_log("Ausschnitt %d x %d -> %d x %d", ow, oh, W16(0x98c24), W16(0x98c20));
}
void z_zoom_step(int d) {
    int n = d == 9 ? (z_zoom_i + 1) % NS : z_zoom_i + d; if (n < 0 || n >= NS || !inlevel || n == z_zoom_i) return;
    z_zoom_i = n; apply(1); cfg(1);
}
/* nach jedem Bild: Level laeuft, wenn das Spiel die Kachelkarte zeichnet */
void z_port_frame(void) {
    int now = zst.elx > 300, was = inlevel, r0 = z_ui_ready(), z0 = z_zoom_i; inlevel = now; z_in_main = mainseen; mainseen = 0;
    if (z_want_menu) { z_want_menu = 0; z_menu_run(now); }
    if (z_want_ui) { z_want_ui = 0; if (now) { z_ui_on ^= 1; cfg(1); z_log("Oberflaeche: %s", z_ui_on ? "Original" : "Modern"); } }
    z_ui_frame(now); if (!M8(IMG + 0x222dc4)) z_medal_frame(now); z_mp_frame(now);
    if (now != was) apply(0); else if (now && (z_ui_ready() != r0 || z_zoom_i != z0)) apply(1);
    if (z_want_zoom) { z_zoom_step(z_want_zoom); z_want_zoom = 0; }
    memset(&zst, 0, sizeof zst);
}
/* ---- Haken ins Spiel */
/* Hauptmenue zeichnen: sechs Zeilen (Beginn 144, Abstand 82, Hoehe 56 bei Bildhoehe 768) ruecken zusammen, damit unten Platz fuer "Vita-Menue" ist */
void f_427310(void) {
    static const u32 a[3] = {0x75e94, 0x75e60, 0x75e34}; static const float v[3] = {134, 71, 52}; u32 o[3];
    mainseen = M8(IMG + 0xa767e) != 2; for (int k = 0; k < 3; k++) { o[k] = M32(IMG + a[k]); M32(IMG + a[k]) = f2u(v[k]); }
    o_427310(); for (int k = 0; k < 3; k++) M32(IMG + a[k]) = o[k];
}
/* Befehl erteilt (bewegen, angreifen, einsteigen ...): fuenf Spielfunktionen, die danach immer die Einheit abwaehlen
 * (Kopien von 0x4396a0). Auf Wunsch stellen wir die Auswahl gleich wieder her. */
static int order;
static void ordered(void (*fn)(void)) {
    int id = W16(0x222d1a), a = W16(0x233914), c = M8(IMG + 0x222dd4); u32 u = IMG + 0x1e3008 + id * 0xC0, sq = IMG + 0x20ec09 + 72 * M8(u + 0x5f), bit = M8(sq) & 2;
    order++; fn(); order--; if (order || !id || W16(0x222d1a)) return;
    if (!M8(IMG + 0x222dc4)) z_medal_order();
    if ((zcfg.keep || z_keep_held) && (M8(u + 0x31) & 4)) { W16(0x222d1a) = id; W16(0x233914) = a; M8(IMG + 0x222dd4) = c; if ((s8)M8(u + 0x5e) <= 0) M8(sq) |= bit; }
}
void f_4416b0(void) { ordered(o_4416b0); }
void f_441940(void) { ordered(o_441940); }
void f_441bf0(void) { ordered(o_441bf0); }
void f_441d80(void) { ordered(o_441d80); }
void f_441f50(void) { ordered(o_441f50); }
/* Abwaehlen: kurzer Klick mit der rechten Maustaste waehlt immer ab (im Original geht das nicht, ein Geschuetz bleibt gewaehlt, bis man
 * etwas anderes anklickt). Ein gewaehltes Geschuetz laesst sich auch durch erneutes Anklicken abwaehlen: Rueckgabe 1 = Klick verbraucht. */
static void deselect(void) { CPU s = cpu; z_guest_call(IMG + 0x396a0, 0, 0); cpu = s; }
int z_desel_click(int down, int btn, int x, int y) {
    static int rx, ry, eat; static u32 rt; int id = W16(0x222d1a);
    if (!down) { if (btn == 1 && eat) { eat = 0; return 1; } if (btn == 3 && inlevel && id && abs(x - rx) < 24 && abs(y - ry) < 24 && plat_real_ms() - rt < 500) deselect(); return 0; }
    if (btn == 3) { rx = x; ry = y; rt = plat_real_ms(); return 0; }
    u32 u = IMG + 0x1e3008 + id * 0xC0; eat = 0; if (btn != 1 || !inlevel || !id || M8(u + 0x7c) != 2) return 0;
    int wx = W16(0x222cb8) + x * W16(0x98c24) / Z_VW, wy = W16(0x222cba) + y * W16(0x98c20) / z_gh, dx = wx - (s16)M16(u + 0x2c) - 16, dy = wy - (s16)M16(u + 0x2e) - 16;
    if (abs(dx) > 18 || abs(dy) > 18) return 0; deselect(); return eat = 1;
}
/* Levelende. [0x622ddc] = Verlierer + 1, [0x622dc2] = Spieler, [0x622c7a] = Level (wird bei Sieg erhoeht) */
void f_437170(void) {
    int flag = M8(IMG + 0x18592a), lost = (s8)M8(IMG + 0x222ddc) == (s8)M8(IMG + 0x222dc2) + 1, lv = W16(0x222c7a);
    o_437170(); if (flag && !M8(IMG + 0x222dc4)) z_medal_end(!lost, lv);
}
