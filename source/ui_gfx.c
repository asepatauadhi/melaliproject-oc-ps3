#include "ui_gfx.h"
#include "font_atlas.h"

#include <math.h>
#include <string.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static u32 *g_font_tex_mem = NULL;
static u32  g_font_tex_off = 0;

int ui_init(void) {
    if (tiny3d_Init(1024 * 1024) < 0) {
        return -1;
    }

    u32 tex_bytes = FONT_ATLAS_W * FONT_ATLAS_H * 4;
    g_font_tex_mem = (u32 *)tiny3d_AllocTexture(tex_bytes);
    if (g_font_tex_mem) {
        u32 total = FONT_ATLAS_W * FONT_ATLAS_H;
        for (u32 i = 0; i < total; i++) {
            u32 a = (u32)g_font_alpha[i];
            g_font_tex_mem[i] = (a << 24) | 0x00FFFFFFu;
        }
        g_font_tex_off = tiny3d_TextureOffset(g_font_tex_mem);
    }

    return 0;
}

void ui_begin_frame(u32 clear_color) {
    tiny3d_Clear(clear_color, TINY3D_CLEAR_ALL);

    tiny3d_BlendFunc(
        1,
        TINY3D_BLEND_FUNC_SRC_RGB_SRC_ALPHA | TINY3D_BLEND_FUNC_SRC_ALPHA_SRC_ALPHA,
        TINY3D_BLEND_FUNC_DST_RGB_ONE_MINUS_SRC_ALPHA | TINY3D_BLEND_FUNC_DST_ALPHA_ZERO,
        TINY3D_BLEND_RGB_FUNC_ADD | TINY3D_BLEND_ALPHA_FUNC_ADD
    );

    tiny3d_Project2D();
}

void ui_end_frame(void) {
    tiny3d_Flip();
}

void ui_draw_rect(float x, float y, float w, float h, u32 color) {
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x,     y,     0.0f); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x + w, y,     0.0f); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x + w, y + h, 0.0f); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x,     y + h, 0.0f); tiny3d_VertexColor(color);
    tiny3d_End();
}

void ui_draw_rect_grad_v(float x, float y, float w, float h, u32 top_col, u32 bot_col) {
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x,     y,     0.0f); tiny3d_VertexColor(top_col);
    tiny3d_VertexPos(x + w, y,     0.0f); tiny3d_VertexColor(top_col);
    tiny3d_VertexPos(x + w, y + h, 0.0f); tiny3d_VertexColor(bot_col);
    tiny3d_VertexPos(x,     y + h, 0.0f); tiny3d_VertexColor(bot_col);
    tiny3d_End();
}

void ui_draw_rect_grad_h(float x, float y, float w, float h, u32 left_col, u32 right_col) {
    tiny3d_SetPolygon(TINY3D_QUADS);
    tiny3d_VertexPos(x,     y,     0.0f); tiny3d_VertexColor(left_col);
    tiny3d_VertexPos(x + w, y,     0.0f); tiny3d_VertexColor(right_col);
    tiny3d_VertexPos(x + w, y + h, 0.0f); tiny3d_VertexColor(right_col);
    tiny3d_VertexPos(x,     y + h, 0.0f); tiny3d_VertexColor(left_col);
    tiny3d_End();
}

void ui_draw_line(float x0, float y0, float x1, float y1, u32 color) {
    tiny3d_SetPolygon(TINY3D_LINES);
    tiny3d_VertexPos(x0, y0, 0.0f); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x1, y1, 0.0f); tiny3d_VertexColor(color);
    tiny3d_End();
}

void ui_draw_circle(float cx, float cy, float r, u32 color, int segs) {
    if (segs < 8) segs = 8;
    tiny3d_SetPolygon(TINY3D_TRIANGLE_FAN);
    tiny3d_VertexPos(cx, cy, 0.0f);
    tiny3d_VertexColor(color);
    for (int i = 0; i <= segs; i++) {
        float ang = (2.0f * (float)M_PI * (float)i) / (float)segs;
        tiny3d_VertexPos(cx + cosf(ang) * r, cy + sinf(ang) * r, 0.0f);
        tiny3d_VertexColor(color);
    }
    tiny3d_End();
}

