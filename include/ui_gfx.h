#ifndef UI_GFX_H
#define UI_GFX_H

#include <stdint.h>
#include <tiny3d.h>

#define SCREEN_W 848.0f
#define SCREEN_H 512.0f

static inline u32 ui_rgba(u8 r, u8 g, u8 b, u8 a) {
    return ((u32)r << 24) | ((u32)g << 16) | ((u32)b << 8) | (u32)a;
}

static inline u32 ui_with_alpha(u32 rgba, float alpha_mul) {
    u8 a = (u8)(rgba & 0xFF);
    int na = (int)((float)a * alpha_mul);
    if (na < 0) na = 0;
    if (na > 255) na = 255;
    return (rgba & 0xFFFFFF00u) | (u32)na;
}

static inline u32 ui_lerp_color(u32 c0, u32 c1, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    u8 r = (u8)((float)((c0 >> 24) & 0xFF) + ((float)((c1 >> 24) & 0xFF) - (float)((c0 >> 24) & 0xFF)) * t);
    u8 g = (u8)((float)((c0 >> 16) & 0xFF) + ((float)((c1 >> 16) & 0xFF) - (float)((c0 >> 16) & 0xFF)) * t);
    u8 b = (u8)((float)((c0 >> 8)  & 0xFF) + ((float)((c1 >> 8)  & 0xFF) - (float)((c0 >> 8)  & 0xFF)) * t);
    u8 a = (u8)((float)(c0 & 0xFF)         + ((float)(c1 & 0xFF)         - (float)(c0 & 0xFF))         * t);
    return ui_rgba(r, g, b, a);
}

static inline float ui_lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline float ui_clamp(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

int  ui_init(void);
void ui_begin_frame(u32 clear_color);
void ui_end_frame(void);

void ui_draw_rect(float x, float y, float w, float h, u32 color);
void ui_draw_rect_grad_v(float x, float y, float w, float h, u32 top_col, u32 bot_col);
void ui_draw_rect_grad_h(float x, float y, float w, float h, u32 left_col, u32 right_col);
void ui_draw_line(float x0, float y0, float x1, float y1, u32 color);
void ui_draw_tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 color);

void ui_draw_circle(float cx, float cy, float r, u32 color, int segs);
void ui_draw_circle_outline(float cx, float cy, float r, u32 color, int segs);
void ui_draw_glow(float cx, float cy, float r, u32 center_col, int segs);

void ui_draw_rounded_rect(float x, float y, float w, float h, float r, u32 color);
void ui_draw_rounded_border(float x, float y, float w, float h, float r, u32 color);

/* PlayStation 3 Monochrome Luxury Theme Primitives */
void ui_draw_xmb_waves(float time_s);
void ui_draw_mono_card(float x, float y, float w, float h, float r, int focused);
void ui_draw_glow_box(float x, float y, float w, float h, float r, float intensity);
void ui_draw_radio(float cx, float cy, float r, int selected, int focused);
void ui_draw_switch(float x, float y, float w, float h, float anim_t, u32 on_col);
void ui_draw_progress_bar(float x, float y, float w, float h, float progress, u32 bg_col, u32 fill_left, u32 fill_right);
void ui_draw_sparkline(float x, float y, float w, float h, const float *samples, int count, float min_v, float max_v, u32 line_col, u32 fill_top_col);

/* Crisp Vector Icons */
void ui_draw_crown_logo(float cx, float cy, float size, float alpha);
void ui_draw_ps_emblem(float cx, float cy, float size, u32 col);
void ui_draw_icon_gauge(float cx, float cy, float r, u32 col);
void ui_draw_icon_gear(float cx, float cy, float r, u32 col);
void ui_draw_icon_bars(float cx, float cy, float r, u32 col);
void ui_draw_icon_info(float cx, float cy, float r, u32 col);
void ui_draw_icon_exit(float cx, float cy, float r, u32 col);
void ui_draw_icon_pulse(float cx, float cy, float r, u32 col);
void ui_draw_icon_sliders(float cx, float cy, float r, u32 col);
void ui_draw_icon_bolt(float cx, float cy, float r, u32 col);
void ui_draw_icon_warn(float cx, float cy, float r, u32 col);
void ui_draw_icon_clock(float cx, float cy, float r, u32 col);
void ui_draw_arrow_h(float cx, float cy, float sz, int dir, u32 col);
void ui_draw_cross_badge(float cx, float cy, float r, u32 bg_col, u32 fg_col);

float ui_measure_text(const char *text, float scale);
void  ui_draw_text(float x, float y, float scale, u32 color, const char *text);
void  ui_draw_text_centered(float cx, float y, float scale, u32 color, const char *text);
void  ui_draw_text_right(float rx, float y, float scale, u32 color, const char *text);

#endif
