/* Mehrspieler: das Netzwerk des Spiels (2 Spieler, UDP, Befehle im Gleichschritt) auf eine eigene, verlustfreie Verbindung umgeleitet.
 * Das Spiel verschickt je Bild ein Paket (8 Byte Kopf + 0x2f8 Byte) und verlaesst sich darauf, dass jedes ankommt. Hier wird deshalb
 * jedes Datagramm mit allen noch nicht bestaetigten Nachrichten gefuellt: geht eines verloren, heilt das naechste die Luecke. */
#include "z_net.h"
#include "z_chat.h"
#define NQ 512
#define MSG 0x300
#define MAG 0x315a5654u                  /* 'TVZ1' */
typedef struct { u16 n; u8 d[MSG]; } Msg;
static Msg tx[NQ], rx[NQ]; static u32 tseq, tack, rseq, rrd; static u32 last_tx; static int need; static int z_net_on; int z_mp; u32 z_delay = 20;
typedef struct { u32 mag, ack, seq; u16 cnt, ses; } Hdr;       /* seq = Nummer der ersten Nachricht */
static void net_reset(void) { tseq = tack = rseq = rrd = 0; need = 0; }
/* Spielpaket kuerzen: es zaehlen nur Kopf (0x34 Byte) und die belegten der 16 Befehle */
static int slim(const u8 *p, int n) { if (n != 0x300 || *(u32 *)(p + 4) != 2) return n; int k = p[8 + 0x33]; if (k > 16) k = 16; int m = 8 + 0x34 + k * 44; return m < n ? m : n; }
static void flush_tx(void) {
    static u8 b[1300]; Hdr *h = (Hdr *)b; int o = sizeof *h, c = 0; h->mag = MAG; h->ack = rseq; h->seq = tack; h->ses = 0;
    for (u32 s = tack; s != tseq; s++) { Msg *m = &tx[s % NQ]; if (o + 2 + m->n > 1200 && c) break; memcpy(b + o, &m->n, 2); memcpy(b + o + 2, m->d, m->n); o += 2 + m->n; c++; }
    h->cnt = c; plat_net_send(b, o); last_tx = plat_real_ms(); need = 0;
}
static void pump(void) {
    static u8 b[1500]; int n;
    while ((n = plat_net_recv(b, sizeof b)) > 0) {
        Hdr *h = (Hdr *)b; if (n < (int)sizeof *h || h->mag != MAG) continue;
        if (h->ack - tack <= tseq - tack) tack = h->ack;
        int o = sizeof *h; u32 s = h->seq;
        for (int i = 0; i < h->cnt && o + 2 <= n; i++, s++) { u16 l; memcpy(&l, b + o, 2); o += 2; if (l > MSG || o + l > n) break; if (s == rseq && rseq - rrd < NQ) { Msg *m = &rx[rseq++ % NQ]; m->n = l; memcpy(m->d, b + o, l); } o += l; }
        if (h->cnt) need = 1;
    }
    u32 t = plat_real_ms(); if ((need && t - last_tx > 15) || (tack != tseq && t - last_tx > 40) || t - last_tx > 500) flush_tx();
}
/* ---- Winsock des Spiels */
void imp_WSAStartup(void) { RETS(0, 2); } void imp_socket(void) { RETS(1, 3); } void imp_bind(void) { RETS(0, 3); } void imp_connect(void) { RETS(0, 3); }
void imp_ioctlsocket(void) { RETS(0, 3); } void imp_inet_addr(void) { RETS(0, 1); } void imp_htons(void) { u32 v = A(0); RETS((v & 0xff) << 8 | (v >> 8 & 0xff), 1); }
void imp_send(void) { const u8 *p = (const u8 *)P(A(1)); int n = A(2);
    if (!z_net_on || n > MSG) { RETS(-1, 4); return; }
    if (tseq - tack < NQ) { Msg *m = &tx[tseq++ % NQ]; m->n = slim(p, n); memcpy(m->d, p, m->n); }
    flush_tx(); RETS(n, 4); }
void imp_recv(void) { u8 *p = (u8 *)P(A(1)); int n = 0; if (!z_net_on) { RETS(-1, 4); return; }
    pump(); if (rrd == rseq) { RETS(-1, 4); return; }
    Msg *m = &rx[rrd++ % NQ]; n = m->n; memset(p, 0, 0x300); memcpy(p, m->d, n); RETS(n, 4); }
