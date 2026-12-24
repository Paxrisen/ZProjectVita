/* PS Vita: zwei Vitas verbinden - Ad-hoc, gleiches WLAN oder Internet mit Code (STUN, UPnP, ohne Server).
 * Uebernommen aus RAP-Vita (src/vita_net.cpp, gleicher Urheber) und auf das hier Noetige gekuerzt. Nutzdaten: ganze Datagramme (siehe z_net.c). */
#include "z_net.h"
#include "z_chat.h"
#include <psp2/sysmodule.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/pspnet_adhoc.h>
#include <psp2/pspnet_adhocctl.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/netcheck_dialog.h>
#include <psp2/common_dialog.h>
#include <psp2/system_param.h>
#include <psp2/apputil.h>
#include <psp2/ime_dialog.h>
#include <vitaGL.h>
#include <stdint.h>
#include <stdlib.h>
#include <strings.h>
enum { PK_HELLO = 1, PK_JOIN, PK_WELCOME, PK_PING, PK_BYE, PK_DATA, PK_SIDE = 16 };
#define NET_PORT  0x5A56
#define NET_MAGIC 0x5A564954u   /* 'ZVIT' */
#define ADHOC_ID "ZVIT00001"
#pragma pack(push, 1)
typedef struct { uint32_t magic, node; uint8_t type, n; uint16_t len; uint8_t data[1300]; } Pk;
#define PKH 12
#pragma pack(pop)
typedef struct { SceNetEtherAddr mac; uint32_t ip; uint16_t port; } NetAddr;      /* port 0 = NET_PORT */
int vn_mode; static volatile int st, lost; static int inited, adhoc_ok, wlan_ok, sock = -1, usock = -1, is_host; static uint32_t my_node;
static SceNetEtherAddr me_mac; static NetAddr peer, bcast; static char my_name[24], peer_name[24]; static SceUID mtx = -1; static volatile u32 last_seen;
static struct { NetAddr a; char name[24]; u32 seen; } hosts[4]; static int nhosts, join_idx = -1, rx_count, tx_count, tx_last;
static NetAddr punch; static int npunch, nlog; static char my_code[16], target[16];
static void lock(void) { sceKernelLockMutex(mtx, 1, 0); } static void unlock(void) { sceKernelUnlockMutex(mtx, 1); }
/* angekommene Nutzdaten: Netzfaden -> Spiel */
#define RQ 64
static struct { u16 n; u8 d[1300]; } rq[RQ]; static volatile u32 rqh, rqt;
static int nat_sym, port_open, ext_port; static volatile int stun_got; static uint32_t pub_ip, lan_ip; static uint16_t pub_port;
static int stun_packet(const uint8_t *b, int len)
{
    if (len < 20 || b[0] != 0x01 || b[1] != 0x01 || b[4] != 0x21 || b[5] != 0x12 || b[6] != 0xA4 || b[7] != 0x42) return 0;
    int ml = (b[2] << 8) | b[3], i = 20;
    while (i + 4 <= len && i < 20 + ml) {
        int t = (b[i] << 8) | b[i + 1], l = (b[i + 2] << 8) | b[i + 3];
        const uint8_t *v = b + i + 4;
        if ((t == 0x0020 || t == 0x0001) && l >= 8 && v[1] == 1 && i + 4 + 8 <= len) {
            uint8_t ipb[4]; uint16_t prt = (uint16_t)((v[2] << 8) | v[3]);
            memcpy(ipb, v + 4, 4);
            if (t == 0x0020) { prt ^= 0x2112; ipb[0] ^= 0x21; ipb[1] ^= 0x12; ipb[2] ^= 0xA4; ipb[3] ^= 0x42; }
            memcpy((void *)&pub_ip, ipb, 4); pub_port = sceNetHtons(prt); stun_got = 1;
            if (t == 0x0020) break;
        }
        i += 4 + ((l + 3) & ~3);
    }
    return 1;
}
static void sendpk(const NetAddr *to, int type, const void *d, int len) {
    static Pk pp[4]; int w = type == PK_DATA ? 1 : type == PK_SIDE + SD_VOICE ? 2 : type > PK_SIDE ? 3 : 0; Pk *p = &pp[w];     /* Sprache: Mikrofonfaden, Chat: Spielfaden; Daten: Spielfaden, alles andere: Netzfaden oder unter Sperre */
    p->magic = NET_MAGIC; p->node = my_node; p->type = type; p->n = 0; if (len > (int)sizeof p->data) len = sizeof p->data; p->len = len; if (len > 0) memcpy(p->data, d, len);
    if (vn_mode == 0) {
        if (sock < 0) return; tx_last = sceNetAdhocPdpSend(sock, &to->mac, NET_PORT, p, PKH + len, 0, SCE_NET_ADHOC_F_NONBLOCK); tx_count++;
        if (to == &bcast) {   /* Rundruf ist auf der Vita unzuverlaessig: zusaetzlich an jeden in der Gruppe */
            static SceNetAdhocctlPeerInfo l[8]; int b = sizeof l; if (sceNetAdhocctlGetPeerList(&b, l) >= 0) for (int i = 0; i < b / (int)sizeof l[0] && i < 8; i++) sceNetAdhocPdpSend(sock, &l[i].macAddr, NET_PORT, p, PKH + len, 0, SCE_NET_ADHOC_F_NONBLOCK);
        }
    } else if (usock >= 0) {
        SceNetSockaddrIn a; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = to->port ? to->port : sceNetHtons(NET_PORT); a.sin_addr.s_addr = to->ip;
        sceNetSendto(usock, p, PKH + len, SCE_NET_MSG_DONTWAIT, (SceNetSockaddr *)&a, sizeof a); tx_count++;
    }
}
static int same(const NetAddr *a, const NetAddr *b) { if (!vn_mode) return !memcmp(a->mac.data, b->mac.data, 6); return a->ip == b->ip && (!a->port || !b->port || a->port == b->port); }
static void setname(char *d, const Pk *p, int dl) { snprintf(d, 24, "%.*s", dl < 23 ? dl : 23, (const char *)p->data); }
static const char *codeof(const Pk *p, int dl, int *n) { int nl = strnlen((const char *)p->data, dl); if (nl + 1 >= dl) return 0; *n = dl - nl - 1; return (const char *)p->data + nl + 1; }
static int codeis(const Pk *p, int dl, const char *want) { int n; const char *c = codeof(p, dl, &n); return c && n == (int)strlen(want) && !memcmp(c, want, n); }
static void connected(const NetAddr *from) { peer = *from; st = VN_CONN; last_seen = plat_real_ms(); lost = 0; rqh = rqt = 0; z_log("Netz: verbunden mit '%s' (%s)", peer_name, is_host ? "wir sind Host" : "wir sind Gast"); }
static void handle(const NetAddr *from, Pk *p, int len) {
    if (len < PKH || p->magic != NET_MAGIC || p->node == my_node) return; int dl = len - PKH; if (p->len < dl) dl = p->len;
    lock(); int mine = st == VN_CONN && same(from, &peer); if (mine) last_seen = plat_real_ms();
    switch (p->type) {
    case PK_HELLO:      /* ein Host meldet sich */
        if (st == VN_JOIN && vn_mode == 2 && codeis(p, dl, target) && join_idx >= 0 && !same(&hosts[join_idx].a, from)) { hosts[join_idx].a = *from; z_log("Netz: Host gefunden unter %08x:%u", (unsigned)from->ip, sceNetNtohs(from->port)); }
        if (st == VN_SEARCH) { int i; for (i = 0; i < nhosts; i++) if (same(&hosts[i].a, from)) break; if (i == nhosts && nhosts < 4) nhosts++; if (i < 4) { hosts[i].a = *from; setname(hosts[i].name, p, dl); hosts[i].seen = plat_real_ms(); } }
        break;
    case PK_JOIN:
        if (st == VN_JOIN && vn_mode == 2 && my_code[0] && codeis(p, dl, my_code) && strcmp(my_code, target) < 0) { is_host = 1; st = VN_HOST; z_log("Netz: beide treten bei - wir werden Host"); }
        if (st == VN_HOST && vn_mode == 2) { int n; if (codeof(p, dl, &n) && my_code[0] && !codeis(p, dl, my_code)) break; }
        if (st == VN_HOST) { setname(peer_name, p, dl); connected(from); mine = 1; }
        if (mine) sendpk(&peer, PK_WELCOME, my_name, strlen(my_name));
        break;
    case PK_WELCOME: if (st == VN_JOIN) { setname(peer_name, p, dl); connected(from); } break;
    case PK_BYE: if (mine) { st = VN_OFF; lost = 1; z_log("Netz: Mitspieler hat getrennt"); } break;
    case PK_DATA: if (mine && rqt - rqh < RQ) { rq[rqt % RQ].n = dl; memcpy(rq[rqt % RQ].d, p->data, dl); __sync_synchronize(); rqt++; } break;
    default: if (mine && p->type > PK_SIDE) z_side_rx(p->type - PK_SIDE, p->data, dl);
    }
    unlock();
}
static int namecode(char *b, const char *code) { int n = strlen(my_name); memcpy(b, my_name, n + 1); int c = strlen(code); memcpy(b + n + 1, code, c); return n + 1 + c; }
static void beat(u32 now) {     /* alle 400 ms */
    char b[48]; int n;
    if (st == VN_HOST && vn_mode == 2) {      /* unseren Router fuer den Gast oeffnen, im eigenen WLAN melden */
        n = namecode(b, my_code); static int spray;
        if (npunch) { sendpk(&punch, PK_HELLO, b, n); int base = sceNetNtohs(punch.port);
            for (int k = 0; k < 64; k++) { int pt = base - 100 + (spray + k) % 1100; if (pt < 1024 || pt > 65535 || pt == base) continue; NetAddr t = punch; t.port = sceNetHtons(pt); sendpk(&t, PK_HELLO, b, n); } spray = (spray + 64) % 1100; }
        sendpk(&bcast, PK_HELLO, b, n);
    } else if (st == VN_HOST) sendpk(&bcast, PK_HELLO, my_name, strlen(my_name));
    else if (st == VN_JOIN && join_idx >= 0) {
        if (vn_mode == 2) { n = namecode(b, target); sendpk(&hosts[join_idx].a, PK_JOIN, b, n); sendpk(&bcast, PK_JOIN, b, n); }
        else sendpk(&hosts[join_idx].a, PK_JOIN, my_name, strlen(my_name));
    } else if (st == VN_CONN) {
        sendpk(&peer, PK_PING, 0, 0);
        if (now - last_seen > 12000) { st = VN_OFF; lost = 1; z_log("Netz: Verbindung verloren"); }
    }
}
static int net_thread(SceSize a, void *b) {
    (void)a; (void)b; u32 last = 0, diag = 0; static Pk p;
    for (;;) {
        for (int k = 0; k < 32; k++) {
            NetAddr from; int len; memset(&from, 0, sizeof from);
            if (vn_mode == 0) { if (sock < 0) break; SceUShort16 port; len = sizeof p; if (sceNetAdhocPdpRecv(sock, &from.mac, &port, &p, &len, 0, SCE_NET_ADHOC_F_NONBLOCK) < 0) break; }
            else { if (usock < 0) break; SceNetSockaddrIn q; unsigned int al = sizeof q; len = sceNetRecvfrom(usock, &p, sizeof p, SCE_NET_MSG_DONTWAIT, (SceNetSockaddr *)&q, &al); if (len <= 0) break;
                from.ip = q.sin_addr.s_addr; from.port = q.sin_port; if (stun_packet((uint8_t *)&p, len)) continue; }
            rx_count++; if (vn_mode == 2 && st != VN_CONN && nlog < 40) { nlog++; z_log("Netz: Paket Art %d von %08x:%u", len >= PKH ? p.type : -1, (unsigned)from.ip, sceNetNtohs(from.port)); }
            handle(&from, &p, len);
        }
        u32 now = plat_real_ms(); if (now - last > 400) { last = now; lock(); beat(now); unlock(); }
        if (st != VN_OFF && now - diag > (st == VN_CONN ? 30000 : 4000)) { diag = now; int as = -1; if (!vn_mode && adhoc_ok) sceNetCtlAdhocGetState(&as); z_log("Netz: Zustand %d, Ad-hoc %d, empfangen %d, gesendet %d (letzter Code %08x)", st, as, rx_count, tx_count, tx_last); }
        sceKernelDelayThread(2000);
    }
    return 0;
}
int plat_net_send(const void *b, int n) { if (st != VN_CONN) return -1; sendpk(&peer, PK_DATA, b, n); return n; }
void plat_side_send(int kind, const void *b, int n) { if (st == VN_CONN) sendpk(&peer, PK_SIDE + kind, b, n); }
int plat_net_recv(void *b, int max) { if (rqh == rqt) return 0; int n = rq[rqh % RQ].n; if (n > max) n = max; memcpy(b, rq[rqh % RQ].d, n); __sync_synchronize(); rqh++; return n; }
static void net_base(void) {
    if (inited) return; inited = 1;
    sceSysmoduleLoadModule(SCE_SYSMODULE_NET); int r = sceSysmoduleLoadModule(SCE_SYSMODULE_PSPNET_ADHOC); z_log("Netz: Ad-hoc-Modul %08x", r);
    static char mem[1024 * 1024]; SceNetInitParam ip; ip.memory = mem; ip.size = sizeof mem; ip.flags = 0; r = sceNetInit(&ip); z_log("Netz: sceNetInit %08x", r); r = sceNetCtlInit(); z_log("Netz: sceNetCtlInit %08x", r);
    my_node = (uint32_t)sceKernelGetSystemTimeWide() * 2654435761u ^ 0x5a17u;
    char n[SCE_SYSTEM_PARAM_USERNAME_MAXSIZE] = ""; sceAppUtilSystemParamGetString(SCE_SYSTEM_PARAM_ID_USERNAME, (SceChar8 *)n, sizeof n); snprintf(my_name, sizeof my_name, "%.20s", n[0] ? n : "Vita");
    mtx = sceKernelCreateMutex("zvit_net", 0, 0, 0); SceUID th = sceKernelCreateThread("zvit_net", net_thread, 0x10000100 - 5, 0x8000, 0, 0, 0); if (th >= 0) sceKernelStartThread(th, 0, 0);
}
static void dlgframe(void) { glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
/* Netzwerkdialog des Systems: Ad-hoc-Gruppe gruenden (1), beitreten (0), verbinden (2) */
static int adhoc_dialog(int create) {
    static SceNetCheckDialogParam dp; static SceNetAdhocctlGroupName grp; sceNetCheckDialogParamInit(&dp); memset(&grp, 0, sizeof grp); dp.groupName = &grp;
    memcpy(dp.npCommunicationId.data, ADHOC_ID, 9); dp.npCommunicationId.term = 0; dp.npCommunicationId.num = 0;
    dp.mode = create == 2 ? SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CONN : create ? SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_CREATE : SCE_NETCHECK_DIALOG_MODE_PSP_ADHOC_JOIN; dp.timeoutUs = create == 1 ? 0 : 60 * 1000 * 1000;
    int ok = 0, r = sceNetCheckDialogInit(&dp); z_log("Netz: Ad-hoc-Dialog %d: %08x", create, r);
    if (r >= 0) { while (sceNetCheckDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) dlgframe(); SceNetCheckDialogResult res; memset(&res, 0, sizeof res); r = sceNetCheckDialogGetResult(&res); z_log("Netz: Ergebnis %d (%08x)", res.result, r); ok = r >= 0 && res.result == SCE_COMMON_DIALOG_RESULT_OK; sceNetCheckDialogTerm(); }
    return ok;
}
static int adhoc_up(int create) {
    if (adhoc_ok) return 1; if (usock >= 0) { int u = usock; usock = -1; sceNetSocketClose(u); wlan_ok = 0; }      /* ein Funkteil, eine Aufgabe */
    int r = sceNetAdhocInit(); z_log("Netz: sceNetAdhocInit %08x", r); SceNetAdhocctlAdhocId id; memset(&id, 0, sizeof id); id.type = SCE_NET_ADHOCCTL_ADHOCTYPE_RESERVED; memcpy(id.data, ADHOC_ID, 9);
    r = sceNetAdhocctlInit(&id); z_log("Netz: sceNetAdhocctlInit %08x", r); if (r < 0 && (unsigned)r != 0x80410B07u) return 0;
    if (!adhoc_dialog(create)) { z_log("Netz: zweiter Versuch"); if (!adhoc_dialog(2)) return 0; }
    r = sceNetAdhocctlGetEtherAddr(&me_mac); sock = sceNetAdhocPdpCreate(&me_mac, NET_PORT, 0x8000, 0); z_log("Netz: Adresse %08x, PDP %08x", r, sock); if (sock < 0) return 0; adhoc_ok = 1; return 1;
}
static int wlan_up(void) {
    if (wlan_ok) return 1; if (adhoc_ok) { int s = sock; sock = -1; sceNetAdhocPdpDelete(s, 0); sceNetCtlAdhocDisconnect(); adhoc_ok = 0; }
    int s = 0, r = sceNetCtlInetGetState(&s); z_log("Netz: WLAN-Status %d (%08x)", s, r); if (s != SCE_NETCTL_STATE_CONNECTED) return 0;
    int u = sceNetSocket("zvit_udp", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0); if (u < 0) return 0; int one = 1; sceNetSetsockopt(u, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &one, sizeof one); sceNetSetsockopt(u, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &one, sizeof one);
    SceNetSockaddrIn a; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = sceNetHtons(NET_PORT); a.sin_addr.s_addr = SCE_NET_INADDR_ANY; r = sceNetBind(u, (SceNetSockaddr *)&a, sizeof a); z_log("Netz: UDP %08x, bind %08x", u, r); if (r < 0) { sceNetSocketClose(u); return 0; }
    usock = u; wlan_ok = 1; return 1;
}
static uint32_t resolve(const char *h)
{
    SceNetInAddr a; a.s_addr = 0;
    if (sceNetInetPton(SCE_NET_AF_INET, h, &a) == 1) return a.s_addr;
    int rid = sceNetResolverCreate("zvit_dns", NULL, 0); if (rid < 0) return 0;
    int r = sceNetResolverStartNtoa(rid, h, &a, 0, 0, 0);
    sceNetResolverDestroy(rid);
    return r < 0 ? 0 : a.s_addr;
}
static int stun_query(void)
{
    static const struct { const char *h; int p; } srv[] = { { "stun.l.google.com", 19302 }, { "stun1.l.google.com", 19302 }, { "stun.cloudflare.com", 3478 }, { "stun.nextcloud.com", 3478 } };
    stun_got = 0;
    for (unsigned s = 0; s < sizeof srv / sizeof srv[0]; s++) {
        uint32_t ip = resolve(srv[s].h);
        z_log("Netz: STUN %s -> %08x", srv[s].h, (unsigned)ip);
        if (!ip) continue;
        uint8_t q[20] = { 0x00, 0x01, 0x00, 0x00, 0x21, 0x12, 0xA4, 0x42 };
        for (int i = 8; i < 20; i++) q[i] = (uint8_t)(plat_real_ms() * (i + 7) * 2654435761u >> 24);
        SceNetSockaddrIn a; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = sceNetHtons(srv[s].p); a.sin_addr.s_addr = ip;
        for (int k = 0; k < 4 && !stun_got; k++) {
            sceNetSendto(usock, q, sizeof q, 0, (SceNetSockaddr *)&a, sizeof a);
            for (int w = 0; w < 50 && !stun_got; w++) sceKernelDelayThread(10000);
        }
        if (stun_got) {
            z_log("Netz: STUN oeffentliche Adresse %u.%u.%u.%u:%u", ((uint8_t *)&pub_ip)[0], ((uint8_t *)&pub_ip)[1], ((uint8_t *)&pub_ip)[2], ((uint8_t *)&pub_ip)[3], sceNetNtohs(pub_port));
            // ask a second server: a different port means the NAT changes ports per destination
            nat_sym = 0;
            uint32_t ip0 = pub_ip; uint16_t p0 = pub_port;
            for (unsigned s2 = s + 1; s2 < sizeof srv / sizeof srv[0]; s2++) {
                uint32_t ip2 = resolve(srv[s2].h); if (!ip2 || ip2 == ip) continue;
                stun_got = 0; a.sin_port = sceNetHtons(srv[s2].p); a.sin_addr.s_addr = ip2;
                for (int k = 0; k < 3 && !stun_got; k++) { sceNetSendto(usock, q, sizeof q, 0, (SceNetSockaddr *)&a, sizeof a); for (int w = 0; w < 40 && !stun_got; w++) sceKernelDelayThread(10000); }
                if (stun_got) { nat_sym = pub_port != p0; z_log("Netz: NAT-Test Port %u -> %s", sceNetNtohs(pub_port), nat_sym ? "wechselnd (Mobilfunk/Provider-NAT)" : "gleich (gut)"); }
                break;
            }
            pub_ip = ip0; pub_port = p0; stun_got = 1;
            return 1;
        }
    }
    z_log("Netz: STUN ohne Antwort");
    return 0;
}
// --- tiny HTTP / UPnP client ---
static int tcp_req(uint32_t ip, int port, const char *req, int rl, char *out, int max)
{
    int s = sceNetSocket("zvit_http", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0); if (s < 0) return -1;
    int to = 2500000; sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &to, sizeof to); sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &to, sizeof to);
    SceNetSockaddrIn a; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = sceNetHtons(port); a.sin_addr.s_addr = ip;
    if (sceNetConnect(s, (SceNetSockaddr *)&a, sizeof a) < 0) { sceNetSocketClose(s); return -1; }
    for (int o = 0; o < rl;) { int w = sceNetSend(s, req + o, rl - o, 0); if (w <= 0) { sceNetSocketClose(s); return -1; } o += w; }
    int n = 0;
    while (n < max - 1) { int r = sceNetRecv(s, out + n, max - 1 - n, 0); if (r <= 0) break; n += r; }
    out[n] = 0; sceNetSocketClose(s);
    return n;
}
static int parse_url(const char *u, uint32_t *ip, int *port, char *path, int pm)
{
    if (strncmp(u, "http://", 7)) return 0;
    u += 7; char host[64]; int i = 0;
    while (*u && *u != ':' && *u != '/' && i < 63) host[i++] = *u++;
    host[i] = 0; *port = 80;
    if (*u == ':') { *port = atoi(u + 1); while (*u && *u != '/') u++; }
    snprintf(path, pm, "%s", *u ? u : "/");
    *ip = resolve(host);
    return *ip != 0;
}
static char upnp_ctl[160], upnp_st[80]; static uint32_t upnp_ip; static int upnp_port;
static int soap(const char *action, const char *args, char *out, int max)
{
    static char body[1400], req[2048];
    int bl = snprintf(body, sizeof body, "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>", action, upnp_st, args, action);
    int rl = snprintf(req, sizeof req, "POST %s HTTP/1.1\r\nHost: %u.%u.%u.%u:%d\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"%s#%s\"\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
                      upnp_ctl, ((uint8_t *)&upnp_ip)[0], ((uint8_t *)&upnp_ip)[1], ((uint8_t *)&upnp_ip)[2], ((uint8_t *)&upnp_ip)[3], upnp_port, upnp_st, action, bl, body);
    int n = tcp_req(upnp_ip, upnp_port, req, rl, out, max);
    return n > 12 && !strncmp(out + 9, "200", 3);
}
static int upnp_open(void)
{
    if (!lan_ip) return 0;
    int s = sceNetSocket("zvit_ssdp", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0); if (s < 0) return 0;
    int to = 1200000; sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &to, sizeof to);
    SceNetSockaddrIn a; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = sceNetHtons(1900); sceNetInetPton(SCE_NET_AF_INET, "239.255.255.250", &a.sin_addr);
    static const char *sts[2] = { "urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:service:WANIPConnection:1" };
    char loc[200] = "";
    for (int round = 0; round < 2 && !loc[0]; round++) {
        for (int k = 0; k < 2; k++) {
            char m[256]; int ml = snprintf(m, sizeof m, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: %s\r\n\r\n", sts[k]);
            sceNetSendto(s, m, ml, 0, (SceNetSockaddr *)&a, sizeof a);
        }
        for (int k = 0; k < 4 && !loc[0]; k++) {
            char b[1024]; SceNetSockaddrIn f; unsigned int fl = sizeof f;
            int n = sceNetRecvfrom(s, b, sizeof b - 1, 0, (SceNetSockaddr *)&f, &fl); if (n <= 0) break;
            b[n] = 0;
            for (char *p = b; *p; p++) if (!strncasecmp(p, "\nLOCATION:", 10)) { p += 10; while (*p == ' ') p++; int i = 0; while (*p && *p != '\r' && *p != '\n' && i < 199) loc[i++] = *p++; loc[i] = 0; break; }
        }
    }
    sceNetSocketClose(s);
    z_log("Netz: UPnP Router %s", loc[0] ? loc : "nicht gefunden");
    if (!loc[0]) return 0;
    char path[160]; if (!parse_url(loc, &upnp_ip, &upnp_port, path, sizeof path)) return 0;
    static char buf[24000], req[512];
    int rl = snprintf(req, sizeof req, "GET %s HTTP/1.1\r\nHost: %u.%u.%u.%u:%d\r\nConnection: close\r\n\r\n", path, ((uint8_t *)&upnp_ip)[0], ((uint8_t *)&upnp_ip)[1], ((uint8_t *)&upnp_ip)[2], ((uint8_t *)&upnp_ip)[3], upnp_port);
    if (tcp_req(upnp_ip, upnp_port, req, rl, buf, sizeof buf) <= 0) return 0;
    const char *svc[3] = { "urn:schemas-upnp-org:service:WANIPConnection:2", "urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1" };
    upnp_ctl[0] = 0;
    for (int k = 0; k < 3 && !upnp_ctl[0]; k++) {
        char *p = strstr(buf, svc[k]); if (!p) continue;
        char *c = strstr(p, "<controlURL>"); if (!c) continue;
        c += 12; char *e = strstr(c, "</controlURL>"); if (!e) continue;
        snprintf(upnp_st, sizeof upnp_st, "%s", svc[k]);
        if (!strncmp(c, "http://", 7)) { uint32_t ip2; int p2; char pa[160]; snprintf(pa, sizeof pa, "%.*s", (int)(e - c), c); if (parse_url(pa, &ip2, &p2, upnp_ctl, sizeof upnp_ctl)) { upnp_ip = ip2; upnp_port = p2; } }
        else snprintf(upnp_ctl, sizeof upnp_ctl, "%s%.*s", *c == '/' ? "" : "/", (int)(e - c), c);
    }
    z_log("Netz: UPnP Dienst %s %s", upnp_st, upnp_ctl[0] ? upnp_ctl : "fehlt");
    if (!upnp_ctl[0]) return 0;
    char lip[16]; sceNetInetNtop(SCE_NET_AF_INET, &lan_ip, lip, sizeof lip);
    for (int tries = 0; tries < 6; tries++) {
        int ep = NET_PORT + tries / 2, lease = (tries & 1) ? 0 : 7200;
        char args[600];
        snprintf(args, sizeof args, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol><NewInternalPort>%d</NewInternalPort><NewInternalClient>%s</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>Z-Vita</NewPortMappingDescription><NewLeaseDuration>%d</NewLeaseDuration>", ep, NET_PORT, lip, lease);
        if (soap("AddPortMapping", args, buf, sizeof buf)) { ext_port = ep; z_log("Netz: UPnP Port %d offen (Lease %d)", ep, lease); break; }
        { char *ec = strstr(buf, "<errorCode>"); char *ed = strstr(buf, "<errorDescription>");
          z_log("Netz: UPnP AddPortMapping %d abgelehnt (Fehler %.4s %.40s)", ep, ec ? ec + 11 : "?", ed ? ed + 18 : ""); }
        if (strstr(buf, "<errorCode>606</errorCode>")) break;   // not authorised: Fritz!Box "allow automatic port sharing" is off
    }
    if (!ext_port) return 0;
    if (soap("GetExternalIPAddress", "", buf, sizeof buf)) {
        char *p = strstr(buf, "<NewExternalIPAddress>");
        if (p) { p += 22; char ipt[20]; int i = 0; while (*p && *p != '<' && i < 19) ipt[i++] = *p++; ipt[i] = 0;
                 uint32_t eip = 0; sceNetInetPton(SCE_NET_AF_INET, ipt, &eip);
                 z_log("Netz: UPnP externe IP %s", ipt);
                 if (stun_got && eip != pub_ip) { z_log("Netz: UPnP-IP ungleich STUN-IP (Provider-NAT) - Port nicht erreichbar"); ext_port = 0; return 0; }
                 if (!stun_got && eip) pub_ip = eip; }
    }
    return 1;
}
// --- codes: IP + port + flag, 11 characters ---
static const char B32[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
static int code_ck(uint64_t v) { v ^= v >> 13; v *= 0x9E3779B97F4A7C15ull; return (int)(v >> 58); }
static void code_make(uint32_t ip, uint16_t port_n, int open, char *out)
{
    const uint8_t *b = (const uint8_t *)&ip; uint16_t pt = sceNetNtohs(port_n);
    uint64_t v = ((uint64_t)b[0] << 41) | ((uint64_t)b[1] << 33) | ((uint64_t)b[2] << 25) | ((uint64_t)b[3] << 17) | ((uint64_t)pt << 1) | (open & 1);
    uint64_t w = (v << 6) | code_ck(v);
    int o = 0;
    for (int i = 0; i < 11; i++) { if (i == 4 || i == 8) out[o++] = '-'; out[o++] = B32[(w >> (50 - 5 * i)) & 31]; }
    out[o] = 0;
}
static int code_read(const char *in, NetAddr *a, int *open)
{
    uint64_t w = 0; int n = 0;
    for (; *in; in++) {
        char c = *in; if (c >= 'a' && c <= 'z') c -= 32;
        if (c == '0') c = 'O'; if (c == '1') c = 'I';
        const char *p = strchr(B32, c); if (!p || !c) { if (c == 'O' || c == 'I') return 0; continue; }
        w = (w << 5) | (uint64_t)(p - B32); n++;
    }
    if (n != 11) return 0;
    uint64_t v = w >> 6; if ((int)(w & 63) != code_ck(v)) return 0;
    uint8_t b[4] = { (uint8_t)(v >> 41), (uint8_t)(v >> 33), (uint8_t)(v >> 25), (uint8_t)(v >> 17) };
    memset(a, 0, sizeof *a); memcpy(&a->ip, b, 4); a->port = sceNetHtons((uint16_t)(v >> 1)); *open = (int)(v & 1);
    return a->ip != 0 && a->port != 0;
}

/* Bildschirmtastatur */
static int ime(const char *title, char *out, int max) {
    static SceWChar16 t16[64], in16[32], b16[32]; int i = 0, ok = 0; for (; title[i] && i < 63; i++) t16[i] = (unsigned char)title[i]; t16[i] = 0; memset(in16, 0, sizeof in16); memset(b16, 0, sizeof b16);
    SceImeDialogParam p; sceImeDialogParamInit(&p); p.supportedLanguages = SCE_IME_LANGUAGE_ENGLISH; p.languagesForced = SCE_TRUE; p.type = SCE_IME_TYPE_BASIC_LATIN; p.option = SCE_IME_OPTION_NO_ASSISTANCE; p.title = t16; p.maxTextLength = 20; p.initialText = in16; p.inputTextBuffer = b16;
    int r = sceImeDialogInit(&p); if (r < 0) { z_log("Netz: Tastatur %08x", r); return 0; }
    while (sceImeDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED) dlgframe();
    SceImeDialogResult res; memset(&res, 0, sizeof res); sceImeDialogGetResult(&res); ok = res.button == SCE_IME_DIALOG_BUTTON_ENTER; sceImeDialogTerm(); if (!ok) return 0;
    int o = 0; for (i = 0; b16[i] && o < max - 1; i++) out[o++] = b16[i] < 128 ? (char)b16[i] : '?'; out[o] = 0; return o > 0;
}
static int prepared;
static int inet_up(void) {
    if (!wlan_up()) return 0; memset(&bcast, 0, sizeof bcast); bcast.ip = SCE_NET_INADDR_BROADCAST; if (prepared && my_code[0]) return 1;
    SceNetCtlInfo info; lan_ip = 0; if (sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_IP_ADDRESS, &info) >= 0) sceNetInetPton(SCE_NET_AF_INET, info.ip_address, &lan_ip);
    port_open = ext_port = 0; int sg = stun_query(); if (upnp_open()) port_open = 1; if (!sg && !port_open) { z_log("Netz: keine oeffentliche Adresse"); return 0; }
    code_make(pub_ip, port_open ? sceNetHtons(ext_port) : pub_port, port_open, my_code); z_log("Netz: Port %s", port_open ? "offen" : "zu"); prepared = 1; return 1;
}
static int up(int create) { net_base(); memset(&bcast, 0, sizeof bcast); if (vn_mode == 2) return inet_up(); if (!vn_mode) { memset(bcast.mac.data, 0xff, 6); return adhoc_up(create); } bcast.ip = SCE_NET_INADDR_BROADCAST; return wlan_up(); }
int vn_state(void) { return st; } int vn_is_host(void) { return is_host; } int vn_lost(void) { return lost; } const char *vn_peer(void) { return peer_name; }
const char *vn_code(void) { return vn_mode == 2 ? my_code : ""; } int vn_port_open(void) { return port_open; } int vn_nat_sym(void) { return nat_sym; }
int vn_hosts(void) { if (!inited) return 0; lock(); u32 now = plat_real_ms(); int k = 0; for (int i = 0; i < nhosts; i++) if (now - hosts[i].seen < 3000 || st == VN_JOIN) hosts[k++] = hosts[i]; nhosts = k; unlock(); return k; }
const char *vn_host_name(int i) { return i >= 0 && i < nhosts ? hosts[i].name : ""; }
int vn_prepare(void) { return up(0); }
int vn_host(void) { if (!up(1)) return 0; lock(); is_host = 1; lost = 0; npunch = nlog = 0; st = VN_HOST; unlock(); return 1; }
int vn_search(void) { if (!up(0)) return 0; lock(); is_host = 0; lost = 0; nhosts = nlog = 0; join_idx = -1; st = vn_mode == 2 ? VN_OFF : VN_SEARCH; unlock(); return 1; }
void vn_join(int i) { lock(); if (i >= 0 && i < nhosts) { join_idx = i; st = VN_JOIN; } unlock(); }
/* Code eingeben: als Gast = Code des Hosts (beitreten), als Host = Code des Gastes (Router oeffnen). 1 gut, 0 abgebrochen, -1 falsch */
int vn_enter_code(void) {
    char c[24]; NetAddr a; int open; if (!ime(is_host && st == VN_HOST ? "Code des Mitspielers / player code" : "Code des Hosts / host code", c, sizeof c)) return 0; if (!code_read(c, &a, &open)) return -1;
    lock(); if (st == VN_HOST) { punch = a; npunch = 1; } else { code_make(a.ip, a.port, open, target); hosts[0].a = a; snprintf(hosts[0].name, sizeof hosts[0].name, "%s", target); hosts[0].seen = plat_real_ms(); nhosts = 1; join_idx = 0; is_host = 0; lost = 0; st = VN_JOIN; } unlock(); return 1;
}
void vn_stop(void) {
    if (!inited) return; lock(); if (st == VN_CONN) for (int k = 0; k < 3; k++) sendpk(&peer, PK_BYE, 0, 0); st = VN_OFF; lost = 0; join_idx = -1; nhosts = 0; unlock();
    if (adhoc_ok) { sceKernelDelayThread(50000); int s = sock; sock = -1; sceKernelDelayThread(5000); sceNetAdhocPdpDelete(s, 0); sceNetCtlAdhocDisconnect(); adhoc_ok = 0; }
}