void ui_draw_glow(float cx, float cy, float r, u32 center_col, int segs) {
    if (segs < 12) segs = 12;
    u32 edge_col = center_col & 0xFFFFFF00u;
    tiny3d_SetPolygon(TINY3D_TRIANGLE_FAN);
    tiny3d_VertexPos(cx, cy, 0.0f);
    tiny3d_VertexColor(center_col);
    for (int i = 0; i <= segs; i++) {
        float ang = (2.0f * (float)M_PI * (float)i) / (float)segs;
        tiny3d_VertexPos(cx + cosf(ang) * r, cy + sinf(ang) * r, 0.0f);
        tiny3d_VertexColor(edge_col);
    }
    tiny3d_End();
}

void ui_draw_rounded_rect(float x, float y, float w, float h, float r, u32 color) {
    if (r <= 0.5f) {
        ui_draw_rect(x, y, w, h, color);
        return;
    }
    if (r > w * 0.5f) r = w * 0.5f;
    if (r > h * 0.5f) r = h * 0.5f;

    const int segs = 6;
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;

    float corners[4][2] = {
        { x + w - r, y + r     },
        { x + w - r, y + h - r },
        { x + r,     y + h - r },
        { x + r,     y + r     }
    };
    float start_ang[4] = {
        -(float)M_PI * 0.5f,
        0.0f,
        (float)M_PI * 0.5f,
        (float)M_PI
    };

    tiny3d_SetPolygon(TINY3D_TRIANGLE_FAN);
    tiny3d_VertexPos(cx, cy, 0.0f);
    tiny3d_VertexColor(color);

    for (int c = 0; c < 4; c++) {
        for (int i = 0; i <= segs; i++) {
            float a = start_ang[c] + ((float)M_PI * 0.5f) * ((float)i / (float)segs);
            tiny3d_VertexPos(corners[c][0] + cosf(a) * r, corners[c][1] + sinf(a) * r, 0.0f);
            tiny3d_VertexColor(color);
        }
    }
    tiny3d_VertexPos(corners[0][0], corners[0][1] - r, 0.0f);
    tiny3d_VertexColor(color);
    tiny3d_End();
}

void ui_draw_rounded_border(float x, float y, float w, float h, float r, u32 color) {
    if (r > w * 0.5f) r = w * 0.5f;
    if (r > h * 0.5f) r = h * 0.5f;

    const int segs = 6;
    float corners[4][2] = {
        { x + w - r, y + r     },
        { x + w - r, y + h - r },
        { x + r,     y + h - r },
        { x + r,     y + r     }
    };
    float start_ang[4] = {
        -(float)M_PI * 0.5f,
        0.0f,
        (float)M_PI * 0.5f,
        (float)M_PI
    };

    tiny3d_SetPolygon(TINY3D_LINE_LOOP);
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i <= segs; i++) {
            float a = start_ang[c] + ((float)M_PI * 0.5f) * ((float)i / (float)segs);
            tiny3d_VertexPos(corners[c][0] + cosf(a) * r, corners[c][1] + sinf(a) * r, 0.0f);
            tiny3d_VertexColor(color);
        }
    }
    tiny3d_End();
}

void ui_draw_cyber_card(float x, float y, float w, float h, float r, u32 fill_col, u32 border_col, u32 accent_col, int active) {
    /* Drop shadow */
    ui_draw_rounded_rect(x + 2.0f, y + 4.0f, w, h, r, ui_rgba(0, 0, 0, 95));
    /* Dark Titanium surface */
    ui_draw_rounded_rect(x, y, w, h, r, fill_col);
    /* Subtle inner top specular shimmer */
    ui_draw_rect_grad_h(
        x + r, y + 1.0f, w - r * 2.0f, 1.5f,
        ui_with_alpha(accent_col, active ? 0.90f : 0.30f),
        ui_rgba(255, 255, 255, active ? 45 : 14)
    );
    /* Active left neon indicator strip */
    if (active) {
        ui_draw_rounded_rect(x + 2.0f, y + 8.0f, 3.5f, h - 16.0f, 2.0f, accent_col);
    }
    /* Crisp metallic border */
    ui_draw_rounded_border(x, y, w, h, r, active ? ui_with_alpha(accent_col, 0.85f) : border_col);
}

