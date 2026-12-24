/* Text- und Sprachchat im Mehrspieler */
#ifndef Z_CHAT_H
#define Z_CHAT_H
#include "z_port.h"
enum { SD_CHAT = 1, SD_ACK, SD_VOICE };
void plat_side_send(int kind, const void *b, int n);       /* Paket neben dem Spielverkehr, darf verloren gehen */
void z_side_rx(int kind, const u8 *b, int n);              /* kommt aus dem Netzfaden */
int plat_mic(int on);                                      /* Mikrofon oeffnen/schliessen; 0 = keins */
void z_mic_in(const s16 *in, int n);                       /* 16 kHz mono, aus dem Mikrofonfaden */
void z_voice_mix(s16 *o, int fr);                          /* 44100 Hz stereo dazumischen, aus dem Tonfaden */
extern int z_kb_on, z_ovl_dirty; extern volatile int z_mic_on;
void z_chat_start(void); void z_chat_stop(void); void z_chat_tick(void); void z_chat_open(void); void z_chat_mic(int on);
int z_chat_active(void); void z_chat_draw(void); int z_chat_click(const ZEvent *e);
int z_kb_hit(float x, float y); void z_kb_input(u32 b, int touch, float x, float y);
#endif
