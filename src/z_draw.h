/* Zeichenhilfen aus z_menu.c, Punkte 960x544; nur zwischen z_ovl_begin und z_ovl_end */
#ifndef Z_DRAW_H
#define Z_DRAW_H
#define font zd_font
#define box zd_box
#define frame zd_frame
#define button zd_button
#define width zd_width
#define text zd_text
#define right zd_right
#define panel zd_panel
void font(void); void box(float x, float y, float w, float h, u32 c, float a); void frame(float x, float y, float w, float h, u32 c, float a);
void button(float x, float y, float w, float h, int c, int down);      /* Knopf des Spiels: c 0 grau 1 rot 2 gruen */
float width(const char *s, float z); float text(float x, float y, float z, u32 c, const char *s); void right(float x, float y, float z, u32 c, const char *s);
void panel(float x, float y, float w, float h);                        /* Metallplatte mit Warnstreifen */
#define T(d, e) (z_de() ? (d) : (e))
#define OR 0xf08a1e
#define WH 0xffffff
#define YE 0xffd23c
#define GR 0xb8b8b4
#define GR2 0xf0f0ec
#define DK 0x14171b
#endif
