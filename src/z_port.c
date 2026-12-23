/* Eigene Zusaetze zum Spiel: Zoom im Level.
 * Das Spiel rechnet mit einer "Szenenbreite" = min(Fensterbreite, 1500) (double bei 0x475dd0, nur von 0x46bc20 benutzt).
 * Sichtbar sind Szenenbreite * 2/3 Grafikpunkte. 1440 -> 960 Punkte = pixelgenau auf der Vita. */
#include "z_host.h"
#define W16(a) (*(s16 *)P(IMG + (a)))
#define W32(a) (*(s32 *)P(IMG + (a)))
static const int step[] = {1440, 1152, 960, 720};       /* 1x  1,25x  1,5x  2x; weiter hinaus reicht die Karte nicht */
#define NS 4
int z_zoom_i = 0, z_want_zoom;
static int inlevel;
static void apply(int w, int gh, int mid) {
    int ow = W16(0x98c24), oh = W16(0x98c20);
    z_gh = gh; M64(IMG + 0x75dd0) = d2u(w); M64(IMG + 0x281318) = d2u(Z_VW); M64(IMG + 0x281310) = d2u(gh);
    CPU s = cpu; z_guest_call(IMG + 0x6bc20, 0, 0); z_guest_call(IMG + 0x6f970, 0, 0); z_guest_call(IMG + 0x65400, 0, 0); cpu = s;
    if (mid) {      /* Bildmitte behalten. Kartenlage 0x622cb8/ba, Kartengroesse in Kacheln 0x586aa6/a8 */
        int nw = W16(0x98c24), nh = W16(0x98c20), x = W16(0x222cb8) + (ow - nw) / 2, y = W16(0x222cba) + (oh - nh) / 2;
        int mx = W16(0x186aa6) * 16 - 23 - nw, my = W16(0x186aa8) * 16 - 56 - nh;
        x = x > mx ? mx : x; y = y > my ? my : y; W16(0x222cb8) = x < 7 ? 7 : x; W16(0x222cba) = y < 7 ? 7 : y;
    }
    z_log("Ausschnitt %d x %d -> %d x %d", ow, oh, W16(0x98c24), W16(0x98c20));
}
void z_zoom_step(int d) { int n = z_zoom_i + d; if (n < 0 || n >= NS || !inlevel) return; z_zoom_i = n; apply(step[n], 1160, 1); }
/* nach jedem Bild: Level laeuft, wenn das Spiel die Kachelkarte zeichnet */
void z_port_frame(void) {
    int now = zst.elx > 300;
    if (now != inlevel) { inlevel = now; if (now) apply(step[z_zoom_i], 1160, 0); else apply(1500, Z_VH, 0); }
    if (z_want_zoom) { z_zoom_step(z_want_zoom); z_want_zoom = 0; }
    memset(&zst, 0, sizeof zst);
}