void ui_draw_arc_band(float cx, float cy, float r_in, float r_out, float start_deg, float end_deg, u32 col_start, u32 col_end, int segs) {
    if (segs < 4) segs = 4;
    if (end_deg <= start_deg) return;

    tiny3d_SetPolygon(TINY3D_QUADS);
    for (int i = 0; i < segs; i++) {
        float t0 = (float)i / (float)segs;
        float t1 = (float)(i + 1) / (float)segs;
        float a0 = (start_deg + (end_deg - start_deg) * t0) * ((float)M_PI / 180.0f);
        float a1 = (start_deg + (end_deg - start_deg) * t1) * ((float)M_PI / 180.0f);

        u32 c0 = ui_lerp_color(col_start, col_end, t0);
        u32 c1 = ui_lerp_color(col_start, col_end, t1);

        float cos0 = cosf(a0), sin0 = sinf(a0);
        float cos1 = cosf(a1), sin1 = sinf(a1);

        tiny3d_VertexPos(cx + cos0 * r_in,  cy + sin0 * r_in,  0.0f); tiny3d_VertexColor(c0);
        tiny3d_VertexPos(cx + cos0 * r_out, cy + sin0 * r_out, 0.0f); tiny3d_VertexColor(c0);
        tiny3d_VertexPos(cx + cos1 * r_out, cy + sin1 * r_out, 0.0f); tiny3d_VertexColor(c1);
        tiny3d_VertexPos(cx + cos1 * r_in,  cy + sin1 * r_in,  0.0f); tiny3d_VertexColor(c1);
    }
    tiny3d_End();
}

void ui_draw_radial_gauge(float cx, float cy, float radius, float frac, u32 accent_lo, u32 accent_hi, const char *value_str, const char *unit_str, const char *label_str) {
    frac = ui_clamp(frac, 0.0f, 1.0f);

    /* Soft ambient bloom behind gauge */
    ui_draw_glow(cx, cy, radius * 1.18f, ui_with_alpha(accent_hi, 0.16f), 20);

    /* Dark recessed dial plate */
    ui_draw_circle(cx, cy, radius * 0.80f, ui_rgba(11, 15, 24, 235), 24);

    /* 270 degree track: 135 deg -> 405 deg */
    float track_start = 135.0f;
    float track_end   = 405.0f;
    float r_in  = radius * 0.80f;
    float r_out = radius * 0.96f;

    ui_draw_arc_band(cx, cy, r_in, r_out, track_start, track_end,
                     ui_rgba(32, 42, 62, 185), ui_rgba(32, 42, 62, 185), 24);

    /* Active filled telemetry band */
    if (frac > 0.01f) {
        float fill_end = track_start + (track_end - track_start) * frac;
        ui_draw_arc_band(cx, cy, r_in, r_out, track_start, fill_end, accent_lo, accent_hi, 24);

        /* Glowing tip marker */
        float tip_rad = fill_end * ((float)M_PI / 180.0f);
        float tip_r = (r_in + r_out) * 0.5f;
        float tx = cx + cosf(tip_rad) * tip_r;
        float ty = cy + sinf(tip_rad) * tip_r;
        ui_draw_glow(tx, ty, 9.0f, ui_with_alpha(accent_hi, 0.65f), 12);
        ui_draw_circle(tx, ty, 3.2f, ui_rgba(255, 255, 255, 255), 10);
    }

    /* Subtle calibration tick marks inside ring */
    for (int i = 0; i <= 10; i++) {
        float deg = track_start + ((track_end - track_start) * (float)i) / 10.0f;
        float rad = deg * ((float)M_PI / 180.0f);
        float t0 = radius * 0.71f;
        float t1 = radius * 0.77f;
        u32 tc = ((float)i / 10.0f <= frac) ? ui_with_alpha(accent_hi, 0.75f) : ui_rgba(95, 110, 140, 90);
        ui_draw_line(cx + cosf(rad) * t0, cy + sinf(rad) * t0,
                     cx + cosf(rad) * t1, cy + sinf(rad) * t1, tc);
    }

    /* Center numeric readout */
    if (value_str) {
        ui_draw_text_centered(cx, cy - 15.0f, 0.96f, ui_rgba(255, 255, 255, 255), value_str);
    }
    if (unit_str) {
        ui_draw_text_centered(cx, cy + 10.0f, 0.48f, accent_hi, unit_str);
    }
    if (label_str) {
        ui_draw_text_centered(cx, cy + radius * 0.78f, 0.48f, ui_rgba(166, 182, 208, 240), label_str);
    }
}

