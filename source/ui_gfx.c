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

void ui_draw_tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 color) {
    tiny3d_SetPolygon(TINY3D_TRIANGLES);
    tiny3d_VertexPos(x0, y0, 0.0f); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x1, y1, 0.0f); tiny3d_VertexColor(color);
    tiny3d_VertexPos(x2, y2, 0.0f); tiny3d_VertexColor(color);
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

void ui_draw_circle_outline(float cx, float cy, float r, u32 color, int segs) {
    if (segs < 8) segs = 8;
    tiny3d_SetPolygon(TINY3D_LINE_LOOP);
    for (int i = 0; i < segs; i++) {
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

/* ==================== SILKY 60 FPS XMB MONOCHROME SMOKE WAVES ==================== */

static void draw_silk_ribbon(float y_base, float amp, float freq, float phase, float half_thick, u8 core_alpha) {
    const int segs = 40;
    float dx = SCREEN_W / (float)segs;

    /* Upper translucent fade + lower translucent fade = silky volumetric PS3 XMB ribbon */
    u32 c_core = ui_rgba(235, 240, 248, core_alpha);
    u32 c_zero = ui_rgba(235, 240, 248, 0);

    tiny3d_SetPolygon(TINY3D_QUADS);
    for (int i = 0; i < segs; i++) {
        float t0 = (float)i / (float)segs;
        float t1 = (float)(i + 1) / (float)segs;
        float x0 = dx * (float)i;
        float x1 = dx * (float)(i + 1);

        float y0 = y_base + sinf(t0 * freq + phase) * amp + cosf(t0 * (freq * 0.55f) - phase * 0.7f) * (amp * 0.35f);
        float y1 = y_base + sinf(t1 * freq + phase) * amp + cosf(t1 * (freq * 0.55f) - phase * 0.7f) * (amp * 0.35f);

        float w0 = half_thick * (0.45f + 0.55f * sinf(t0 * (float)M_PI));
        float w1 = half_thick * (0.45f + 0.55f * sinf(t1 * (float)M_PI));

        /* Top half gradient (0 -> core) */
        tiny3d_VertexPos(x0, y0 - w0, 0.0f); tiny3d_VertexColor(c_zero);
        tiny3d_VertexPos(x1, y1 - w1, 0.0f); tiny3d_VertexColor(c_zero);
        tiny3d_VertexPos(x1, y1,      0.0f); tiny3d_VertexColor(c_core);
        tiny3d_VertexPos(x0, y0,      0.0f); tiny3d_VertexColor(c_core);

        /* Bottom half gradient (core -> 0) */
        tiny3d_VertexPos(x0, y0,      0.0f); tiny3d_VertexColor(c_core);
        tiny3d_VertexPos(x1, y1,      0.0f); tiny3d_VertexColor(c_core);
        tiny3d_VertexPos(x1, y1 + w1, 0.0f); tiny3d_VertexColor(c_zero);
        tiny3d_VertexPos(x0, y0 + w0, 0.0f); tiny3d_VertexColor(c_zero);
    }
    tiny3d_End();

    /* Razor-thin bright silk crest line */
    u32 c_line = ui_rgba(255, 255, 255, (u8)(core_alpha + 14));
    tiny3d_SetPolygon(TINY3D_LINES);
    for (int i = 0; i < segs; i++) {
        float t0 = (float)i / (float)segs;
        float t1 = (float)(i + 1) / (float)segs;
        float x0 = dx * (float)i;
        float x1 = dx * (float)(i + 1);
        float y0 = y_base + sinf(t0 * freq + phase) * amp + cosf(t0 * (freq * 0.55f) - phase * 0.7f) * (amp * 0.35f);
        float y1 = y_base + sinf(t1 * freq + phase) * amp + cosf(t1 * (freq * 0.55f) - phase * 0.7f) * (amp * 0.35f);
        tiny3d_VertexPos(x0, y0, 0.0f); tiny3d_VertexColor(c_line);
        tiny3d_VertexPos(x1, y1, 0.0f); tiny3d_VertexColor(c_line);
    }
    tiny3d_End();
}

void ui_draw_xmb_waves(float time_s) {
    /* Pure Obsidian vertical base */
    ui_draw_rect_grad_v(0.0f, 0.0f, SCREEN_W, SCREEN_H,
                        ui_rgba(5, 6, 8, 255), ui_rgba(11, 13, 17, 255));

    /* Subtle radial studio backlight behind right content */
    ui_draw_glow(580.0f, 230.0f, 340.0f, ui_rgba(255, 255, 255, 16), 24);
    ui_draw_glow(160.0f, 430.0f, 250.0f, ui_rgba(255, 255, 255, 14), 20);

    /* 4 flowing monochrome XMB smoke ribbons */
    draw_silk_ribbon(375.0f, 34.0f, 5.2f, time_s * 0.42f,        44.0f, 24);
    draw_silk_ribbon(410.0f, 26.0f, 4.1f, -time_s * 0.33f + 1.4f, 36.0f, 28);
    draw_silk_ribbon(285.0f, 40.0f, 3.6f, time_s * 0.25f + 2.8f,  52.0f, 14);
    draw_silk_ribbon(442.0f, 18.0f, 6.4f, time_s * 0.52f + 0.6f,  24.0f, 20);
}

void ui_draw_mono_card(float x, float y, float w, float h, float r, int focused) {
    ui_draw_rounded_rect(x + 2.0f, y + 3.0f, w, h, r, ui_rgba(0, 0, 0, 120));
    ui_draw_rounded_rect(x, y, w, h, r, ui_rgba(12, 14, 18, 214));
    /* Crisp top specular line */
    ui_draw_rect_grad_h(x + r, y + 1.0f, w - r * 2.0f, 1.0f,
                        ui_rgba(255, 255, 255, focused ? 130 : 48),
                        ui_rgba(255, 255, 255, focused ? 70 : 18));
    if (focused) {
        ui_draw_rounded_border(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, r + 1.5f, ui_rgba(255, 255, 255, 55));
        ui_draw_rounded_border(x, y, w, h, r, ui_rgba(255, 255, 255, 215));
    } else {
        ui_draw_rounded_border(x, y, w, h, r, ui_rgba(255, 255, 255, 86));
    }
}

void ui_draw_glow_box(float x, float y, float w, float h, float r, float intensity) {
    intensity = ui_clamp(intensity, 0.0f, 1.5f);
    /* Layered outer luminous white bloom (matching glowing Overclock button) */
    ui_draw_rounded_rect(x - 5.0f, y - 5.0f, w + 10.0f, h + 10.0f, r + 5.0f, ui_rgba(255, 255, 255, (u8)(16.0f * intensity)));
    ui_draw_rounded_rect(x - 2.5f, y - 2.5f, w + 5.0f,  h + 5.0f,  r + 2.5f, ui_rgba(255, 255, 255, (u8)(30.0f * intensity)));
    ui_draw_rounded_rect(x, y, w, h, r, ui_rgba(30, 33, 40, 232));
    ui_draw_rounded_border(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, r + 1.0f, ui_rgba(255, 255, 255, (u8)(110.0f * intensity)));
    ui_draw_rounded_border(x, y, w, h, r, ui_rgba(255, 255, 255, 255));
}

void ui_draw_radio(float cx, float cy, float r, int selected, int focused) {
    if (selected) {
        ui_draw_glow(cx, cy, r * 1.9f, ui_rgba(255, 255, 255, focused ? 90 : 50), 12);
        ui_draw_circle(cx, cy, r, ui_rgba(255, 255, 255, 255), 14);
        ui_draw_circle(cx, cy, r * 0.42f, ui_rgba(12, 14, 18, 255), 10);
    } else {
        ui_draw_circle_outline(cx, cy, r, ui_rgba(255, 255, 255, focused ? 235 : 155), 14);
    }
}

void ui_draw_switch(float x, float y, float w, float h, float anim_t, u32 on_col) {
    anim_t = ui_clamp(anim_t, 0.0f, 1.0f);
    u32 off_col = ui_rgba(38, 42, 50, 235);
    u32 track_col = ui_lerp_color(off_col, on_col, anim_t);

    ui_draw_rounded_rect(x, y, w, h, h * 0.5f, track_col);
    ui_draw_rounded_border(x, y, w, h, h * 0.5f, ui_rgba(255, 255, 255, 110));

    float pad = 2.5f;
    float knob_r = (h - pad * 2.0f) * 0.5f;
    float kx = ui_lerp(x + pad + knob_r, x + w - pad - knob_r, anim_t);
    float ky = y + h * 0.5f;

    ui_draw_circle(kx, ky, knob_r, (anim_t > 0.5f) ? ui_rgba(10, 12, 16, 255) : ui_rgba(240, 244, 250, 255), 12);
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
    ui_draw_rounded_border(x, y, w, h, h * 0.5f, ui_rgba(255, 255, 255, 75));
}

void ui_draw_sparkline(float x, float y, float w, float h, const float *samples, int count, float min_v, float max_v, u32 line_col, u32 fill_top_col) {
    if (!samples || count < 2 || max_v <= min_v) return;

    float dx = w / (float)(count - 1);
    float inv_span = 1.0f / (max_v - min_v);
    u32 fill_bot_col = fill_top_col & 0xFFFFFF00u;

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

    float n_last = ui_clamp((samples[count - 1] - min_v) * inv_span, 0.0f, 1.0f);
    float lx = x + w;
    float ly = y + h - n_last * h;
    ui_draw_glow(lx, ly, 7.0f, ui_with_alpha(line_col, 0.65f), 10);
    ui_draw_circle(lx, ly, 2.4f, ui_rgba(255, 255, 255, 255), 8);
}

/* ==================== CRISP VECTOR ICONS (MONOCHROME PS3 STYLE) ==================== */

void ui_draw_crown_logo(float cx, float cy, float size, float alpha) {
    u32 col = ui_rgba(255, 255, 255, (u8)(ui_clamp(alpha, 0.0f, 1.0f) * 255.0f));
    float s = size * 0.5f;

    /* Left crown wing */
    ui_draw_tri(cx - s * 0.96f, cy - s * 0.72f, cx - s * 0.30f, cy - s * 0.05f, cx - s * 0.60f, cy + s * 0.72f, col);
    /* Right crown wing */
    ui_draw_tri(cx + s * 0.96f, cy - s * 0.72f, cx + s * 0.60f, cy + s * 0.72f, cx + s * 0.30f, cy - s * 0.05f, col);
    /* Center crown peak */
    ui_draw_tri(cx, cy - s * 0.86f, cx + s * 0.44f, cy + s * 0.25f, cx - s * 0.44f, cy + s * 0.25f, col);
    /* Lower chevron bridge */
    ui_draw_tri(cx - s * 0.60f, cy + s * 0.72f, cx, cy + s * 0.10f, cx + s * 0.60f, cy + s * 0.72f, col);

    /* Center negative-space diamond cutout */
    u32 dark = ui_rgba(8, 10, 14, (u8)(ui_clamp(alpha, 0.0f, 1.0f) * 245.0f));
    ui_draw_tri(cx, cy - s * 0.32f, cx + s * 0.22f, cy + s * 0.08f, cx - s * 0.22f, cy + s * 0.08f, dark);
    ui_draw_tri(cx, cy + s * 0.36f, cx + s * 0.22f, cy + s * 0.08f, cx - s * 0.22f, cy + s * 0.08f, dark);
}

void ui_draw_ps_emblem(float cx, float cy, float size, u32 col) {
    /* Minimalist geometric PlayStation-inspired P + angled S base mark */
    float s = size * 0.5f;
    ui_draw_rect(cx - s * 0.14f, cy - s * 0.85f, s * 0.28f, s * 1.65f, col);
    ui_draw_tri(cx + s * 0.14f, cy - s * 0.85f, cx + s * 0.72f, cy - s * 0.40f, cx + s * 0.14f, cy + s * 0.05f, col);
    ui_draw_tri(cx - s * 0.85f, cy + s * 0.46f, cx - s * 0.18f, cy + s * 0.18f, cx - s * 0.18f, cy + s * 0.62f, col);
    ui_draw_tri(cx + s * 0.85f, cy + s * 0.46f, cx + s * 0.18f, cy + s * 0.18f, cx + s * 0.18f, cy + s * 0.62f, col);
}

void ui_draw_icon_gauge(float cx, float cy, float r, u32 col) {
    ui_draw_circle_outline(cx, cy, r, col, 16);
    ui_draw_circle(cx, cy + r * 0.18f, 2.0f, col, 8);
    ui_draw_line(cx, cy + r * 0.18f, cx + r * 0.55f, cy - r * 0.42f, col);
    ui_draw_line(cx - r * 0.65f, cy + r * 0.18f, cx - r * 0.45f, cy + r * 0.18f, col);
    ui_draw_line(cx, cy - r * 0.72f, cx, cy - r * 0.50f, col);
}

void ui_draw_icon_gear(float cx, float cy, float r, u32 col) {
    ui_draw_circle_outline(cx, cy, r * 0.68f, col, 14);
    ui_draw_circle_outline(cx, cy, r * 0.30f, col, 10);
    for (int i = 0; i < 8; i++) {
        float a = ((float)i * (float)M_PI) / 4.0f;
        ui_draw_line(cx + cosf(a) * r * 0.66f, cy + sinf(a) * r * 0.66f,
                     cx + cosf(a) * r * 1.00f, cy + sinf(a) * r * 1.00f, col);
    }
}

void ui_draw_icon_bars(float cx, float cy, float r, u32 col) {
    float bw = r * 0.42f;
    ui_draw_rect(cx - r * 0.82f, cy + r * 0.10f, bw, r * 0.72f, col);
    ui_draw_rect(cx - bw * 0.5f, cy - r * 0.28f, bw, r * 1.10f, col);
    ui_draw_rect(cx + r * 0.40f, cy - r * 0.76f, bw, r * 1.58f, col);
}

void ui_draw_icon_info(float cx, float cy, float r, u32 col) {
    ui_draw_circle(cx, cy, r, col, 14);
    u32 dark = ui_rgba(12, 14, 18, 255);
    ui_draw_circle(cx, cy - r * 0.42f, r * 0.16f, dark, 8);
    ui_draw_rect(cx - r * 0.14f, cy - r * 0.12f, r * 0.28f, r * 0.66f, dark);
}

void ui_draw_icon_exit(float cx, float cy, float r, u32 col) {
    /* Open doorway + arrow pointing right */
    ui_draw_line(cx - r * 0.7f, cy - r * 0.75f, cx + r * 0.15f, cy - r * 0.75f, col);
    ui_draw_line(cx - r * 0.7f, cy - r * 0.75f, cx - r * 0.7f,  cy + r * 0.75f, col);
    ui_draw_line(cx - r * 0.7f, cy + r * 0.75f, cx + r * 0.15f, cy + r * 0.75f, col);
    ui_draw_line(cx - r * 0.15f, cy, cx + r * 0.80f, cy, col);
    ui_draw_tri(cx + r * 0.88f, cy, cx + r * 0.42f, cy - r * 0.36f, cx + r * 0.42f, cy + r * 0.36f, col);
}

void ui_draw_icon_pulse(float cx, float cy, float r, u32 col) {
    ui_draw_line(cx - r,         cy,           cx - r * 0.45f, cy,           col);
    ui_draw_line(cx - r * 0.45f, cy,           cx - r * 0.18f, cy - r * 0.75f, col);
    ui_draw_line(cx - r * 0.18f, cy - r * 0.75f, cx + r * 0.18f, cy + r * 0.75f, col);
    ui_draw_line(cx + r * 0.18f, cy + r * 0.75f, cx + r * 0.48f, cy,           col);
    ui_draw_line(cx + r * 0.48f, cy,           cx + r,         cy,           col);
}

void ui_draw_icon_sliders(float cx, float cy, float r, u32 col) {
    float ys[3] = { cy - r * 0.56f, cy, cy + r * 0.56f };
    float kx[3] = { cx - r * 0.25f, cx + r * 0.32f, cx - r * 0.10f };
    for (int i = 0; i < 3; i++) {
        ui_draw_line(cx - r * 0.85f, ys[i], cx + r * 0.85f, ys[i], col);
        ui_draw_circle(kx[i], ys[i], 2.2f, col, 8);
    }
}

void ui_draw_icon_bolt(float cx, float cy, float r, u32 col) {
    ui_draw_tri(cx + r * 0.12f, cy - r * 0.90f, cx - r * 0.56f, cy + r * 0.08f, cx + r * 0.05f, cy + r * 0.08f, col);
    ui_draw_tri(cx - r * 0.12f, cy + r * 0.90f, cx + r * 0.56f, cy - r * 0.08f, cx - r * 0.05f, cy - r * 0.08f, col);
}

void ui_draw_icon_warn(float cx, float cy, float r, u32 col) {
    ui_draw_tri(cx, cy - r * 0.88f, cx + r * 0.92f, cy + r * 0.76f, cx - r * 0.92f, cy + r * 0.76f, col);
    u32 dark = ui_rgba(12, 14, 18, 255);
    ui_draw_rect(cx - 1.3f, cy - r * 0.30f, 2.6f, r * 0.58f, dark);
    ui_draw_circle(cx, cy + r * 0.48f, 1.5f, dark, 8);
}

void ui_draw_icon_clock(float cx, float cy, float r, u32 col) {
    ui_draw_circle_outline(cx, cy, r, col, 14);
    ui_draw_line(cx, cy, cx, cy - r * 0.55f, col);
    ui_draw_line(cx, cy, cx + r * 0.45f, cy + r * 0.25f, col);
}

void ui_draw_arrow_h(float cx, float cy, float sz, int dir, u32 col) {
    if (dir < 0) {
        ui_draw_tri(cx - sz * 0.55f, cy, cx + sz * 0.45f, cy - sz * 0.62f, cx + sz * 0.45f, cy + sz * 0.62f, col);
    } else {
        ui_draw_tri(cx + sz * 0.55f, cy, cx - sz * 0.45f, cy - sz * 0.62f, cx - sz * 0.45f, cy + sz * 0.62f, col);
    }
}

void ui_draw_cross_badge(float cx, float cy, float r, u32 bg_col, u32 fg_col) {
    ui_draw_circle(cx, cy, r, bg_col, 14);
    float d = r * 0.46f;
    ui_draw_line(cx - d, cy - d, cx + d, cy + d, fg_col);
    ui_draw_line(cx - d, cy + d, cx + d, cy - d, fg_col);
}

/* ==================== ANTI-ALIASED FONT RENDERER ==================== */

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