/* 46c030: Verbindung oeffnen (im Original: Gegenstelle aus IP.txt lesen) */
void f_46c030(void) { if (z_net_on) { M32(IMG + 0x281320) = vn_is_host() ? 2 : 1; M32(IMG + 0x9cd9c) = 1; M32(IMG + 0x280cc8) = 3; } else M32(IMG + 0x9cd9c) = -1; RET(0); }
/* ---- Ablauf. Die Lobby und die Partie selbst sind im Spiel fertig enthalten, nur abgeschaltet: [0x62b3a2] = Mehrspieler erlaubt (setzt niemand), [0x5849fb] = Lobby oeffnen.
 * [0x4d0786]: 1 verbinden, 2 Verbindung weg, 3 Los gezogen, 4/5 Level gewaehlt, 6 bereit. [0x681018]/[0x680d20] = eigener/fremder Spielschritt */
static u32 stall; static int laststep, home, gone; static u32 lostat;
void z_mp_start(void) {
    /* Zaehler einer frueheren Partie loeschen, das Spiel tut es nicht */
    static const u32 nul[] = {0xa61a4, 0x280cf0, 0x280cc8, 0x280cf4, 0x281018, 0x280d20}; for (int k = 0; k < 6; k++) M32(IMG + nul[k]) = 0; M8(IMG + 0x280d53) = M8(IMG + 0x28104b) = 0; M32(IMG + 0x9cd9c) = -1; net_reset();
    z_net_on = z_mp = 1; lostat = 0; z_chat_start(); home = gone = 0; stall = 0; z_delay = vn_mode == 2 ? 10 : 5; M8(IMG + 0x22b3a2) = 1; M8(IMG + 0x1849fb) = 1; z_log("Mehrspieler: Lobby, Befehle nach %u Schritten", (unsigned)z_delay); }
/* laeuft auch, waehrend das Spiel auf die Gegenstelle wartet (dann gibt es keine neuen Bilder) */
static void tick(void) {
    if (z_net_on && vn_state() != VN_CONN) { z_net_on = 0; gone = 1; z_chat_mic(0); z_kb_on = 0; lostat = plat_real_ms() | 1; z_log("Mehrspieler: Verbindung weg, Schritt %d, Zustand %d", (int)M32(IMG + 0x281018), (s16)M16(IMG + 0x24d7c4)); }
    if (gone) {      /* Lobby und Partie zeigen dann die Meldung des Spiels und gehen ins Hauptmenue; bei der Auswertung passiert nichts */
        int z = (s16)M16(IMG + 0x24d7c4); if (z == 0x13 || (z >= 0x1c && z <= 0x1f)) M8(IMG + 0xd0786) = 2; M32(IMG + 0x280d20) = M32(IMG + 0x281018);
    }
}
void z_mp_frame(int inlevel) {
    if (!z_mp) return; int step = M32(IMG + 0x281018); if (step != laststep || !inlevel) { laststep = step; stall = plat_real_ms(); }
    tick(); if (gone && z_in_main) M8(IMG + 0xd0786) = 0;
    if (z_in_main && !M8(IMG + 0x1849fb) && M8(IMG + 0xd0786) == 0) { if (++home > 20) { z_mp = z_net_on = 0; z_chat_stop(); z_log("Mehrspieler: beendet"); vn_stop(); } } else home = 0;
}
int z_mp_lost(void) { return lostat && plat_real_ms() - lostat < 6000; }
int z_mp_wait(void) { return z_mp && z_net_on && (s16)M16(IMG + 0x24d7c4) == 0x13 && plat_real_ms() - stall > 1500; }
/* aus der Ereignisschleife: Hinweis zeigen und das Vita-Menue erlauben, solange die Gegenstelle steht */
void z_mp_idle(void) {
    static u32 last; if (!z_mp) return; z_chat_tick(); tick(); if (!z_mp_wait() || plat_real_ms() - last < 100) return;
    last = plat_real_ms(); if (z_want_menu) { z_want_menu = 0; z_menu_run(1); } if (z_gl_replay()) { z_overlay(); if (z_showc) z_draw_cursor((int)z_cx, (int)z_cy); plat_present(); }
}