void ui_draw_sparkline(float x, float y, float w, float h, const float *samples, int count, float min_v, float max_v, u32 line_col, u32 fill_top_col) {
    if (!samples || count < 2 || max_v <= min_v) return;

    float dx = w / (float)(count - 1);
    float inv_span = 1.0f / (max_v - min_v);
    u32 fill_bot_col = fill_top_col & 0xFFFFFF00u;

    /* Translucent gradient area under curve */
    tiny3d_SetPolygon(TINY3D_QUADS);
    for (int i = 0; i < count - 1; i++) {
        float n0 = ui_clamp((samples[i]     - min_v) * inv_span, 0.0f, 1.0f);
        float n1 = ui_clamp((samples[i + 1] - min_v) * inv_span, 0.0f, 1.0f);
        float x0 = x + dx * (float)i;
        float x1 = x + dx * (float)(i + 1);
        float y0 = y + h - n0 * h;
        float y1 = y + h - n1 * h;

        tiny3d_VertexPos(x0, y0,    0.0f); tiny3d_VertexColor(fill_top_col);
        tiny3d_VertexPos(x1, y1,    0.0f); tiny3d_VertexColor(fill_top_col);
        tiny3d_VertexPos(x1, y + h, 0.0f); tiny3d_VertexColor(fill_bot_col);
        tiny3d_VertexPos(x0, y + h, 0.0f); tiny3d_VertexColor(fill_bot_col);
    }
    tiny3d_End();

    /* Crisp neon line trace */
    tiny3d_SetPolygon(TINY3D_LINES);
    for (int i = 0; i < count - 1; i++) {
        float n0 = ui_clamp((samples[i]     - min_v) * inv_span, 0.0f, 1.0f);
        float n1 = ui_clamp((samples[i + 1] - min_v) * inv_span, 0.0f, 1.0f);
        float x0 = x + dx * (float)i;
        float x1 = x + dx * (float)(i + 1);
        float y0 = y + h - n0 * h;
        float y1 = y + h - n1 * h;

        tiny3d_VertexPos(x0, y0, 0.0f); tiny3d_VertexColor(line_col);
        tiny3d_VertexPos(x1, y1, 0.0f); tiny3d_VertexColor(line_col);
    }
    tiny3d_End();

    /* Live endpoint beacon */
    float n_last = ui_clamp((samples[count - 1] - min_v) * inv_span, 0.0f, 1.0f);
    float lx = x + w;
    float ly = y + h - n_last * h;
    ui_draw_glow(lx, ly, 8.0f, ui_with_alpha(line_col, 0.65f), 10);
    ui_draw_circle(lx, ly, 2.5f, ui_rgba(255, 255, 255, 255), 8);
}

void ui_draw_hex_emblem(float cx, float cy, float r, float time_s) {
    /* Subtle pulsing halo */
    float pulse = 0.24f + 0.08f * sinf(time_s * 2.5f);
    ui_draw_glow(cx, cy, r * 1.55f, ui_rgba(0, 240, 255, (u8)(pulse * 255.0f)), 16);

    /* Hexagon background */
    tiny3d_SetPolygon(TINY3D_TRIANGLE_FAN);
    tiny3d_VertexPos(cx, cy, 0.0f);
    tiny3d_VertexColor(ui_rgba(14, 20, 34, 245));
    for (int i = 0; i <= 6; i++) {
        float a = (-(float)M_PI * 0.5f) + ((float)i * (float)M_PI / 3.0f);
        tiny3d_VertexPos(cx + cosf(a) * r, cy + sinf(a) * r, 0.0f);
        tiny3d_VertexColor(ui_rgba(18, 25, 42, 245));
    }
    tiny3d_End();

    /* Hexagon neon outline */
    tiny3d_SetPolygon(TINY3D_LINE_LOOP);
    for (int i = 0; i < 6; i++) {
        float a = (-(float)M_PI * 0.5f) + ((float)i * (float)M_PI / 3.0f);
        u32 col = (i < 3) ? ui_rgba(0, 240, 255, 240) : ui_rgba(139, 92, 246, 240);
        tiny3d_VertexPos(cx + cosf(a) * r, cy + sinf(a) * r, 0.0f);
        tiny3d_VertexColor(col);
    }
    tiny3d_End();

    /* Stylized 'M' bars inside emblem */
    float s = r * 0.44f;
    ui_draw_rect(cx - s, cy - s * 0.72f, s * 0.36f, s * 1.44f, ui_rgba(0, 240, 255, 255));
    ui_draw_rect(cx + s * 0.64f, cy - s * 0.72f, s * 0.36f, s * 1.44f, ui_rgba(139, 92, 246, 255));
    ui_draw_line(cx - s * 0.72f, cy - s * 0.60f, cx, cy + s * 0.25f, ui_rgba(0, 240, 255, 255));
    ui_draw_line(cx + s * 0.72f, cy - s * 0.60f, cx, cy + s * 0.25f, ui_rgba(139, 92, 246, 255));
    ui_draw_circle(cx, cy - s * 0.06f, 2.2f, ui_rgba(240, 252, 255, 255), 8);
}

