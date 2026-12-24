/* Eigene Zusaetze: Einstellungen, Eingabe, Vita-Menue, Medaillen */
#ifndef Z_PORT_H
#define Z_PORT_H
#include "z_host.h"
enum { K_X, K_O, K_SQ, K_TR, K_L, K_R, K_SEL, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT };   /* Vita-Tasten */
enum { AC_NONE, AC_LEFT, AC_RIGHT, AC_ZOOMIN, AC_ZOOMOUT, AC_ZOOM, AC_UI, AC_PAUSE, AC_MENU, AC_SLOW, AC_KEEP, AC_ROB, AC_VEH, AC_GUN, AC_BLD, AC_ALARM, AC_CHAT, AC_MIC, AC_TALK, NAC };
typedef struct { int keep, skipintro, cspeed, rstick, dpad, swap, mus, sfx, voice, lang, key[8]; } ZCfg;
extern ZCfg zcfg; void z_cfg_default(int keys, int rest); void z_cfg_save(void); void z_port_init(void); int z_desel_click(int down, int btn, int x, int y);
typedef struct { u32 b; float lx, ly, rx, ry; int touch, tx, ty; } ZPad;      /* Sticks -1..1, Touch in Z_VW x Z_VH */
void plat_pad(ZPad *p);          /* aktueller Zustand */
void plat_present(void);         /* Bild zeigen (ohne Zeiger) */
/* Eingabe (z_input.c) */
extern float z_cx, z_cy; extern int z_showc, z_keep_held; void z_input(const ZPad *p, float dt); void z_input_release(void); int z_ev_pop(ZEvent *e); void z_input_mute(void);
extern u32 z_hold;             /* Klick wartet auf Verarbeitung: keine weiteren Ereignisse */
/* Vita-Menue (z_menu.c) */
extern int z_want_menu, z_in_main, z_paused; void z_menu_run(int inlevel); void z_overlay(void); void z_vita_button(float x, float y, float w, float h); int z_de(void);
void z_medal_frame(int inlevel); void z_medal_order(void); void z_medal_end(int won, int level);
void z_ui_press(int k); int z_ui_can(void);
/* Zeichnen ohne Aufzeichnung (z_gl.c) */
void z_ovl_begin(void); void z_ovl_end(void); void z_ui_blend(int on); void z_ui_tex(u32 id, int tw, int th, float sx, float sy, float sw, float sh, float x, float y, float w, float h);
int z_main_click(int x, int y);      /* eigener Knopf im Hauptmenue */ void z_ui_color(float r, float g, float b, float a);
#endif
