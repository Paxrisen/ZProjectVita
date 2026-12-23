/* Eigene Zusaetze zum Spiel: Zoom im Level, Umschalten der Oberflaeche, Einstellungen.
 * Das Spiel rechnet mit einer "Szenenbreite" = min(Fensterbreite, 1500) (double bei 0x475dd0, nur von 0x46bc20 benutzt).
 * Sichtbar sind Szenenbreite * 2/3 Grafikpunkte. 1440 -> 960 Punkte = pixelgenau auf der Vita. */
#include "z_host.h"
#define W16(a) (*(s16 *)P(IMG + (a)))
static const float step[] = {1, 1.25f, 1.5f, 2};
#define NS 4
int z_zoom_i = 0, z_want_zoom, z_want_ui;
static int inlevel, loaded;
static void cfg(int save) {
    char p[300]; snprintf(p, sizeof p, "%sz-vita.cfg", z_base); FILE *f = fopen(p, save ? "w" : "r"); if (!f) return;
    if (save) fprintf(f, "zoom=%d\noriginal=%d\n", z_zoom_i, z_ui_on);
    else { char l[80]; int v; while (fgets(l, sizeof l, f)) { if (sscanf(l, "zoom=%d", &v) == 1 && v >= 0 && v < NS) z_zoom_i = v; if (sscanf(l, "original=%d", &v) == 1) z_ui_on = v != 0; } }
    fclose(f);
}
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
    if (!loaded) { loaded = 1; cfg(0); }
    int now = zst.elx > 300, was = inlevel, r0 = z_ui_ready(); inlevel = now;
    if (z_want_ui) { z_want_ui = 0; if (now) { z_ui_on ^= 1; cfg(1); z_log("Oberflaeche: %s", z_ui_on ? "Original" : "Modern"); } }
    z_ui_frame(now);
    if (now != was) apply(0); else if (now && z_ui_ready() != r0) apply(1);
    if (z_want_zoom) { z_zoom_step(z_want_zoom); z_want_zoom = 0; }
    memset(&zst, 0, sizeof zst);
}