void ui_draw_cyber_grid(float time_s) {
    /* Deep Dark Titanium vertical base gradient */
    ui_draw_rect_grad_v(0.0f, 0.0f, SCREEN_W, SCREEN_H,
                        ui_rgba(7, 10, 17, 255), ui_rgba(12, 16, 26, 255));

    /* Subtle drifting ambient cyan & electric violet glows */
    float gx1 = 175.0f + sinf(time_s * 0.35f) * 35.0f;
    float gy1 = 115.0f + cosf(time_s * 0.28f) * 22.0f;
    float gx2 = 685.0f + cosf(time_s * 0.31f) * 38.0f;
    float gy2 = 385.0f + sinf(time_s * 0.26f) * 24.0f;

    ui_draw_glow(gx1, gy1, 240.0f, ui_rgba(0, 240, 255, 28), 24);
    ui_draw_glow(gx2, gy2, 260.0f, ui_rgba(139, 92, 246, 26), 24);

    /* Crisp subtle cyber telemetry grid */
    u32 grid_col = ui_rgba(0, 240, 255, 11);
    tiny3d_SetPolygon(TINY3D_LINES);
    for (float x = 0.0f; x <= SCREEN_W; x += 48.0f) {
        tiny3d_VertexPos(x, 0.0f, 0.0f);     tiny3d_VertexColor(grid_col);
        tiny3d_VertexPos(x, SCREEN_H, 0.0f); tiny3d_VertexColor(grid_col);
    }
    for (float y = 0.0f; y <= SCREEN_H; y += 48.0f) {
        tiny3d_VertexPos(0.0f, y, 0.0f);     tiny3d_VertexColor(grid_col);
        tiny3d_VertexPos(SCREEN_W, y, 0.0f); tiny3d_VertexColor(grid_col);
    }
    tiny3d_End();
}

void ui_draw_switch(float x, float y, float w, float h, float anim_t, u32 on_col) {
    anim_t = ui_clamp(anim_t, 0.0f, 1.0f);
    u32 off_col = ui_rgba(44, 52, 72, 235);
    u32 track_col = ui_lerp_color(off_col, on_col, anim_t);

    ui_draw_rounded_rect(x, y, w, h, h * 0.5f, track_col);
    ui_draw_rounded_border(x, y, w, h, h * 0.5f, ui_rgba(255, 255, 255, 50));

    float pad = 2.5f;
    float knob_r = (h - pad * 2.0f) * 0.5f;
    float kx = ui_lerp(x + pad + knob_r, x + w - pad - knob_r, anim_t);
    float ky = y + h * 0.5f;

    ui_draw_circle(kx, ky + 1.0f, knob_r, ui_rgba(0, 0, 0, 80), 12);
    ui_draw_circle(kx, ky, knob_r, ui_rgba(255, 255, 255, 255), 12);
}

