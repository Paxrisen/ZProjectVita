/* Vita-Menue (DE/EN), Medaillen, Update-Verlauf, Versionshinweis im Hauptmenue. Alles wird ueber das Bild des Spiels gezeichnet. */
#include "z_net.h"
#include "z_chat.h"
#include "z_draw.h"
#include "z_font.h"
#ifndef Z_VERSION
#define Z_VERSION "1.0"
#endif
int z_de(void) { static int l = -1; if (l < 0) l = plat_lcid() == 0x407; return zcfg.lang ? zcfg.lang == 1 : l; }
/* ---- Zeichnen: Punkte 960x544 */
static int fimg = -1, iimg = -1; static u32 colr = 0xffffff; static float cola = 1;
void font(void) {
    if (fimg >= 0) return; static u32 px[256 * 304]; int n = 0;
    for (int k = 0; k < (int)sizeof fontrle; k++) for (int j = 0; j <= fontrle[k] >> 4 && n < 256 * 304; j++) px[n++] = (u32)((fontrle[k] & 15) * 17) * 0x1010101u;
    fimg = z_ui_image(-1, px, 256, 256); iimg = z_ui_image(-1, px + 256 * FY, 256, 48);
}
static void color(u32 c, float a) { colr = c; cola = a; z_ui_color((c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f, a); }
void box(float x, float y, float w, float h, u32 c, float a) { color(c, a); z_ui_draw(iimg, 104, 4, 6, 6, x, y, w, h); }
void frame(float x, float y, float w, float h, u32 c, float a) { box(x, y, w, 2, c, a); box(x, y + h - 2, w, 2, c, a); box(x, y + 2, 2, h - 4, c, a); box(x + w - 2, y + 2, 2, h - 4, c, a); }
static void medal(float x, float y, float s, u32 c, u32 c2, float a) { color(c, a); z_ui_draw(iimg, 1, 0, 46, 46, x, y, s, s); color(c2, a); z_ui_draw(iimg, 49, 0, 46, 46, x, y, s, s); }
/* ---- Grafik und Schriften des Spiels (aus den Dateien des Nutzers, schon geladen): Texturnummern in [0x6815d0], Groesse in [0x6816e4] */
#define D32(a) (*(u32 *)P(IMG + (a) - 0x400000))
enum { G_BTN = 0x4a5f6c, G_LEFT = 0x4a60e4, G_RIGHT = 0x4a60dc, G_WIDE = 0x4a60e0, G_INFO = 0x4a5f68 };
static u32 gtex(u32 g, int *w, int *h) { u32 k = D32(g); if (k > 200) return 0; *w = D32(0x6816e4 + 20 * k); *h = D32(0x6816e8 + 20 * k); return D32(0x6815d0 + 4 * k); }
static void pic(u32 g, float sx, float sy, float sw, float sh, float x, float y, float w, float h) { int tw = 0, th = 0; u32 id = gtex(g, &tw, &th); if (id) z_ui_tex(id, tw, th, sx, sy, sw, sh, x, y, w, h); }
static int haveg(void) { int w, h; return gtex(G_INFO, &w, &h) && gtex(G_WIDE, &w, &h) && D32(0x6815cc) && D32(0x6816d8) && D32(0x6816d0); }
/* Knopf wie im Hauptmenue: 9 Teile, c 0 grau 1 rot 2 gruen */
void button(float x, float y, float w, float h, int c, int down) {
    static const float q[4] = {0, 32 / 3.f, 64 / 3.f, 32}; float e = 11, X[4] = {x, x + e, x + w - e, x + w}, Y[4] = {y, y + e, y + h - e, y + h}; color(0xffffff, 1);
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) pic(G_BTN, 32 * c + q[i], 32 * down + q[j], q[i + 1] - q[i], q[j + 1] - q[j], X[i], Y[j], X[i + 1] - X[i], Y[j + 1] - Y[j]);
}
void panel(float x, float y, float w, float h) {
    if (!haveg()) { box(x, y, w, h, 0x3a3634, .97f); frame(x, y, w, h, OR, 1); return; }
    color(0xffffff, 1); pic(G_WIDE, 0, 0, 676, 30, x, y, w, 20); pic(G_WIDE, 0, 32, 676, 40, x, y + 20, w, h - 20); frame(x, y, w, h, 0x15110f, 1);
}
static int next(const char **s) { const u8 *p = (const u8 *)*s; int c = *p++; if (c >= 0xe0) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; } else if (c >= 0xc0) c = (c & 31) << 6 | (*p++ & 63); *s = (const char *)p; return c; }
static int gi(int c) { if (c >= 32 && c < 127) return c - 32; for (int k = 95; k < (int)(sizeof glyph / sizeof *glyph); k++) if (glyph[k].c == c) return k; return '?' - 32; }
/* Schrift des Spiels: Schablone wie im Hauptmenue ab z = 0.84, darunter die glatte kleine. z wie bei der eigenen Schrift (1 = 27 Punkte Zeilenhoehe) */
typedef struct { u32 f; float s, y0; } GF;
static int gglyph(u32 f, int c) { u32 k = M32(f + 0x28), n = M32(f + 0x24), st = M8(f + 0x30); if (c > 255) return -1; for (u32 j = 0; j < n; j++) if (M8(k + j * st) == c) return j; return -1; }
static GF gfont(float z) {
    GF g = {0, 0, 0}; if (!haveg()) return g; g.f = D32(z >= .84f ? 0x6815cc : 0x6816d0); int h = gglyph(g.f, 'H'); if (h < 0) { g.f = 0; return g; }
    float hh = M32(M32(g.f + 0x14) + 16 * h + 12), yo = (s32)M32(M32(g.f + 0x18) + 4 * h); if (hh < 4) { g.f = 0; return g; }
    g.s = 16.5f * z / hh; g.y0 = 5.5f * z - yo * g.s; return g;
}
static float line(int paint, float x, float y, float z, const char *s) {
    GF f = gfont(z); float x0 = x; int tw = 0, th = 0; u32 id = 0; if (f.f) { u32 k = M32(f.f + 8); if (k <= 200) { tw = D32(0x6816e4 + 20 * k); th = D32(0x6816e8 + 20 * k); id = D32(0x6815d0 + 4 * k); } }
    while (*s) {
        int c = next(&s), g = -1; if (c == 0x2013) c = '-'; else if (c == 0x201e || c == 0x201c) c = '"'; if (id && c != ' ') g = gglyph(f.f, c); if (id && c == ' ') { x += 6.5f * z; continue; }
        if (g >= 0) {
            u32 r = M32(f.f + 0x14) + 16 * g, m = M32(f.f + 4) + 4 * g; float gw = (s32)M32(r + 8), gh = (s32)M32(r + 12);
            if (paint) z_ui_tex(id, tw, th, (s32)M32(r), (s32)M32(r + 4), gw, gh, x + (s16)M16(m) * f.s, y + f.y0 + (s32)M32(M32(f.f + 0x18) + 4 * g) * f.s, gw * f.s, gh * f.s);
            x += M16(m + 2) * f.s;
        } else { g = gi(c); if (paint) z_ui_draw(fimg, glyph[g].x, glyph[g].y, glyph[g].w, FH, x - z, y, glyph[g].w * z, FH * z); x += glyph[g].a * z; }
    }
    return x - x0;
}
float width(const char *s, float z) { return line(0, 0, 0, z, s); }
float text(float x, float y, float z, u32 c, const char *s) { color(c, 1); return x + line(1, x, y, z, s); }
void right(float x, float y, float z, u32 c, const char *s) { text(x - width(s, z), y, z, c, s); }
/* Text umbrechen, gibt die neue y-Lage zurueck */
static float wrap(float x, float y, float w, float z, u32 c, const char *s) {
    char l[200]; int n = 0; const char *p = s;
    while (*p) {
        while (*p == ' ') p++; int e = 0, last = 0; n = 0;
        while (p[e] && p[e] != '\n' && e < 190) { if (p[e] == ' ') last = e; memcpy(l, p, e + 1); l[e + 1] = 0; if ((p[e + 1] & 0xc0) != 0x80 && width(l, z) > w && last) break; e++; }
        n = p[e] && p[e] != '\n' ? last : e; memcpy(l, p, n); l[n] = 0; text(x, y, z, c, l); y += FH * z; p += n; if (*p == '\n') p++;
    }
    return y;
}
/* ---- Medaillen. Datei medals.txt wie bei den anderen Vita-Umsetzungen: eine Kennung je Zeile, "resets N"; dazu Zaehler */
enum { BRO, SIL, GOL, DIA };
static const struct { const char *id; int t; const char *nd, *ne, *dd, *de; } md[] = {
    {"first_level", BRO, "Dienstantritt", "Reporting for Duty", "Starte dein erstes Level.", "Start your first level."},
    {"first_order", BRO, "Erster Befehl", "First Order", "Gib einer Einheit einen Befehl.", "Give an order to a unit."},
    {"win1", BRO, "Erster Sieg", "First Victory", "Gewinne ein Level.", "Win a level."},
    {"lose1", BRO, "Lehrgeld", "Hard Lesson", "Verliere ein Level.", "Lose a level."},
    {"veh3", BRO, "Fuhrpark", "Motor Pool", "Besitze 3 Fahrzeuge gleichzeitig.", "Own 3 vehicles at once."},
    {"gun3", BRO, "Feuerkraft", "Firepower", "Besitze 3 Geschütze gleichzeitig.", "Own 3 guns at once."},
    {"build4", BRO, "Grundbesitz", "Landowner", "Besitze 4 Gebäude gleichzeitig.", "Own 4 buildings at once."},
    {"orders100", BRO, "Befehlshaber", "Commander", "Gib insgesamt 100 Befehle.", "Give 100 orders in total."},
    {"level4", SIL, "Erster Planet", "First Planet", "Gewinne Level 4.", "Win level 4."},
    {"level8", SIL, "Zweiter Planet", "Second Planet", "Gewinne Level 8.", "Win level 8."},
    {"level12", SIL, "Dritter Planet", "Third Planet", "Gewinne Level 12.", "Win level 12."},
    {"army20", SIL, "Kleine Armee", "Small Army", "Befehlige 20 Einheiten gleichzeitig.", "Command 20 units at once."},
    {"veh6", SIL, "Panzerkolonne", "Armoured Column", "Besitze 6 Fahrzeuge gleichzeitig.", "Own 6 vehicles at once."},
    {"fast10", SIL, "Zügig", "Swift", "Gewinne ein Level in unter 10 Minuten.", "Win a level in under 10 minutes."},
    {"narrow", SIL, "Knappe Sache", "Close Call", "Gewinne mit höchstens 5 Einheiten.", "Win with 5 units or fewer."},
    {"orders1000", SIL, "Stratege", "Strategist", "Gib insgesamt 1000 Befehle.", "Give 1000 orders in total."},
    {"level16", GOL, "Vierter Planet", "Fourth Planet", "Gewinne Level 16.", "Win level 16."},
    {"level20", GOL, "Feldzug beendet", "Campaign Complete", "Gewinne Level 20.", "Win level 20."},
    {"fast5", GOL, "Blitzsieg", "Lightning Victory", "Gewinne ein Level in unter 5 Minuten.", "Win a level in under 5 minutes."},
    {"army40", GOL, "Große Armee", "Grand Army", "Befehlige 40 Einheiten gleichzeitig.", "Command 40 units at once."},
    {"lead20", GOL, "Übermacht", "Superiority", "Habe 20 Einheiten mehr als der Gegner.", "Have 20 units more than the enemy."},
    {"streak5", GOL, "Siegesserie", "Winning Streak", "Gewinne 5 Level ohne Niederlage dazwischen.", "Win 5 levels without a defeat in between."},
    {"wins25", GOL, "Veteran", "Veteran", "Gewinne insgesamt 25 Level.", "Win 25 levels in total."},
    {"orders5000", GOL, "General", "General", "Gib insgesamt 5000 Befehle.", "Give 5000 orders in total."},
    {"all", DIA, "Oberster Kommandant", "Supreme Commander", "Erhalte alle anderen Medaillen.", "Earn all other medals."}};
