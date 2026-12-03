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

void ui_draw_circle(float cx, float cy, float r, u32 color, int segs);
void ui_draw_glow(float cx, float cy, float r, u32 center_col, int segs);

void ui_draw_rounded_rect(float x, float y, float w, float h, float r, u32 color);
void ui_draw_rounded_border(float x, float y, float w, float h, float r, u32 color);
void ui_draw_cyber_card(float x, float y, float w, float h, float r, u32 fill_col, u32 border_col, u32 accent_col, int active);

/* Cyber Telemetry Widgets */
void ui_draw_arc_band(float cx, float cy, float r_in, float r_out, float start_deg, float end_deg, u32 col_start, u32 col_end, int segs);
void ui_draw_radial_gauge(float cx, float cy, float radius, float frac, u32 accent_lo, u32 accent_hi, const char *value_str, const char *unit_str, const char *label_str);
void ui_draw_sparkline(float x, float y, float w, float h, const float *samples, int count, float min_v, float max_v, u32 line_col, u32 fill_top_col);
void ui_draw_hex_emblem(float cx, float cy, float r, float time_s);
void ui_draw_cyber_grid(float time_s);

void ui_draw_switch(float x, float y, float w, float h, float anim_t, u32 on_col);
void ui_draw_slider(float x, float y, float w, float h, float frac, u32 fill_left, u32 fill_right, int focused);
void ui_draw_progress_bar(float x, float y, float w, float h, float progress, u32 bg_col, u32 fill_left, u32 fill_right);

float ui_measure_text(const char *text, float scale);
void  ui_draw_text(float x, float y, float scale, u32 color, const char *text);
void  ui_draw_text_centered(float cx, float y, float scale, u32 color, const char *text);
void  ui_draw_text_right(float rx, float y, float scale, u32 color, const char *text);

#endif