void ui_draw_slider(float x, float y, float w, float h, float frac, u32 fill_left, u32 fill_right, int focused) {
    frac = ui_clamp(frac, 0.0f, 1.0f);
    float track_h = h * 0.42f;
    float track_y = y + (h - track_h) * 0.5f;

    ui_draw_rounded_rect(x, track_y, w, track_h, track_h * 0.5f, ui_rgba(30, 38, 56, 230));
    float fw = w * frac;
    if (fw >= track_h) {
        ui_draw_rounded_rect(x, track_y, fw, track_h, track_h * 0.5f, fill_left);
        ui_draw_rect_grad_h(x + track_h * 0.4f, track_y, fw - track_h * 0.8f, track_h, fill_left, fill_right);
    } else if (fw > 2.0f) {
        ui_draw_rounded_rect(x, track_y, fw, track_h, fw * 0.5f, fill_left);
    }

    float kx = x + fw;
    float ky = y + h * 0.5f;
    if (focused) {
        ui_draw_glow(kx, ky, 12.0f, ui_with_alpha(fill_right, 0.55f), 12);
    }
    ui_draw_circle(kx, ky, focused ? 7.2f : 5.8f, ui_rgba(255, 255, 255, 255), 14);
    ui_draw_circle(kx, ky, 2.8f, fill_right, 10);
}

void ui_draw_progress_bar(float x, float y, float w, float h, float progress, u32 bg_col, u32 fill_left, u32 fill_right) {
    progress = ui_clamp(progress, 0.0f, 1.0f);
    ui_draw_rounded_rect(x, y, w, h, h * 0.5f, bg_col);
    float fw = w * progress;
    if (fw >= h) {
        ui_draw_rounded_rect(x, y, fw, h, h * 0.5f, fill_left);
        ui_draw_rect_grad_h(x + h * 0.4f, y, fw - h * 0.8f, h, fill_left, fill_right);
    } else if (fw > 2.0f) {
        ui_draw_rounded_rect(x, y, fw, h, fw * 0.5f, fill_left);
    }
    ui_draw_rounded_border(x, y, w, h, h * 0.5f, ui_rgba(255, 255, 255, 38));
}

float ui_measure_text(const char *text, float scale) {
    if (!text) return 0.0f;
    float w = 0.0f;
    while (*text) {
        unsigned char c = (unsigned char)*text++;
        if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) c = ' ';
        const FontGlyph *g = &g_font_glyphs[c - FONT_FIRST_CHAR];
        w += (float)g->adv * scale;
    }
    return w;
}

void ui_draw_text(float x, float y, float scale, u32 color, const char *text) {
    if (!text || !g_font_tex_mem) return;

    tiny3d_SetTexture(
        0,
        g_font_tex_off,
        FONT_ATLAS_W,
        FONT_ATLAS_H,
        FONT_ATLAS_W * 4,
        TINY3D_TEX_FORMAT_A8R8G8B8,
        TEXTURE_LINEAR
    );

    float pen_x = x;
    float inv_w = 1.0f / (float)FONT_ATLAS_W;
    float inv_h = 1.0f / (float)FONT_ATLAS_H;

    tiny3d_SetPolygon(TINY3D_QUADS);
    while (*text) {
        unsigned char c = (unsigned char)*text++;
        if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) c = ' ';
        const FontGlyph *g = &g_font_glyphs[c - FONT_FIRST_CHAR];

        if (g->w > 0 && g->h > 0) {
            float x0 = pen_x + (float)g->xoff * scale;
            float y0 = y     + (float)g->yoff * scale;
            float x1 = x0    + (float)g->w    * scale;
            float y1 = y0    + (float)g->h    * scale;

            float u0 = (float)g->x * inv_w;
            float v0 = (float)g->y * inv_h;
            float u1 = (float)(g->x + g->w) * inv_w;
            float v1 = (float)(g->y + g->h) * inv_h;

            tiny3d_VertexPos(x0, y0, 0.0f); tiny3d_VertexColor(color); tiny3d_VertexTexture(u0, v0);
            tiny3d_VertexPos(x1, y0, 0.0f); tiny3d_VertexColor(color); tiny3d_VertexTexture(u1, v0);
            tiny3d_VertexPos(x1, y1, 0.0f); tiny3d_VertexColor(color); tiny3d_VertexTexture(u1, v1);
            tiny3d_VertexPos(x0, y1, 0.0f); tiny3d_VertexColor(color); tiny3d_VertexTexture(u0, v1);
        }

        pen_x += (float)g->adv * scale;
    }
    tiny3d_End();
}

void ui_draw_text_centered(float cx, float y, float scale, u32 color, const char *text) {
    float w = ui_measure_text(text, scale);
    ui_draw_text(cx - w * 0.5f, y, scale, color, text);
}

void ui_draw_text_right(float rx, float y, float scale, u32 color, const char *text) {
    float w = ui_measure_text(text, scale);
    ui_draw_text(rx - w, y, scale, color, text);
}
