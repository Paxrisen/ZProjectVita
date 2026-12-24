/* Text- und Sprachchat im Mehrspieler. Nichts hier haelt das Spiel an: Tastatur und Fenster sind nur Einblendungen, das Spiel rechnet weiter.
 * Text: bestaetigt und wiederholt, bis er angekommen ist. Sprache: 8 kHz mu-law in Paketen zu 32 ms (wie bei RAP-Vita), Verluste sind nur Knackser. */
#include "z_net.h"
#include "z_chat.h"
#include "z_draw.h"
#include <stdlib.h>
#define NC 60       /* laengste Nachricht in Zeichen */
int z_kb_on, z_ovl_dirty; volatile int z_mic_on;
/* ---- Verlauf */
typedef struct { int who; u32 t; char s[2 * NC + 48]; } Line;     /* who 0 ich, 1 Mitspieler, 2 Hinweis */
#define NL 32
static Line ln[NL]; static u32 nln;
static void add(int who, const char *s) { Line *l = &ln[nln++ % NL]; l->who = who; l->t = plat_real_ms(); snprintf(l->s, sizeof l->s, "%s", s); z_ovl_dirty++; }
/* ---- Text senden und empfangen. Paket: Sitzung (4), Nummer (4), Text */
typedef struct { u32 sid, id; char s[2 * NC + 1]; } Out;
#define NO 16
static Out oq[NO]; static u32 oh, ot, sid, nid, rsid, rid, lastsend; static volatile u32 ackid, acksid;
static struct { int n; u8 d[200]; } in[16]; static volatile u32 ih, it;
static volatile u32 beep;
static void add_text(const char *s) { if (ot - oh >= NO) return; Out *o = &oq[ot % NO]; o->sid = sid; o->id = ++nid; snprintf(o->s, sizeof o->s, "%s", s); ot++; lastsend = 0; add(0, s); }
void z_chat_tick(void) {
    while (ih != it) {
        int n = in[ih % 16].n; u8 *d = in[ih % 16].d; u32 s, i; memcpy(&s, d, 4); memcpy(&i, d + 4, 4); if (s != rsid) { rsid = s; rid = 0; }
        if (i == rid + 1) { char b[2 * NC + 1]; int k = n - 8; if (k > 2 * NC) k = 2 * NC; memcpy(b, d + 8, k); b[k] = 0; for (char *q = b; *q; q++) if ((u8)*q < 32) *q = ' '; rid = i; add(1, b); beep = 5300; }
        u32 a[2] = {rsid, rid}; plat_side_send(SD_ACK, a, 8); __sync_synchronize(); ih++;
    }
    while (oh != ot && acksid == sid && (s32)(ackid - oq[oh % NO].id) >= 0) oh++;
    u32 now = plat_real_ms(); if (oh != ot && (!lastsend || now - lastsend > 300)) { Out *o = &oq[oh % NO]; plat_side_send(SD_CHAT, o, 8 + strlen(o->s)); lastsend = now | 1; }
}
/* ---- Sprache */
static u8 enc(int s) { int g = s >> 8 & 0x80; if (g) s = -s; if (s > 32635) s = 32635; s += 0x84; int e = 7; for (int m = 0x4000; !(s & m) && e > 0; m >>= 1) e--; return ~(g | e << 4 | (s >> (e + 3) & 15)); }
static int dec(u8 u) { u = ~u; int e = u >> 4 & 7, s = (((u & 15) << 3) + 0x84) << e; s -= 0x84; return u & 0x80 ? -s : s; }
#define VR 8192
static s16 vr[VR]; static volatile u32 vw, vp, heard, spoke;
void z_mic_in(const s16 *s, int n) {
    static u8 pk[256]; static int pn, hang; if (!z_mic_on) { pn = hang = 0; return; } s64 e = 0;
    for (int i = 0; i + 1 < n; i += 2) {
        int v = (s[i] + s[i + 1]) / 2; e += (s64)v * v; pk[pn++] = enc(v);
        if (pn == 256) { pn = 0; if (hang > 0) { hang--; spoke = plat_real_ms(); plat_side_send(SD_VOICE, pk, 256); } }
    }
    if (n > 1 && e / (n / 2) > 300 * 300) hang = 14;       /* Stille nicht senden, nach dem Sprechen noch ~0,45 s weiter */
}
void z_voice_mix(s16 *o, int fr) {
    static u32 fc; static int run; int g = zcfg.voice * 256 * 3 / 20;      /* 10 = 150 % */
    u32 w = vw; __sync_synchronize(); int have = w - vp; if (have > 4000) { vp = w - 1200; have = 1200; }      /* zu weit zurueck: aufholen */
    if (!run && (have >= 900 || (have > 0 && plat_real_ms() - heard > 150))) run = 1;      /* 0,11 s Vorrat gegen Schwankungen im Funk */
    if (run) for (int i = 0; i < fr; i++) {
        if ((s32)(w - vp) < 2) { run = 0; vp = w; break; }
        int a = vr[vp % VR], b = vr[(vp + 1) % VR], v = (a + ((b - a) * (int)(fc >> 8) >> 8)) * g >> 8;
        for (int c = 0; c < 2; c++) { int q = o[2 * i + c] * 3 / 5 + v; o[2 * i + c] = q > 32767 ? 32767 : q < -32768 ? -32768 : q; }      /* Spielton etwas leiser */
        fc += 11889; vp += fc >> 16; fc &= 0xffff;      /* 8000 / 44100 * 65536 */
    }
    for (int i = 0; i < fr && beep; i++, beep--) { u32 k = 5300 - beep, p = k < 2650 ? 50 : 37; int v = (k / (p / 2) & 1 ? 1 : -1) * (int)(1800 * (k < 2650 ? 2650 - k : 5300 - k) / 2650) * zcfg.sfx / 10; for (int c = 0; c < 2; c++) { int q = o[2 * i + c] + v; o[2 * i + c] = q > 32767 ? 32767 : q < -32768 ? -32768 : q; } }
}
void z_side_rx(int kind, const u8 *b, int n) {
    if (kind == SD_CHAT && n > 8 && n <= 200 && it - ih < 16) { in[it % 16].n = n; memcpy(in[it % 16].d, b, n); __sync_synchronize(); it++; }
    else if (kind == SD_ACK && n == 8) { memcpy((void *)&acksid, b, 4); memcpy((void *)&ackid, b + 4, 4); }
    else if (kind == SD_VOICE && n <= 512) { u32 w = vw; for (int i = 0; i < n; i++) vr[(w + i) % VR] = dec(b[i]); __sync_synchronize(); vw = w + n; heard = plat_real_ms(); }
}
void z_chat_mic(int on) {
    if (!z_mp || on == z_mic_on) return; if (on && !plat_mic(1)) { add(2, T("Kein Mikrofon gefunden.", "No microphone found.")); return; }
    z_mic_on = on; z_ovl_dirty++; z_log("Sprachchat: Mikrofon %s", on ? "an" : "aus");
}
void z_chat_start(void) {
    sid = plat_real_ms() * 2654435761u ^ (vn_is_host() ? 0x5a5a : 0xa5a5); if (!sid) sid = 1; nid = 0; oh = ot = 0; nln = 0; z_kb_on = 0; heard = spoke = 0;
    char b[100]; snprintf(b, sizeof b, T("Verbunden mit %s. SELECT+R: Chat, SELECT+L: Mikrofon", "Connected to %s. SELECT+R: chat, SELECT+L: microphone"), vn_peer()); add(2, b);
}
void z_chat_stop(void) { z_kb_on = 0; z_mic_on = 0; plat_mic(0); }
/* ---- Tastatur: Metallplatte unten, 11 Spalten */
#define PX 130
#define PW 700
#define PY 222
#define PH 318
#define KX 144
#define KY 354
#define KW 61.1f
#define KH 34
enum { KA_CHAR, KA_SHIFT, KA_SYM, KA_SPACE, KA_DEL, KA_SEND, KA_CLOSE };
typedef struct { float x, y, w; int row, act; char s[5]; } Key;
static Key key[64]; static int nkey, kde = -1, ksym, kshift, cur; static char msg[2 * NC + 1];
static void mk(int row, float col, float w, int act, const char *s, int n) { Key *k = &key[nkey++]; k->x = KX + col * KW; k->y = KY + row * (KH + 1); k->w = w * KW; k->row = row; k->act = act; memcpy(k->s, s, n); k->s[n] = 0; }
static void layout(void) {
    int de = z_de(); if (nkey && kde == de) return; kde = de; nkey = 0;
    static const char *l[3][4] = {{"1234567890ß", "qwertzuiopü", "asdfghjklöä", "yxcvbnm,.?!"}, {"1234567890-", "qwertyuiop'", "asdfghjkl:;", "zxcvbnm,.?!"}, {"1234567890=", "@#%&/\\()[]+", "-_*\"'~<>{}|", ":;$^`·,.?!×"}};
    for (int r = 0; r < 4; r++) { const char *p = l[ksym ? 2 : de ? 0 : 1][r]; for (int c = 0; *p; c++) { int n = (*p & 0x80) ? ((u8)*p >= 0xe0 ? 3 : 2) : 1; mk(r, c, 1, KA_CHAR, p, n); p += n; } }
    mk(4, 0, 1.5f, KA_SHIFT, "", 0); mk(4, 1.5f, 1.5f, KA_SYM, "", 0); mk(4, 3, 3, KA_SPACE, "", 0); mk(4, 6, 1.7f, KA_DEL, "", 0); mk(4, 7.7f, 1.8f, KA_SEND, "", 0); mk(4, 9.5f, 1.5f, KA_CLOSE, "", 0);
    if (cur >= nkey) cur = 0;
}
static int nchars(const char *s) { int n = 0; for (; *s; s++) n += (*s & 0xc0) != 0x80; return n; }
/* Buchstabe der Taste, mit Umschalttaste gross (ß hat keine grosse Form) */
static const char *cap(const Key *k) { static char b[5]; strcpy(b, k->s); if (kshift && !ksym) { if (b[0] >= 'a' && b[0] <= 'z') b[0] -= 32; else if ((u8)b[0] == 0xc3 && (u8)b[1] >= 0xa0 && (u8)b[1] != 0x9f) b[1] -= 32; } return b; }
static void type(const char *s) { if (nchars(msg) < NC && strlen(msg) + strlen(s) <= 2 * NC) strcat(msg, s); }
static void autoshift(void) { kshift = !msg[0]; }
static void del(void) { int n = strlen(msg); while (n > 0 && (msg[n - 1] & 0xc0) == 0x80) n--; if (n > 0) msg[n - 1] = 0; if (!msg[0]) kshift = 1; }
static void resym(void) { ksym ^= 1; nkey = 0; layout(); }
static void send(void) { char *p = msg; while (*p == ' ') p++; if (*p) add_text(p); msg[0] = 0; z_kb_on = 0; }
static void press(int a, const Key *k) {
    switch (a) {
    case KA_CHAR: type(cap(k)); if (kshift) kshift = 0; break; case KA_SHIFT: kshift ^= 1; break; case KA_SYM: resym(); break;
    case KA_SPACE: type(" "); break; case KA_DEL: del(); break; case KA_SEND: send(); break; case KA_CLOSE: z_kb_on = 0; break;
    }
    z_ovl_dirty++;
}
void z_chat_open(void) { if (!z_mp || z_kb_on) return; z_kb_on = 1; ksym = 0; nkey = 0; layout(); autoshift(); cur = 16; z_kb_input(~0u, 0, 0, 0); z_ovl_dirty++; }
int z_kb_hit(float x, float y) { return z_kb_on && x >= PX && x < PX + PW && y >= PY; }
void z_kb_input(u32 b, int touch, float x, float y) {
    static u32 old, rep; static int ott; layout(); u32 dn = b & ~old, now = plat_real_ms(), r = b & (0xf00 | 1u << K_SQ); if (b == ~0u) { old = b; ott = 1; return; }
    if (b != old) rep = now + 380; else if (r && (s32)(now - rep) > 0) { dn |= r; rep = now + 85; } old = b;
    int ud = (int)(dn >> K_DOWN & 1) - (int)(dn >> K_UP & 1), lr = (int)(dn >> K_RIGHT & 1) - (int)(dn >> K_LEFT & 1);
    if (lr) { int row = key[cur].row; cur += lr; if (cur < 0 || cur >= nkey || key[cur].row != row) { cur -= lr; while (cur - lr >= 0 && cur - lr < nkey && key[cur - lr].row == row) cur -= lr; } z_ovl_dirty++; }
    if (ud) { int row = (key[cur].row + ud + 5) % 5, best = cur; float d = 1e9f, m = key[cur].x + key[cur].w / 2; for (int k = 0; k < nkey; k++) if (key[k].row == row) { float q = fabsf(key[k].x + key[k].w / 2 - m); if (q < d) { d = q; best = k; } } cur = best; z_ovl_dirty++; }
    if (touch && !ott) for (int k = 0; k < nkey; k++) if (x >= key[k].x && x < key[k].x + key[k].w && y >= key[k].y && y < key[k].y + KH + 1) { cur = k; press(key[k].act, &key[k]); break; }
    ott = touch;
    if (!z_kb_on) return;
    if (dn >> K_X & 1) press(key[cur].act, &key[cur]); if (dn >> K_SQ & 1) press(KA_DEL, 0); if (dn >> K_TR & 1) press(KA_SPACE, 0); if (dn >> K_L & 1) press(KA_SHIFT, 0); if (dn >> K_R & 1) press(KA_SYM, 0);
    if (dn >> K_START & 1) press(KA_SEND, 0); else if (dn >> K_O & 1) press(KA_CLOSE, 0);
}
/* ---- Anzeige */
#define CX 396        /* zwei kleine Knoepfe oben in der Mitte */
#define CW 82
#define CH 27
#define SHOW 9000
int z_chat_active(void) { return z_mp && !z_in_main; }
int z_chat_click(const ZEvent *e) {
    static int eat; if (e->type == 0x402 && e->btn == 1 && eat) { eat = 0; return 1; } if (e->type != 0x401 || e->btn != 1 || !z_chat_active()) return 0;
    int x = e->x / 2, y = e->y / 2; if (y > CH + 4 || x < CX || x >= CX + 2 * CW + 4) return 0; eat = 1;
    if (x < CX + CW + 2) { if (z_kb_on) z_kb_on = 0; else z_chat_open(); } else z_chat_mic(!z_mic_on); z_ovl_dirty++; return 1;
}
static u32 teamc(int host) { return host ? 0xff6a50 : 0x78a8ff; }      /* Host spielt Rot, Gast Blau */
static void chatline(const Line *l, float x, float y, float w) {
    float z = .82f; char n[40] = ""; if (l->who == 0) strcpy(n, T("Ich: ", "Me: ")); else if (l->who == 1) snprintf(n, sizeof n, "%.20s: ", vn_peer());
    float a = width(n, z), b = width(l->s, z); if (a + b > w) { z *= w / (a + b); if (z < .5f) z = .5f; } float dy = (.82f - z) * 13;
    if (*n) x = text(x, y + dy, z, teamc(l->who == 0 ? vn_is_host() : !vn_is_host()), n); text(x, y + dy, z, l->who == 2 ? YE : WH, l->s);
}
void z_chat_draw(void) {
    u32 now = plat_real_ms(); int talk = heard && now - heard < 400, say = z_mic_on && spoke && now - spoke < 300; float y = CH + 10;
    button(CX, 3, CW, CH, z_kb_on ? 2 : 0, 0); { const char *t = "Chat"; text(CX + (CW - width(t, .84f)) / 2, 3 + (CH - 23) / 2, .84f, WH, t); }
    button(CX + CW + 4, 3, CW, CH, z_mic_on ? 1 : 0, say); { const char *t = z_mic_on ? T("Mik an", "Mic on") : T("Mik aus", "Mic off"); text(CX + CW + 4 + (CW - width(t, .84f)) / 2, 3 + (CH - 23) / 2, .84f, say ? YE : WH, t); }
    if (talk) { char b[60]; snprintf(b, sizeof b, T("%s spricht", "%s is talking"), vn_peer()); float w = width(b, .82f) + 24; box(480 - w / 2, y, w, 24, DK, .85f); box(480 - w / 2, y, 4, 24, teamc(!vn_is_host()), 1); text(480 - w / 2 + 14, y + 1, .82f, WH, b); y += 28; }
    if (!z_kb_on) {       /* neue Nachrichten kurz ueber dem Spiel */
        u32 n = nln < 4 ? nln : 4; for (u32 k = nln - n; k != nln; k++) { Line *l = &ln[k % NL]; if (now - l->t > SHOW) continue; float w = 520; box(480 - w / 2, y, w, 25, DK, .82f); box(480 - w / 2, y, 4, 25, l->who == 2 ? OR : teamc(l->who == 0 ? vn_is_host() : !vn_is_host()), 1); chatline(l, 480 - w / 2 + 14, y + 1, w - 24); y += 27; }
        return;
    }
    layout(); panel(PX, PY, PW, PH);
    box(KX, PY + 24, PW - 28, 70, 0x0b0d10, .92f); frame(KX, PY + 24, PW - 28, 70, 0x4a4540, 1);
    { u32 n = nln < 3 ? nln : 3; float q = PY + 26; for (u32 k = nln - n; k != nln; k++, q += 22) chatline(&ln[k % NL], KX + 10, q, PW - 48); }
    float iy = PY + 98; box(KX, iy, PW - 28, 30, 0x000000, .95f); frame(KX, iy, PW - 28, 30, OR, 1);
    { const char *p = msg; while (*p && width(p, .83f) > PW - 110) { p++; while ((*p & 0xc0) == 0x80) p++; } float x = *msg ? text(KX + 10, iy + 4, .83f, WH, p) : KX + 10; if (!*msg) text(KX + 18, iy + 4, .82f, 0x8a8580, T("Nachricht schreiben ...", "Write a message ...")); if (now / 400 & 1) box(x + 1, iy + 5, 2, 20, YE, 1);
      char b[16]; snprintf(b, sizeof b, "%d", NC - nchars(msg)); right(PX + PW - 22, iy + 5, .7f, GR, b); }
    for (int k = 0; k < nkey; k++) {
        Key *q = &key[k]; const char *t = cap(q); float z = .83f;
        switch (q->act) { case KA_SHIFT: t = T("L Groß", "L Shift"); z = .7f; break; case KA_SYM: t = ksym ? "R abc" : "R #+="; z = .7f; break; case KA_SPACE: t = T("△ Leer", "△ Space"); z = .7f; break; case KA_DEL: t = T("□ Löschen", "□ Delete"); z = .7f; break; case KA_SEND: t = T("START Senden", "START Send"); z = .64f; break; case KA_CLOSE: t = T("○ Zu", "○ Close"); z = .7f; break; }
        int c = k == cur ? 2 : q->act == KA_CLOSE ? 1 : 0; button(q->x + 1, q->y, q->w - 2, KH, c, q->act == KA_SHIFT && kshift); text(q->x + (q->w - width(t, z)) / 2, q->y + (KH - 27 * z) / 2, z, q->act == KA_SHIFT && kshift ? YE : WH, t);
    }
}