#define NM (int)(sizeof md / sizeof *md)
static const u32 tc[4] = {0xb8733a, 0xb9c0c8, 0xe8b830, 0x7fe0f0}, tc2[4] = {0x7a4520, 0x6d757e, 0x9a6f08, 0x2b8fa6};
static u8 have[NM]; static int mloaded, resets, orders, wins, streak, dirty; static int toastq[NM], ntoast; static u32 toast0;
static void msave(void) {
    char p[300]; snprintf(p, sizeof p, "%smedals.txt", z_base); FILE *f = fopen(p, "w"); if (!f) return;
    for (int k = 0; k < NM; k++) if (have[k]) fprintf(f, "%s\n", md[k].id);
    fprintf(f, "resets %d\norders %d\nwins %d\nstreak %d\n", resets, orders, wins, streak); fclose(f); dirty = 0;
}
static void mload(void) {
    if (mloaded) return; mloaded = 1; char p[300], l[64], id[32]; snprintf(p, sizeof p, "%smedals.txt", z_base); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) { int v = 0, n = sscanf(l, "%31s %d", id, &v); if (n < 1) continue;
        if (n == 2) { if (!strcmp(id, "resets")) resets = v; else if (!strcmp(id, "orders")) orders = v; else if (!strcmp(id, "wins")) wins = v; else if (!strcmp(id, "streak")) streak = v; }
        else for (int k = 0; k < NM; k++) if (!strcmp(id, md[k].id)) have[k] = 1; }
    fclose(f);
}
static int mcount(void) { int n = 0; for (int k = 0; k < NM; k++) n += have[k]; return n; }
static void award(const char *id) {
    mload(); int k = 0; while (k < NM && strcmp(id, md[k].id)) k++; if (k == NM || have[k]) return;
    have[k] = 1; if (ntoast < NM) { if (!ntoast) toast0 = plat_real_ms(); toastq[ntoast++] = k; } z_log("Medaille: %s", id); msave();
    if (mcount() == NM - 1 && !have[NM - 1]) award("all");
}
void z_medal_order(void) { mload(); orders++; dirty = 1; award("first_order"); if (orders >= 100) award("orders100"); if (orders >= 1000) award("orders1000"); if (orders >= 5000) award("orders5000"); }
#define B8(a) (*(s8 *)P(IMG + (a) - 0x400000))
static int units(int p) { CPU s = cpu; cpu.ecx = p; z_guest_call(IMG + 0x10510, 0, 0); int n = (s16)cpu.eax + B8(0x622ddd + p); cpu = s; return n; }
/* einmal pro Sekunde den Stand im Level ansehen */
void z_medal_frame(int lev) {
    static int n; if (!lev) { n = 0; if (dirty) msave(); return; } if (++n % 17 || n < 34) return;
    int p = B8(0x622dc2) & 3, u = units(p), e = 0; for (int k = 0; k < 4; k++) if (k != p) { int v = units(k); if (v > e) e = v; }
    award("first_level"); if (B8(0x622de1 + p) >= 3) award("veh3"); if (B8(0x622de1 + p) >= 6) award("veh6"); if (B8(0x622de5 + p) >= 3) award("gun3"); if (B8(0x622ded + p) >= 4) award("build4");
    if (u >= 20) award("army20"); if (u >= 40) award("army40"); if (e > 0 && u >= e + 20) award("lead20");
    if (dirty && n % 510 == 0) msave();
}
void z_medal_end(int won, int lv) {
    if (lv < 1 || lv > 20) return; mload(); int p = B8(0x622dc2) & 3, t = B8(0x622d9d) * 3600 + B8(0x622d9e) * 60 + B8(0x622d9f), u = units(p);
    z_log("Level %d %s nach %d s, %d Einheiten", lv, won ? "gewonnen" : "verloren", t, u);
    if (!won) { streak = 0; dirty = 1; award("lose1"); msave(); return; }
    wins++; streak++; dirty = 1; award("win1"); if (lv % 4 == 0) { char b[16]; snprintf(b, sizeof b, "level%d", lv); award(b); }
    if (t > 0 && t < 600) award("fast10"); if (t > 0 && t < 300) award("fast5"); if (u <= 5) award("narrow"); if (streak >= 5) award("streak5"); if (wins >= 25) award("wins25"); msave();
}
/* Knopf "Vita-Menue" als siebte Zeile im Hauptmenue (gleiche Masse wie f_427310) */
#define MZ 1.4f       /* Schriftgroesse der Hauptmenue-Zeilen */
#define MBX 316
#define MBW 328
#define MBY 397
#define MBH 37
int z_main_click(int x, int y) { x /= 2; y /= 2; if (!z_in_main || x < MBX || x >= MBX + MBW || y < MBY || y >= MBY + MBH) return 0; z_want_menu = 1; return 1; }
/* ---- Einblendungen ueber dem laufenden Spiel */
void z_overlay(void) {
    int wait = z_mp_wait() ? 1 : z_mp_lost() ? 2 : 0; int ch = z_chat_active(); if (!ntoast && !z_in_main && !wait && !ch) return;
    z_ovl_begin(); font(); if (ch) z_chat_draw();
    if (wait) { const char *t = wait == 2 ? T("Die Verbindung zum Mitspieler ist beendet.", "The connection to the other player has ended.") : T("Warte auf den Mitspieler ...", "Waiting for the other player ..."); float w = width(t, 1) + 40; box(480 - w / 2, 250, w, 44, DK, .92f); frame(480 - w / 2, 250, w, 44, OR, 1); text(500 - w / 2, 259, 1, YE, t); }
    if (z_in_main) {
        char b[80]; snprintf(b, sizeof b, "Z-Vita %s · Paxrisen", Z_VERSION);
        { const char *v = T("Vita-Menü", "Vita Menu"); button(MBX, MBY, MBW, MBH, 0, 0); text(MBX + (MBW - width(v, MZ)) / 2, MBY + (MBH - 27 * MZ) / 2, MZ, WH, v); }
        box(8, 514, width(b, .7f) + 12, 24, 0, .55f); text(14, 517, .7f, WH, b);
    }
    if (ntoast) {
        float s = (plat_real_ms() - toast0) / 1000.f; int k = toastq[0], t = md[k].t;
        if (s > 4.5f) { memmove(toastq, toastq + 1, --ntoast * sizeof *toastq); toast0 = plat_real_ms(); }
        else { float y = s < .3f ? -70 + 280 * s : s > 4.2f ? 14 - 280 * (s - 4.2f) : 14, w = 420, x = 200; box(x, y, w, 62, DK, .92f); frame(x, y, w, 62, tc[t], 1); medal(x + 10, y + 8, 46, tc[t], tc2[t], 1);
            text(x + 68, y + 7, .72f, tc[t], T("Medaille erhalten", "Medal unlocked")); text(x + 68, y + 29, 1, WH, T(md[k].nd, md[k].ne)); }
    }
    z_ovl_end();
}
/* Knopf in der Original-Leiste */
void z_vita_button(float x, float y, float w, float h) { font(); z_ui_blend(1); box(x, y, w, h, 0x2c6e34, 1); frame(x, y, w, h, 0x0c1c0e, 1); box(x + 2, y + 2, w - 4, 1, 0x7cc884, 1); text(x + (w - width("Vita", .74f)) / 2, y + (h - FH * .74f) / 2, .74f, WH, "Vita"); color(0xffffff, 1); z_ui_blend(0); }
/* ---- Menue */
static const char *kn[8] = {"×", "○", "□", "△", "L", "R", "SELECT", "START"};
static const char *acn(int a) {
    static const char *d[NAC] = {"– nichts –", "Linke Maustaste", "Rechte Maustaste", "Zoom hinein", "Zoom hinaus", "Zoom wechseln", "Oberfläche Original/Modern", "Pausemenü (Esc)", "Vita-Menü", "Zeiger langsam (halten)", "Auswahl behalten (halten)", "Nächster Roboter", "Nächstes Fahrzeug", "Nächstes Geschütz", "Nächstes Gebäude", "Zum Alarm springen", "Chat schreiben", "Mikrofon an/aus", "Sprechen (halten)"},
        *e[NAC] = {"– none –", "Left mouse button", "Right mouse button", "Zoom in", "Zoom out", "Cycle zoom", "Interface original/modern", "Pause menu (Esc)", "Vita menu", "Slow pointer (hold)", "Keep selection (hold)", "Next robot", "Next vehicle", "Next gun", "Next building", "Jump to alert", "Write chat message", "Microphone on/off", "Push to talk (hold)"};
    return z_de() ? d[a] : e[a];
}
enum { P_MAIN, P_SET, P_KEYS, P_MED, P_HIST, P_ABOUT, P_NET, NPAGE };
static int page, sel[NPAGE], scroll, lev, armed;
typedef struct { const char *v, *d, *e; } Hist;
static const Hist hist[] = {
    {"1.0", "Erste Veröffentlichung\nZ läuft nativ auf der Vita, alle 20 Level und Videos\nOriginal-Oberfläche von 1996 und moderne Oberfläche, jederzeit umschaltbar\nMehrspieler für zwei Vitas: Ad-hoc, gleiches WLAN oder Internet mit Code\nTextchat mit eigener Tastatur und Sprachchat, ohne das Spiel anzuhalten\nVier Zoomstufen und flüssiger Zeiger\nVita-Menü auf Deutsch und Englisch, Tasten frei belegbar, Touch\nEinheiten und Geschütze mit der rechten Maustaste abwählbar\n25 Medaillen",
     "First release\nZ runs natively on the Vita, all 20 levels and videos\nOriginal 1996 interface and modern interface, switchable at any time\nMultiplayer for two Vitas: ad-hoc, same Wi-Fi or Internet with a code\nText chat with its own keyboard and voice chat, without pausing the game\nFour zoom steps and a smooth pointer\nVita menu in English and German, assignable buttons, touch\nUnits and guns can be deselected with the right mouse button\n25 medals"}};
