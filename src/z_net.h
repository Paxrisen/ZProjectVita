/* Mehrspieler */
#ifndef Z_NET_H
#define Z_NET_H
#include "z_port.h"
/* Verbindung (z_vnet.c auf der Vita, plat_linux.c im Test) */
enum { VN_OFF, VN_HOST, VN_SEARCH, VN_JOIN, VN_CONN };
extern int vn_mode;                 /* 0 Ad-hoc, 1 WLAN, 2 Internet */
int vn_state(void); int vn_is_host(void); int vn_lost(void); const char *vn_peer(void); /* Name des Mitspielers */ const char *vn_code(void); int vn_port_open(void); int vn_nat_sym(void);
int vn_hosts(void); const char *vn_host_name(int i); int vn_prepare(void); int vn_host(void); int vn_search(void); void vn_join(int i); int vn_enter_code(void); void vn_stop(void);
int plat_net_send(const void *b, int n); int plat_net_recv(void *b, int max);     /* ein Datagramm zur Gegenstelle; Empfang: 0 = nichts da */
/* Spiel (z_net.c) */
extern int z_mp;                    /* 1: Mehrspielerpartie (oder ihre Lobby) laeuft */
void z_mp_start(void); void z_mp_frame(int inlevel); int z_mp_wait(void); int z_mp_lost(void); void z_mp_idle(void);
#endif