#define NH (int)(sizeof hist / sizeof *hist)
#define NSET 13
static const char *onoff(int v) { return v ? T("An", "On") : T("Aus", "Off"); }
static void setrow(int k, const char **n, char *v) {
    static const char *z[4] = {"1×", "1,25×", "1,5×", "2×"};
    switch (k) {
    case 0: *n = T("Oberfläche", "Interface"); strcpy(v, z_ui_on ? "Original 1996" : "Modern"); break;
    case 1: *n = "Zoom"; strcpy(v, z[z_zoom_i]); break;
    case 2: *n = T("Einheit bleibt ausgewählt", "Unit stays selected"); strcpy(v, onoff(zcfg.keep)); break;
    case 3: *n = T("Zeigertempo", "Pointer speed"); sprintf(v, "%d %%", zcfg.cspeed); break;
    case 4: *n = T("Rechter Stick", "Right stick"); strcpy(v, zcfg.rstick == 0 ? T("Karte scrollen", "Scroll map") : zcfg.rstick == 1 ? T("Zeiger", "Pointer") : T("Aus", "Off")); break;
    case 5: *n = T("Steuerkreuz", "D-pad"); strcpy(v, zcfg.dpad == 0 ? T("Zeiger (langsam)", "Pointer (slow)") : zcfg.dpad == 1 ? T("Karte scrollen", "Scroll map") : T("Einheiten wählen", "Select units")); break;
    case 6: *n = T("Sticks tauschen", "Swap sticks"); strcpy(v, onoff(zcfg.swap)); break;
    case 7: *n = T("Musik", "Music"); sprintf(v, "%d %%", zcfg.mus * 10); break;
    case 8: *n = T("Effekte", "Effects"); sprintf(v, "%d %%", zcfg.sfx * 10); break;
    case 9: *n = T("Sprachchat", "Voice chat"); sprintf(v, "%d %%", zcfg.voice * 10); break;
    case 10: *n = T("Intro überspringen", "Skip intro"); strcpy(v, onoff(zcfg.skipintro)); break;
    case 11: *n = T("Menüsprache", "Menu language"); strcpy(v, zcfg.lang == 0 ? T("Automatisch", "Automatic") : zcfg.lang == 1 ? "Deutsch" : "English"); break;
    case 12: *n = T("Standardwerte", "Restore defaults"); strcpy(v, "×"); break;
    }
}
static const char *sethelp(int k) {
    switch (k) {
    case 0: return T("Leisten wie im Spiel von 1996 oder die heutige Anzeige.", "Panels as in the 1996 game or today's display.");
    case 2: return T("Aus: Befehl wählt ab. Rechte Maustaste wählt immer ab.", "Off: an order deselects. The right mouse button always deselects.");
    case 5: return zcfg.dpad == 2 ? T("Hoch: Roboter   Rechts: Fahrzeug   Runter: Geschütz   Links: Gebäude", "Up: robot   Right: vehicle   Down: gun   Left: building") : "";
    case 9: return T("Lautstärke des Mitspielers im Mehrspieler.", "Volume of the other player in multiplayer.");
    case 10: return T("Wirkt beim nächsten Start.", "Takes effect at the next start.");
    }
    return "";
}
static int cyc(int v, int d, int n) { return (v + d + n) % n; }
static int clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void change(int k, int d) {
    switch (k) {
    case 0: z_ui_on ^= 1; break; case 1: z_zoom_i = cyc(z_zoom_i, d, 4); break; case 2: zcfg.keep ^= 1; break; case 3: zcfg.cspeed = clamp(zcfg.cspeed + 10 * d, 40, 200); break;
    case 4: zcfg.rstick = cyc(zcfg.rstick, d, 3); break; case 5: zcfg.dpad = cyc(zcfg.dpad, d, 3); break; case 6: zcfg.swap ^= 1; break;
    case 7: zcfg.mus = clamp(zcfg.mus + d, 0, 10); break; case 8: zcfg.sfx = clamp(zcfg.sfx + d, 0, 10); break; case 9: zcfg.voice = clamp(zcfg.voice + d, 0, 10); break; case 10: zcfg.skipintro ^= 1; break; case 11: zcfg.lang = cyc(zcfg.lang, d, 3); break;
    }
}
/* ---- Mehrspieler */
enum { N_MODE, N_HOST, N_FIND, N_CODE, N_STOP, N_CHAT, N_MIC, N_J0 }; static int nerr;     /* N_J0.. = gefundene Hosts */
static int nlist(int *l) {
    int n = 0, s = vn_state(); if (z_mp) { l[0] = N_CHAT; l[1] = N_MIC; l[2] = N_STOP; return 3; } if (lev) return 0;
    if (s == VN_OFF) { l[n++] = N_MODE; l[n++] = N_HOST; l[n++] = N_FIND; return n; }
    if (s == VN_HOST && vn_mode == 2) l[n++] = N_CODE; if (s == VN_SEARCH) for (int k = 0; k < vn_hosts(); k++) l[n++] = N_J0 + k; l[n++] = N_STOP; return n;
}
static int nnet(void) { int l[12]; return nlist(l); }
static int rows(void) { return page == P_MAIN ? 7 : page == P_NET ? nnet() : page == P_SET ? NSET : page == P_KEYS ? 9 : page == P_MED ? NM : 0; }
#define X0 90
#define Y0 26
#define W0 780
#define H0 500
#define MX 250
#define MW 460
static float rowy, rowh; static int vis;      /* fuer Touch */
static void row(int i, float y, const char *n, const char *v, int s, int arrows) {
    (void)i; if (s) { if (haveg()) button(X0 + 20, y, W0 - 40, rowh - 3, 0, 1); else box(X0 + 16, y, W0 - 32, rowh - 3, 0x3a4048, 1); } u32 c = WH; float z = .98f, ty = y + (rowh - 3 - FH * z) / 2; text(X0 + 36, ty, z, c, n);
    if (v && *v) { char b[100]; snprintf(b, sizeof b, s && arrows ? "◀ %s ▶" : "%s", v); right(X0 + W0 - 36, ty, z, s ? YE : OR, b); }
}
static void draw(void) {
    int back = z_gl_replay(); z_ovl_begin(); font();
    box(0, 0, 960, 544, 0, back ? .55f : 1); int gr = haveg();
    if (gr) { color(0xffffff, 1); pic(G_WIDE, 0, 0, 676, 591, 100, 4, 760, 540); pic(G_LEFT, 0, 0, 118, 592, 6, 4, 94, 540); pic(G_RIGHT, 0, 0, 116, 592, 860, 4, 94, 540); if (page != P_MAIN) pic(G_INFO, 0, 0, 669, 362, X0 + 4, Y0 + 52, W0 - 8, H0 - 80); }
    else { box(X0, Y0, W0, H0, DK, .96f); frame(X0, Y0, W0, H0, 0x5a6068, 1); }
    static const char *td[NPAGE] = {"Z-Vita", "Einstellungen", "Tastenbelegung", "Medaillen", "Update-Verlauf", "Über Z-Vita", "Mehrspieler"}, *te[NPAGE] = {"Z-Vita", "Settings", "Buttons", "Medals", "Update history", "About Z-Vita", "Multiplayer"};
    { const char *tt = z_de() ? td[page] : te[page]; text(480 - width(tt, 1.4f) / 2, Y0 + 14, 1.4f, WH, tt); } char b[200]; const char *n = "", *help = "", *foot;
    if (page == P_MED) snprintf(b, sizeof b, "%d / %d", mcount(), NM); else snprintf(b, sizeof b, T("Version %s", "Version %s"), Z_VERSION);
    if (page == P_MED && resets) snprintf(b, sizeof b, "%d / %d   ●%d", mcount(), NM, resets);
    right(X0 + W0 - 26, Y0 + 18, .86f, YE, b);
    int s = sel[page]; rowy = Y0 + 66; foot = T("○ Zurück", "○ Back");
    if (page == P_MAIN) {
        rowh = 52; vis = 7; static const char *d[] = {"Weiterspielen", "Mehrspieler", "Medaillen", "Einstellungen", "Tastenbelegung", "Update-Verlauf", "Über Z-Vita"}, *e[] = {"Continue", "Multiplayer", "Medals", "Settings", "Buttons", "Update history", "About Z-Vita"};
        snprintf(b, sizeof b, "%d / %d", mcount(), NM); for (int k = 0; k < 7; k++) { char q[80]; snprintf(q, sizeof q, k == 2 ? "%s  %s" : "%s", z_de() ? d[k] : e[k], b); float y = rowy + k * rowh; button(MX, y, MW, 45, k == s ? 2 : 0, 0); text(480 - width(q, MZ) / 2, y + (45 - 27 * MZ) / 2, MZ, WH, q); }
        help = T("Dieses Menü öffnet sich jederzeit mit START + SELECT", "START + SELECT opens this menu at any time"); foot = T("○ Zurück", "○ Back");
    } else if (page == P_SET) {
        rowh = 29; vis = NSET; for (int k = 0; k < NSET; k++) { char v[60]; setrow(k, &n, v); row(k, rowy + k * rowh, n, v, k == s, k != 12); }
        help = armed && s == 12 ? T("Wirklich zurücksetzen? Noch einmal ×", "Really reset? Press × again") : sethelp(s); foot = T("◀ ▶ Ändern   ○ Zurück", "◀ ▶ Change   ○ Back");
    } else if (page == P_KEYS) {
        rowh = 40; vis = 9; for (int k = 0; k < 8; k++) row(k, rowy + k * rowh, kn[k], acn(zcfg.key[k]), k == s, 1);
        row(8, rowy + 8 * rowh, T("Standardbelegung", "Default layout"), "×", s == 8, 0);
        help = armed ? T("Wirklich zurücksetzen? Noch einmal ×", "Really reset? Press × again") : T("START + SELECT öffnet immer dieses Menü.", "START + SELECT always opens this menu."); foot = T("◀ ▶ Ändern   ○ Zurück", "◀ ▶ Change   ○ Back");
    } else if (page == P_MED) {
        rowh = 60; vis = 6; if (scroll > s) scroll = s; if (scroll < s - vis + 1) scroll = s - vis + 1;
        for (int k = scroll; k < scroll + vis && k < NM; k++) {
            float y = rowy + (k - scroll) * rowh; int t = md[k].t, h = have[k]; box(X0 + 16, y, W0 - 32, rowh - 4, k == s ? 0x5a5450 : 0x000000, k == s ? .8f : .35f); if (k == s) frame(X0 + 16, y, W0 - 32, rowh - 4, OR, 1);
            medal(X0 + 26, y + 6, 44, h ? tc[t] : 0x3c4148, h ? tc2[t] : 0x2a2e34, 1); text(X0 + 84, y + 5, .92f, h ? tc[t] : GR, T(md[k].nd, md[k].ne)); text(X0 + 84, y + 31, .8f, h ? WH : GR, T(md[k].dd, md[k].de));
            static const char *gd[] = {"Bronze", "Silber", "Gold", "Diamant"}, *ge[] = {"Bronze", "Silver", "Gold", "Diamond"}; right(X0 + W0 - 36, y + 16, .8f, h ? tc[t] : 0x8a8580, z_de() ? gd[t] : ge[t]);
        }
        box(X0 + W0 - 11, rowy + 356.f * scroll / NM, 5, 356.f * vis / NM, OR, 1);
        help = armed ? T("Alle Medaillen löschen? Noch einmal △", "Delete all medals? Press △ again") : mcount() == NM ? T("100 %! △ setzt die Medaillen zurück (+1 Zeichen)", "100%! △ resets the medals (+1 mark)") : "";
    } else if (page == P_NET) {
        int l[12], c = nlist(l), v = vn_state(); rowh = 44; vis = c; static const char *mn[] = {"Ad-hoc", "", "Internet"}; float y = rowy + (c ? c * rowh + 14 : 6);
        for (int k = 0; k < c; k++) { char q[60]; const char *t = "", *w = "×"; switch (l[k]) {
            case N_MODE: t = T("Verbindung", "Connection"); w = vn_mode == 1 ? T("Gleiches WLAN", "Same Wi-Fi") : mn[vn_mode]; break; case N_HOST: t = T("Spiel eröffnen", "Host a game"); break;
            case N_FIND: t = vn_mode == 2 ? T("Mit Code beitreten", "Join with a code") : T("Spiel suchen", "Find a game"); break; case N_CODE: t = T("Code des Mitspielers eingeben", "Enter the other player's code"); break;
            case N_CHAT: t = T("Nachricht schreiben", "Write a message"); break; case N_MIC: t = T("Mikrofon", "Microphone"); w = onoff(z_mic_on); break;
            case N_STOP: t = z_mp ? T("Mehrspielerpartie verlassen", "Leave the multiplayer game") : T("Abbrechen", "Cancel"); break; default: snprintf(q, sizeof q, T("Beitreten: %s", "Join: %s"), vn_host_name(l[k] - N_J0)); t = q; }
            row(k, rowy + k * rowh, t, w, k == s, l[k] == N_MODE); }
        if (lev || z_mp) { y = wrap(X0 + 26, y, W0 - 52, .9f, WH, z_mp ? T("Eine Mehrspielerpartie läuft. Solange dieses Menü offen ist, wartet auch der Mitspieler.\n\nWährend des Spiels: SELECT + R öffnet den Chat, SELECT + L schaltet das Mikrofon. Beides hält das Spiel nicht an.", "A multiplayer game is running. The other player has to wait while this menu is open.\n\nDuring the game: SELECT + R opens the chat, SELECT + L toggles the microphone. Neither pauses the game.") : T("Der Mehrspieler wird aus dem Hauptmenü gestartet.", "Multiplayer is started from the main menu.")); }
        else {
            const char *m = v == VN_HOST ? T("Warte auf den Mitspieler ...", "Waiting for the other player ...") : v == VN_SEARCH ? (vn_hosts() ? T("Spiel gefunden.", "Game found.") : T("Suche nach Spielen ...", "Looking for games ...")) : v == VN_JOIN ? T("Verbinde ...", "Connecting ...") : 0;
            if (m) y = wrap(X0 + 26, y, W0 - 52, 1, YE, m) + 6; if (nerr && !m) y = wrap(X0 + 26, y, W0 - 52, .9f, OR, nerr == 2 ? T("Der Code ist ungültig.", "The code is not valid.") : vn_mode ? T("Keine Verbindung. Ist die Vita mit dem WLAN verbunden?", "No connection. Is the Vita connected to Wi-Fi?") : T("Ad-hoc wurde nicht gestartet.", "Ad-hoc was not started.")) + 6;
            if (vn_lost() && !m && !nerr) y = wrap(X0 + 26, y, W0 - 52, .9f, OR, T("Die Verbindung zum Mitspieler ist abgebrochen.", "The connection to the other player was lost.")) + 6;
            if (vn_mode == 2 && v != VN_OFF && *vn_code()) { snprintf(b, sizeof b, T("Dein Code: %s", "Your code: %s"), vn_code()); text(X0 + 26, y, 1.3f, WH, b); y += 42;
                y = wrap(X0 + 26, y, W0 - 52, .8f, GR2, vn_port_open() ? T("Router-Port offen: Der Mitspieler braucht nur diesen Code.", "Router port open: the other player only needs this code.") : T("Router-Port zu: Tauscht die Codes aus, der Gast tritt bei und der Host gibt zusätzlich den Code des Gastes ein.", "Router port closed: exchange codes, the guest joins and the host also enters the guest's code.")) + 6;
                if (vn_nat_sym()) y = wrap(X0 + 26, y, W0 - 52, .8f, OR, T("Dieser Anschluss (z. B. Mobilfunk) erlaubt oft keine direkte Verbindung.", "This connection (e.g. mobile) often does not allow a direct link.")) + 6; }
            if (v == VN_OFF) wrap(X0 + 26, y, W0 - 52, .8f, GR2, vn_mode == 0 ? T("Zwei Vitas direkt verbinden, ohne Router. Eine eröffnet, die andere sucht. Auf beiden müssen Z-Vita und die Spieldateien sein.", "Connects two Vitas directly, without a router. One hosts, the other searches. Both need Z-Vita and the game files.")
                : vn_mode == 1 ? T("Beide Vitas sind im selben WLAN. Eine eröffnet, die andere sucht.", "Both Vitas are in the same Wi-Fi. One hosts, the other searches.") : T("Direkte Verbindung über das Internet ohne Server und ohne Konto. Der Host gibt seinen Code weiter. Der Code enthält deine Internet-Adresse: nur an Mitspieler geben.", "Direct connection over the Internet, no server, no account. The host passes on a code. The code contains your Internet address: only give it to the person you play with."));
        }
        foot = T("× Auswählen   ○ Zurück", "× Select   ○ Back");
    } else if (page == P_HIST) {
        snprintf(b, sizeof b, T("Installiert: Version %s   ·   erstellt von Paxrisen", "Installed: version %s   ·   created by Paxrisen"), Z_VERSION); text(X0 + 26, rowy, .86f, OR, b); float y = rowy + 34; rowh = 1000;
        for (int k = scroll; k < NH; k++) {
            const char *p = T(hist[k].d, hist[k].e); int l = 1; for (const char *q = p; *q; q++) l += *q == '\n'; if (y + 26 + l * 22 > Y0 + H0 - 44) break;
            snprintf(b, sizeof b, "Version %s", hist[k].v); text(X0 + 26, y, .86f, k ? GR : WH, b); y += 25;
            while (*p) { char q[160]; int j = 0; while (p[j] && p[j] != '\n' && j < 150) j++; snprintf(q, sizeof q, "·  %.*s", j, p); text(X0 + 40, y, .82f, WH, q); y += 22; p += j; if (*p) p++; } y += 9;
        }
        foot = T("Hoch/Runter: Blättern   ○ Zurück", "Up/Down: scroll   ○ Back");
    } else {
        rowh = 1000; snprintf(b, sizeof b, "Z-Vita %s", Z_VERSION); text(X0 + 26, rowy + 4, 1.3f, WH, b); float y = text(X0 + 26, rowy + 46, .95f, OR, T("Erstellt von Paxrisen", "Created by Paxrisen")) * 0 + rowy + 88;
        y = wrap(X0 + 26, y, W0 - 52, .8f, WH, T("Inoffizielle Vita-Umsetzung von „Z“ von The Bitmap Brothers. Benötigt die eigenen Dateien der gekauften GOG-Fassung.", "Unofficial Vita port of \"Z\" by The Bitmap Brothers. Requires your own files from the purchased GOG version.")) + 14;
        y = wrap(X0 + 26, y, W0 - 52, .8f, GR, T("Dieses Projekt steht in keiner Verbindung zu den Rechteinhabern. Alle Rechte am Spiel liegen bei ihnen.", "This project is not affiliated with the rights holders, who own all rights to the game.")) + 14;
        text(X0 + 26, y, .8f, WH, "github.com/Paxrisen/ZProjectVita"); text(X0 + 26, y + 26, .82f, GR, "vitaGL · Vorbis · VitaSDK · DejaVu Sans");
    }
    float fy = Y0 + H0 - 27; if (page == P_MAIN) fy -= 8; text(X0 + 22, fy, .82f, page == P_MAIN ? OR : WH, help); float hw = width(help, .82f), fw = width(foot, .82f); if (hw + fw < W0 - 60) right(X0 + W0 - 22, fy, .82f, GR2, foot);
    z_ovl_end();
}
static void busy(void) { draw(); z_ovl_begin(); font(); box(300, 240, 360, 60, DK, .95f); frame(300, 240, 360, 60, OR, 1); const char *t = T("Einen Moment ...", "One moment ..."); text(480 - width(t, 1) / 2, 257, 1, WH, t); z_ovl_end(); plat_present(); }
static void go(int p) { page = p; armed = 0; scroll = 0; if (p != P_MAIN) sel[p] = 0; }
/* Taste/Touch auf Zeile s. d: -1/+1 aendern, 0 bestaetigen. Rueckgabe 1: Menue schliessen */
static int act(int s, int d) {
    if (page == P_MAIN) { if (d) return 0; if (s == 0) return 1; static const int to[] = {0, P_NET, P_MED, P_SET, P_KEYS, P_HIST, P_ABOUT}; go(to[s]); return 0; }
    if (page == P_NET) {
        int l[12], n = nlist(l), a = s < n ? l[s] : -1; if (a < 0) return 0; if (a == N_MODE) { vn_mode = cyc(vn_mode, d ? d : 1, 3); nerr = 0; return 0; } if (d) return 0; nerr = 0; if (a == N_CHAT) { z_chat_open(); return 1; } if (a == N_MIC) { z_chat_mic(!z_mic_on); return 0; } busy();
        if (a == N_HOST) nerr = !vn_host(); else if (a == N_FIND) { if (!vn_search()) nerr = 1; else if (vn_mode == 2) { int r = vn_enter_code(); if (r < 0) nerr = 2; } } else if (a == N_CODE) { if (vn_enter_code() < 0) nerr = 2; } else if (a == N_STOP) { vn_stop(); if (z_mp) return 1; } else vn_join(a - N_J0);
        sel[P_NET] = 0; return 0;
    }
    if ((page == P_SET && s == 12) || (page == P_KEYS && s == 8)) { if (d) return 0; if (!armed) { armed = 1; return 0; } armed = 0; z_cfg_default(page == P_KEYS, page == P_SET); if (page == P_SET) { z_ui_on = 1; z_zoom_i = 0; } return 0; }
    if (page == P_SET) change(s, d ? d : 1); else if (page == P_KEYS) zcfg.key[s] = cyc(zcfg.key[s], d ? d : 1, NAC);
    return 0;
}
void z_menu_run(int inlevel) {
    z_input_release(); mload(); lev = inlevel; page = P_MAIN; sel[P_MAIN] = 0; armed = 0; z_paused = 1; z_log("Vita-Menue");
    u32 old = ~0u, rep = 0; int ot = 1, quit = 0; draw(); plat_present();
    while (!quit) {
        ZPad p; plat_pad(&p); u32 b = p.b, now = plat_real_ms();
        if (p.ly < -.6f) b |= 1u << K_UP; if (p.ly > .6f) b |= 1u << K_DOWN; if (p.lx < -.6f) b |= 1u << K_LEFT; if (p.lx > .6f) b |= 1u << K_RIGHT;
        u32 dn = b & ~old, dir = b & 0xf00; if (b != old) rep = now + 380; else if (dir && now > rep) { dn |= dir; rep = now + (page == P_KEYS || dir & 0xc00 ? 130 : 90); } old = b;
        int n = rows(), *s = &sel[page]; if (n && *s >= n) *s = n - 1; if (page == P_NET && !lev && !z_mp && vn_state() == VN_CONN) { z_mp_start(); break; }
        int ud = (int)(dn >> K_DOWN & 1) - (int)(dn >> K_UP & 1), lr = (int)(dn >> K_RIGHT & 1) - (int)(dn >> K_LEFT & 1);
        if (dn & ~(1u << K_TR | 1u << K_X)) armed = 0;
        if (ud) { if (n) *s = cyc(*s, ud, n); else if (page == P_HIST) scroll = clamp(scroll + ud, 0, NH - 1); }
        if (lr) quit |= act(*s, lr);
        if (dn >> K_X & 1) quit |= act(*s, 0);
        else if (dn >> K_O & 1) { if (page == P_NET && !z_mp) { vn_stop(); nerr = 0; } if (page == P_MAIN) quit = 1; else go(P_MAIN); }
        else if (dn >> K_START & 1) quit = 1;
        else if ((dn >> K_TR & 1) && page == P_MED && mcount() == NM) { if (!armed) armed = 1; else { armed = 0; memset(have, 0, sizeof have); resets++; orders = wins = streak = 0; msave(); } }
        if (p.touch && !ot) {
            float x = p.tx / 2.f, y = p.ty / 2.f; if (x < X0 || x > X0 + W0 || y < Y0 || y > Y0 + H0) { if (page == P_MAIN) quit = 1; else go(P_MAIN); }
            else if (n && y >= rowy && y < rowy + vis * rowh && (page != P_MAIN || (x >= MX && x < MX + MW))) { int k = (int)((y - rowy) / rowh) + (page == P_MED ? scroll : 0); if (k < n) { *s = k; quit |= act(k, page == P_SET || page == P_KEYS || (page == P_NET && !k && vn_state() == VN_OFF) ? (x < X0 + W0 * .8f ? 0 : x < X0 + W0 * .86f ? -1 : 1) : 0); } }
            else if (y > Y0 + H0 - 40) { if (page == P_MAIN) quit = 1; else go(P_MAIN); }
        }
        ot = p.touch; if (z_mp) z_chat_tick(); draw(); plat_present();
    }
    z_cfg_save(); z_input_release();
}
