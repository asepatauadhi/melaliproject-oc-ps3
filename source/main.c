#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>

#include <io/pad.h>
#include <sysutil/sysutil.h>
#include <sys/process.h>

#include "ui_gfx.h"
#include "ps3_oc_engine.h"

SYS_PROCESS_PARAM(1001, 0x100000);

/* Monochrome PlayStation 3 Luxury Palette */
#define COL_WHITE       ui_rgba(255, 255, 255, 255)
#define COL_SILVER      ui_rgba(205, 210, 220, 255)
#define COL_MUTED       ui_rgba(145, 152, 164, 255)
#define COL_DIM         ui_rgba(95, 102, 114, 255)
#define COL_DIVIDER     ui_rgba(255, 255, 255, 68)
#define COL_CARD_SUB    ui_rgba(22, 25, 31, 220)
#define COL_ALERT_SOFT  ui_rgba(255, 185, 80, 255)
#define COL_OK_SOFT     ui_rgba(170, 255, 200, 255)
#define COL_HOT_SOFT    ui_rgba(255, 110, 120, 255)

static volatile int g_running = 1;

static void sysutil_exit_callback(u64 status, u64 param, void *userdata) {
    (void)param;
    (void)userdata;
    if (status == SYSUTIL_EXIT_GAME) {
        g_running = 0;
    }
}

/* ==================== ROBUST DUALSHOCK 3 INPUT ==================== */

typedef struct {
    u32 curr;
    u32 prev;
    u32 pressed;
    int hold_timer;
} PadState;

enum {
    BTN_F_UP       = (1 << 0),
    BTN_F_DOWN     = (1 << 1),
    BTN_F_LEFT     = (1 << 2),
    BTN_F_RIGHT    = (1 << 3),
    BTN_F_CROSS    = (1 << 4),
    BTN_F_CIRCLE   = (1 << 5),
    BTN_F_SQUARE   = (1 << 6),
    BTN_F_TRIANGLE = (1 << 7),
    BTN_F_L1       = (1 << 8),
    BTN_F_R1       = (1 << 9),
    BTN_F_START    = (1 << 10)
};

static void pad_poll(PadState *ps) {
    padInfo pinfo;
    padData pdata;
    u32 mask = 0;

    memset(&pinfo, 0, sizeof(pinfo));
    ioPadGetInfo(&pinfo);
    for (int i = 0; i < MAX_PADS; i++) {
        if (pinfo.status[i]) {
            memset(&pdata, 0, sizeof(pdata));
            if (ioPadGetData(i, &pdata) == 0) {
                if (pdata.len == 0) {
                    mask = ps->curr;
                } else {
                    if (pdata.BTN_UP)       mask |= BTN_F_UP;
                    if (pdata.BTN_DOWN)     mask |= BTN_F_DOWN;
                    if (pdata.BTN_LEFT)     mask |= BTN_F_LEFT;
                    if (pdata.BTN_RIGHT)    mask |= BTN_F_RIGHT;
                    if (pdata.len >= 8) {
                        if (pdata.ANA_L_V > 0 && pdata.ANA_L_V < 48) mask |= BTN_F_UP;
                        if (pdata.ANA_L_V > 208)                     mask |= BTN_F_DOWN;
                        if (pdata.ANA_L_H > 0 && pdata.ANA_L_H < 48) mask |= BTN_F_LEFT;
                        if (pdata.ANA_L_H > 208)                     mask |= BTN_F_RIGHT;
                    }
                    if (pdata.BTN_CROSS)    mask |= BTN_F_CROSS;
                    if (pdata.BTN_CIRCLE)   mask |= BTN_F_CIRCLE;
                    if (pdata.BTN_SQUARE)   mask |= BTN_F_SQUARE;
                    if (pdata.BTN_TRIANGLE) mask |= BTN_F_TRIANGLE;
                    if (pdata.BTN_L1)       mask |= BTN_F_L1;
                    if (pdata.BTN_R1)       mask |= BTN_F_R1;
                    if (pdata.BTN_START)    mask |= BTN_F_START;
                }
            }
            break;
        }
    }

    ps->prev    = ps->curr;
    ps->curr    = mask;
    ps->pressed = mask & (~ps->prev);

    if (mask & (BTN_F_UP | BTN_F_DOWN | BTN_F_LEFT | BTN_F_RIGHT)) {
        ps->hold_timer++;
        if (ps->hold_timer > 22 && (ps->hold_timer % 6 == 0)) {
            ps->pressed |= (mask & (BTN_F_UP | BTN_F_DOWN | BTN_F_LEFT | BTN_F_RIGHT));
        }
    } else {
        ps->hold_timer = 0;
    }
}

/* ==================== TOAST & HELPERS ==================== */

typedef struct {
    char  text[160];
    float timer;
    float anim_y;
} Toast;

static void toast_show(Toast *t, const char *msg) {
    snprintf(t->text, sizeof(t->text), "%s", msg);
    t->timer = 3.6f;
}

static void format_clock_str(char *buf, size_t len) {
    time_t now = time(NULL);
    struct tm *tmv = localtime(&now);
    if (tmv && tmv->tm_year >= 100) {
        snprintf(buf, len, "%02d/%02d/%04d  %02d:%02d",
                 tmv->tm_mday, tmv->tm_mon + 1, tmv->tm_year + 1900,
                 tmv->tm_hour, tmv->tm_min);
    } else {
        snprintf(buf, len, "PS3 SYSTEM READY");
    }
}

/* Focus Zones on Overclock Page */
enum {
    ZONE_SIDEBAR  = 0,
    ZONE_SETTINGS = 1,
    ZONE_PRESET   = 2,
    ZONE_APPLY    = 3
};

/* ==================== TOP BAR & SIDEBAR (MATCHING REFERENCE UI) ==================== */

static void draw_header(const char *clock_str) {
    /* Top-left Crown-M Emblem + Melaliproject Brand */
    ui_draw_crown_logo(42.0f, 38.0f, 34.0f, 1.0f);
    ui_draw_line(66.0f, 20.0f, 66.0f, 54.0f, COL_DIVIDER);
    ui_draw_text(78.0f, 16.0f, 0.96f, COL_WHITE, "Melaliproject");
    ui_draw_text(79.0f, 42.0f, 0.45f, COL_SILVER, "PS3 Overclock Utility");

    /* Top-right PS3 + Live Clock Pill */
    float px = 574.0f, py = 20.0f, pw = 254.0f, ph = 32.0f;
    ui_draw_rounded_rect(px, py, pw, ph, 7.0f, ui_rgba(12, 14, 18, 225));
    ui_draw_rounded_border(px, py, pw, ph, 7.0f, ui_rgba(255, 255, 255, 165));

    ui_draw_ps_emblem(px + 20.0f, py + 16.0f, 16.0f, COL_WHITE);
    ui_draw_text(px + 34.0f, py + 8.0f, 0.64f, COL_WHITE, "PS3");
    ui_draw_line(px + 84.0f, py + 7.0f, px + 84.0f, py + 25.0f, COL_DIVIDER);

    ui_draw_text(px + 94.0f, py + 10.0f, 0.46f, COL_WHITE, clock_str);
    ui_draw_icon_clock(px + pw - 16.0f, py + 16.0f, 7.0f, COL_WHITE);

    /* Crisp full-width horizontal divider */
    ui_draw_rect_grad_h(18.0f, 64.0f, SCREEN_W - 36.0f, 1.0f,
                        ui_rgba(255, 255, 255, 140), ui_rgba(255, 255, 255, 65));
}

static void draw_sidebar(int page_idx, int zone, float sb_anim_y, float time_s) {
    static const char *k_nav[5] = { "Overclock", "Settings", "Monitor", "About", "Exit" };

    /* Bottom-left subtle Crown-M watermark matching reference screenshot */
    ui_draw_crown_logo(88.0f, 405.0f, 84.0f, 0.13f);
    ui_draw_text_centered(88.0f, 456.0f, 0.56f, ui_rgba(255, 255, 255, 36), "MELALIPROJECT");

    /* Smooth spring-gliding luminous white focus box */
    float pulse = 0.88f + 0.12f * sinf(time_s * 3.0f);
    float bx = 18.0f;
    float bw = 158.0f;
    float bh = 38.0f;
    ui_draw_glow_box(bx, sb_anim_y, bw, bh, 7.0f, (zone == ZONE_SIDEBAR) ? pulse : 0.48f);

    for (int i = 0; i < 5; i++) {
        float iy = 84.0f + (float)i * 48.0f;
        int is_cur = (i == page_idx);
        u32 col = is_cur ? COL_WHITE : COL_SILVER;
        float icx = bx + 24.0f;
        float icy = iy + bh * 0.5f;

        if (i == 0)      ui_draw_icon_gauge(icx, icy, 9.0f, col);
        else if (i == 1) ui_draw_icon_gear(icx, icy, 8.5f, col);
        else if (i == 2) ui_draw_icon_bars(icx, icy, 8.5f, col);
        else if (i == 3) ui_draw_icon_info(icx, icy, 8.5f, col);
        else             ui_draw_icon_exit(icx, icy, 8.5f, col);

        ui_draw_text(bx + 46.0f, iy + 11.0f, 0.58f, col, k_nav[i]);
    }
}

static void draw_toast(const Toast *t) {
    if (t->timer <= 0.0f && t->anim_y >= SCREEN_H + 10.0f) return;
    float tw = ui_measure_text(t->text, 0.48f) + 42.0f;
    if (tw < 240.0f) tw = 240.0f;
    if (tw > 780.0f) tw = 780.0f;
    float tx = (SCREEN_W - tw) * 0.5f;
    float ty = t->anim_y;

    ui_draw_glow_box(tx, ty, tw, 30.0f, 15.0f, 0.65f);
    ui_draw_circle(tx + 16.0f, ty + 15.0f, 3.8f, COL_WHITE, 10);
    ui_draw_text(tx + 28.0f, ty + 8.0f, 0.48f, COL_WHITE, t->text);
}

/* ==================== PAGE 0: OVERCLOCK (EXACT REFERENCE LAYOUT) ==================== */

static void draw_page_overclock(const OcConfig *cfg, const OcTelemetry *tel,
                                int zone, int set_row, int preset_row,
                                float set_anim_y, float pre_anim_y, float apply_flash, float time_s) {
    /* ===== 1. TOP WIDE CARD: CURRENT STATUS | PS3 MELALIPROJECT ===== */
    ui_draw_mono_card(192.0f, 80.0f, 636.0f, 142.0f, 10.0f, 0);

    ui_draw_icon_pulse(218.0f, 100.0f, 9.0f, COL_WHITE);
    ui_draw_text(234.0f, 92.0f, 0.58f, COL_WHITE, "Current Status");

    char s1[80], s2[80], s3[80], s4[80], s5[80];
    snprintf(s1, sizeof(s1), ":  3.20 GHz  (CELL Temp: %d C)", tel->cell_temp_c);
    snprintf(s2, sizeof(s2), ":  %d/%d MHz  (%s)",
             g_rsx_core_mhz[cfg->rsx_tier], g_rsx_vram_mhz[cfg->rsx_tier],
             tel->is_hen ? "HEN LV1 Lock" : "CFW OC");
    snprintf(s3, sizeof(s3), ":  %d%%  (%s)  |  RSX: %d C",
             tel->fan_duty_pct,
             (tel->fan_mode_raw == 2) ? "Manual Lock" : "SYSCON",
             tel->rsx_temp_c);
    snprintf(s4, sizeof(s4), ":  %d/%d MB  |  HDD Free: %.1f GB",
             tel->ram_used_mb, tel->ram_total_mb, tel->hdd_free_gb);
    snprintf(s5, sizeof(s5), ":  FPS HUD [%s]  |  Daemon [%s]",
             tel->fps_plugin_active ? "ACTIVE" : "OFF",
             tel->wm_config_synced ? "SYNCED" : (tel->webman_installed ? "READY" : "NONE"));

    float ly = 117.0f;
    ui_draw_text(212.0f, ly,        0.46f, COL_SILVER, "CPU Speed");
    ui_draw_text(294.0f, ly,        0.46f, COL_WHITE,  s1);
    ui_draw_text(212.0f, ly + 19.0f, 0.46f, COL_SILVER, "RSX Target");
    ui_draw_text(294.0f, ly + 19.0f, 0.46f, COL_WHITE,  s2);
    ui_draw_text(212.0f, ly + 38.0f, 0.46f, COL_SILVER, "Fan / GPU");
    ui_draw_text(294.0f, ly + 38.0f, 0.46f, (tel->rsx_temp_c >= 70) ? COL_HOT_SOFT : COL_WHITE, s3);
    ui_draw_text(212.0f, ly + 57.0f, 0.46f, COL_SILVER, "RAM / HDD");
    ui_draw_text(294.0f, ly + 57.0f, 0.46f, COL_WHITE,  s4);
    ui_draw_text(212.0f, ly + 76.0f, 0.46f, COL_SILVER, "Boost Mod");
    ui_draw_text(294.0f, ly + 76.0f, 0.46f, tel->fps_plugin_active ? COL_OK_SOFT : COL_SILVER, s5);

    /* Crisp vertical divider */
    ui_draw_line(564.0f, 96.0f, 564.0f, 206.0f, COL_DIVIDER);

    /* Right Brand Showcase matching reference image */
    ui_draw_ps_emblem(636.0f, 134.0f, 36.0f, COL_WHITE);
    ui_draw_text(668.0f, 114.0f, 1.56f, COL_WHITE, "PS3");
    ui_draw_text_centered(696.0f, 166.0f, 0.64f, COL_WHITE, "Melaliproject");
    ui_draw_text_centered(696.0f, 189.0f, 0.45f, COL_MUTED, "Push Your PS3 Limits");

    /* ===== 2. MIDDLE LEFT CARD: OVERCLOCK SETTINGS ===== */
    ui_draw_mono_card(192.0f, 234.0f, 398.0f, 174.0f, 10.0f, (zone == ZONE_SETTINGS));
    ui_draw_icon_sliders(214.0f, 253.0f, 8.0f, COL_WHITE);
    ui_draw_text(230.0f, 245.0f, 0.56f, COL_WHITE, "Overclock Settings");

    if (zone == ZONE_SETTINGS) {
        ui_draw_glow_box(204.0f, set_anim_y, 374.0f, 25.0f, 5.0f, 0.72f);
    }

    static const char *k_set_names[4] = {
        "RSX Clock",
        "Fan In-Game",
        "VSH RAM Mode",
        "FPS Counter"
    };
    const char *set_vals[4] = {
        g_rsx_tier_labels[cfg->rsx_tier],
        g_fan_opt_labels[cfg->fan_opt],
        g_ram_opt_labels[cfg->ram_opt],
        g_fps_hud_labels[cfg->fps_hud_mode]
    };
    static const char *k_set_desc[4] = {
        "Target clock RSX (sync ke wm_config.bin; penuh di CFW/LV1 unlocked).",
        "Kunci fan permanen di dalam game (LV2 + wm_config.bin + In-Game Boost).",
        "Hemat memori VSH (320KB Min-RAM) agar game berat tidak stutter/freeze.",
        "Pasang Built-In VshFpsCounter.sprx — tekan [L3 + R3] di dalam game!"
    };

    for (int i = 0; i < 4; i++) {
        float ry = 269.0f + (float)i * 27.0f;
        int foc = (zone == ZONE_SETTINGS && set_row == i);
        u32 tc = foc ? COL_WHITE : COL_SILVER;

        ui_draw_text(214.0f, ry + 5.0f, 0.47f, tc, k_set_names[i]);
        ui_draw_arrow_h(344.0f, ry + 12.0f, 6.5f, -1, foc ? COL_WHITE : COL_MUTED);
        ui_draw_text_centered(454.0f, ry + 5.0f, 0.46f, foc ? COL_WHITE : COL_SILVER, set_vals[i]);
        ui_draw_arrow_h(564.0f, ry + 12.0f, 6.5f, +1, foc ? COL_WHITE : COL_MUTED);
    }

    ui_draw_line(208.0f, 380.0f, 576.0f, 380.0f, ui_rgba(255, 255, 255, 36));
    ui_draw_text(212.0f, 387.0f, 0.40f, COL_MUTED, k_set_desc[set_row]);

    /* ===== 3. MIDDLE RIGHT CARD: QUICK PRESET ===== */
    ui_draw_mono_card(602.0f, 234.0f, 226.0f, 174.0f, 10.0f, (zone == ZONE_PRESET));
    ui_draw_icon_bolt(622.0f, 253.0f, 8.5f, COL_WHITE);
    ui_draw_text(636.0f, 245.0f, 0.56f, COL_WHITE, "Quick Preset");

    if (zone == ZONE_PRESET) {
        ui_draw_glow_box(614.0f, pre_anim_y, 202.0f, 28.0f, 5.0f, 0.72f);
    }

    for (int i = 0; i < PRESET_COUNT; i++) {
        float ry = 271.0f + (float)i * 31.0f;
        int is_sel = (cfg->preset_id == i);
        int is_foc = (zone == ZONE_PRESET && preset_row == i);
        ui_draw_radio(630.0f, ry + 14.0f, 6.5f, is_sel, is_foc);
        ui_draw_text(648.0f, ry + 6.0f, 0.49f, (is_sel || is_foc) ? COL_WHITE : COL_SILVER, g_preset_names[i]);
    }

    /* ===== 4. BOTTOM WIDE CARD: WARNING + [X] APPLY ===== */
    ui_draw_mono_card(192.0f, 418.0f, 636.0f, 66.0f, 10.0f, (zone == ZONE_APPLY));
    ui_draw_icon_warn(216.0f, 437.0f, 8.5f, COL_WHITE);
    ui_draw_text(232.0f, 429.0f, 0.52f, COL_WHITE, "Warning");
    ui_draw_text(212.0f, 450.0f, 0.42f, COL_SILVER,
                 "Overclock & fan tinggi meningkatkan suara kipas/panas. Gunakan dengan bijak!");
    ui_draw_text(212.0f, 466.0f, 0.39f, COL_MUTED,
                 "[L1/R1] Pindah Panel  |  [START] Apply Cepat  |  [KOTAK] Clean Cache  |  [L3+R3] FPS di Game");

    /* Glowing [X] Apply Button */
    float ax = 678.0f, ay = 433.0f, aw = 136.0f, ah = 36.0f;
    float glow_i = (zone == ZONE_APPLY) ? (0.95f + 0.25f * sinf(time_s * 4.5f)) : 0.45f;
    if (apply_flash > 0.01f) glow_i = 1.45f;

    ui_draw_glow_box(ax, ay, aw, ah, 7.0f, glow_i);
    if (apply_flash > 0.01f) {
        ui_draw_rounded_rect(ax, ay, aw, ah, 7.0f, ui_rgba(255, 255, 255, (u8)(apply_flash * 165.0f)));
    }
    ui_draw_cross_badge(ax + 34.0f, ay + 18.0f, 8.5f, COL_WHITE, ui_rgba(10, 12, 16, 255));
    ui_draw_text(ax + 52.0f, ay + 10.0f, 0.58f, COL_WHITE, "Apply");
}

/* ==================== PAGE 1: SETTINGS (PLUGINS & POWER TOOLS) ==================== */

static void draw_page_settings(const OcConfig *cfg, const OcTelemetry *tel, int zone, int row, const float sw_anim[3]) {
    ui_draw_mono_card(192.0f, 80.0f, 636.0f, 404.0f, 10.0f, (zone != ZONE_SIDEBAR));
    ui_draw_icon_gear(216.0f, 100.0f, 8.5f, COL_WHITE);
    ui_draw_text(232.0f, 92.0f, 0.60f, COL_WHITE, "System & Built-In Plugin Settings");
    ui_draw_text_right(812.0f, 95.0f, 0.42f, COL_MUTED, "[X] Install / Toggle  |  [KIRI/KANAN] Ubah");

    float ry = 122.0f;
    float rw = 604.0f;
    float rh = 40.0f;

    /* Row 0: Built-In FPS Counter Plugin Installer */
    int f0 = (zone != ZONE_SIDEBAR && row == 0);
    if (f0) ui_draw_glow_box(208.0f, ry, rw, rh, 7.0f, 0.72f);
    else {
        ui_draw_rounded_rect(208.0f, ry, rw, rh, 7.0f, COL_CARD_SUB);
        ui_draw_rounded_border(208.0f, ry, rw, rh, 7.0f, ui_rgba(255, 255, 255, 48));
    }
    ui_draw_text(222.0f, ry + 7.0f, 0.49f, COL_WHITE, "1. Built-In FPS Counter (VshFpsCounter.sprx)");
    ui_draw_text(222.0f, ry + 24.0f, 0.39f, COL_MUTED, "Tampilkan FPS, Suhu CPU/RSX, Fan & RAM di dalam game [L3+R3]");
    ui_draw_text_right(798.0f, ry + 12.0f, 0.48f, tel->fps_plugin_active ? COL_OK_SOFT : COL_WHITE,
                       tel->fps_plugin_active ? "[INSTALLED]  [X]" : "[INSTALL]  [X]");
    ry += 46.0f;

    /* Row 1: Background Fan & RAM Daemon Installer (ANTI-RESET IN-GAME!) */
    int f1 = (zone != ZONE_SIDEBAR && row == 1);
    if (f1) ui_draw_glow_box(208.0f, ry, rw, rh, 7.0f, 0.72f);
    else {
        ui_draw_rounded_rect(208.0f, ry, rw, rh, 7.0f, COL_CARD_SUB);
        ui_draw_rounded_border(208.0f, ry, rw, rh, 7.0f, ui_rgba(255, 255, 255, 48));
    }
    ui_draw_text(222.0f, ry + 7.0f, 0.49f, COL_WHITE, "2. Background Fan & RAM Daemon (Anti-Reset In-Game)");
    ui_draw_text(222.0f, ry + 24.0f, 0.39f, COL_MUTED, "Menjaga kipas TETAP KENCANG & tidak pelan lagi saat masuk game!");
    ui_draw_text_right(798.0f, ry + 12.0f, 0.48f, tel->webman_installed ? COL_OK_SOFT : COL_ALERT_SOFT,
                       tel->webman_installed ? "[SYNCED]  [X]" : "[INSTALL]  [X]");
    ry += 46.0f;

    /* Row 2: In-Game Extra Fan Ramp */
    int f2 = (zone != ZONE_SIDEBAR && row == 2);
    if (f2) ui_draw_glow_box(208.0f, ry, rw, rh, 7.0f, 0.72f);
    else {
        ui_draw_rounded_rect(208.0f, ry, rw, rh, 7.0f, COL_CARD_SUB);
        ui_draw_rounded_border(208.0f, ry, rw, rh, 7.0f, ui_rgba(255, 255, 255, 48));
    }
    ui_draw_text(222.0f, ry + 12.0f, 0.49f, COL_WHITE, "3. In-Game Extra Fan Boost (Otomatis tambah saat main game)");
    char b_str[32];
    snprintf(b_str, sizeof(b_str), "<  +%d%%  >", cfg->ingame_fan_boost);
    ui_draw_text_right(798.0f, ry + 12.0f, 0.50f, COL_WHITE, b_str);
    ry += 46.0f;

    /* Row 3: FPS HUD Position */
    int f3 = (zone != ZONE_SIDEBAR && row == 3);
    if (f3) ui_draw_glow_box(208.0f, ry, rw, rh, 7.0f, 0.72f);
    else {
        ui_draw_rounded_rect(208.0f, ry, rw, rh, 7.0f, COL_CARD_SUB);
        ui_draw_rounded_border(208.0f, ry, rw, rh, 7.0f, ui_rgba(255, 255, 255, 48));
    }
    ui_draw_text(222.0f, ry + 12.0f, 0.49f, COL_WHITE, "4. Posisi Overlay FPS In-Game");
    char p_str[48];
    snprintf(p_str, sizeof(p_str), "<  %s  >", g_fps_hud_labels[cfg->fps_hud_mode]);
    ui_draw_text_right(798.0f, ry + 12.0f, 0.47f, COL_WHITE, p_str);
    ry += 46.0f;

    /* Rows 4..6: 3 Toggle Switches */
    static const char *k_sw_txt[3] = {
        "5. XMB De-Bloat (Matikan Auto Scan HDD, SingStar & Preview Audio)",
        "6. Auto Bersihkan HDD Stutter Cache setiap kali Apply",
        "7. Hardware Beep (Syscall 392) & Amber Boost LED (Syscall 386)"
    };
    for (int i = 0; i < 3; i++) {
        int foc = (zone != ZONE_SIDEBAR && row == 4 + i);
        if (foc) ui_draw_glow_box(208.0f, ry, rw, 38.0f, 7.0f, 0.72f);
        else {
            ui_draw_rounded_rect(208.0f, ry, rw, 38.0f, 7.0f, COL_CARD_SUB);
            ui_draw_rounded_border(208.0f, ry, rw, 38.0f, 7.0f, ui_rgba(255, 255, 255, 48));
        }
        ui_draw_text(222.0f, ry + 11.0f, 0.47f, COL_WHITE, k_sw_txt[i]);
        ui_draw_switch(750.0f, ry + 7.0f, 46.0f, 23.0f, sw_anim[i], COL_WHITE);
        ry += 44.0f;
    }

    ui_draw_text(210.0f, 456.0f, 0.41f, COL_MUTED,
                 "Tips: Setelah pasang FPS Counter / Fan Daemon, keluar lalu Reboot / Enable HEN 1x agar aktif permanen.");
}

/* ==================== PAGE 2: MONITOR (LIVE WAVEFORM + HDD CLEANER) ==================== */

static void draw_page_monitor(const OcTelemetry *tel, int zone, float clean_anim) {
    /* Top Waveform Card */
    ui_draw_mono_card(192.0f, 80.0f, 636.0f, 246.0f, 10.0f, 0);
    ui_draw_icon_bars(216.0f, 100.0f, 8.5f, COL_WHITE);
    ui_draw_text(232.0f, 92.0f, 0.58f, COL_WHITE, "Real-Time Thermal & Fan Monitor");

    char leg[128];
    snprintf(leg, sizeof(leg), "CELL: %dC (Peak %dC)  |  RSX: %dC (Peak %dC)  |  FAN: %d%%",
             tel->cell_temp_c, tel->peak_cell_c, tel->rsx_temp_c, tel->peak_rsx_c, tel->fan_duty_pct);
    ui_draw_text_right(814.0f, 95.0f, 0.42f, COL_SILVER, leg);

    float gx = 242.0f, gy = 122.0f, gw = 570.0f, gh = 166.0f;
    ui_draw_rounded_rect(gx, gy, gw, gh, 7.0f, ui_rgba(8, 10, 14, 235));
    ui_draw_rounded_border(gx, gy, gw, gh, 7.0f, ui_rgba(255, 255, 255, 55));

    static const int k_ref[4] = { 85, 70, 55, 40 };
    for (int i = 0; i < 4; i++) {
        float ly = gy + gh - ((float)(k_ref[i] - 30) / 60.0f) * gh;
        u32 lc = (k_ref[i] == 70) ? ui_rgba(255, 110, 120, 90) : ui_rgba(255, 255, 255, 24);
        ui_draw_line(gx, ly, gx + gw, ly, lc);
        char lbl[12];
        snprintf(lbl, sizeof(lbl), "%dC", k_ref[i]);
        ui_draw_text_right(gx - 8.0f, ly - 6.0f, 0.40f, (k_ref[i] == 70) ? COL_HOT_SOFT : COL_MUTED, lbl);
    }

    ui_draw_sparkline(gx + 4.0f, gy + 4.0f, gw - 8.0f, gh - 8.0f,
                      tel->hist_fan, tel->hist_count, 0.0f, 100.0f,
                      ui_rgba(140, 150, 168, 175), ui_rgba(140, 150, 168, 30));
    ui_draw_sparkline(gx + 4.0f, gy + 4.0f, gw - 8.0f, gh - 8.0f,
                      tel->hist_rsx, tel->hist_count, 30.0f, 90.0f,
                      ui_rgba(200, 212, 232, 235), ui_rgba(200, 212, 232, 42));
    ui_draw_sparkline(gx + 4.0f, gy + 4.0f, gw - 8.0f, gh - 8.0f,
                      tel->hist_cell, tel->hist_count, 30.0f, 90.0f,
                      COL_WHITE, ui_rgba(255, 255, 255, 56));

    ui_draw_text(242.0f, 296.0f, 0.40f, COL_WHITE,  "-- CELL CPU (C)");
    ui_draw_text(358.0f, 296.0f, 0.40f, COL_SILVER, "-- RSX GPU (C)");
    ui_draw_text(470.0f, 296.0f, 0.40f, COL_MUTED,  "-- FAN DUTY (%)");
    ui_draw_text_right(812.0f, 296.0f, 0.40f, COL_HOT_SOFT, "70C Throttle Warning Line");

    /* Bottom Left: Safe HDD Stutter Cleaner */
    ui_draw_mono_card(192.0f, 338.0f, 330.0f, 146.0f, 10.0f, (zone != ZONE_SIDEBAR));
    ui_draw_text(208.0f, 350.0f, 0.52f, COL_WHITE, "HDD Stutter & Cache Purge");
    ui_draw_text(208.0f, 372.0f, 0.40f, COL_MUTED, "Bersihkan /tmp/explore, /tmp/wmtmp, /tmp/np, /vsh/task");
    char c_stat[96];
    snprintf(c_stat, sizeof(c_stat), "Sesi ini: %d file dihapus (%.2f MB bebas)",
             tel->total_cleaned_files, tel->total_cleaned_mb);
    ui_draw_text(208.0f, 394.0f, 0.43f, COL_SILVER, c_stat);

    if (clean_anim > 0.01f) {
        ui_draw_progress_bar(208.0f, 434.0f, 296.0f, 12.0f, clean_anim,
                             ui_rgba(28, 32, 40, 235), COL_SILVER, COL_WHITE);
    } else {
        ui_draw_glow_box(208.0f, 426.0f, 296.0f, 36.0f, 7.0f, (zone != ZONE_SIDEBAR) ? 0.85f : 0.40f);
        ui_draw_text_centered(356.0f, 436.0f, 0.48f, COL_WHITE, "[X]  Clean HDD Cache Now");
    }

    /* Bottom Right: Thermal Headroom Diagnostics */
    ui_draw_mono_card(534.0f, 338.0f, 294.0f, 146.0f, 10.0f, 0);
    ui_draw_text(550.0f, 350.0f, 0.52f, COL_WHITE, "System Diagnostics");

    int max_t = (tel->cell_temp_c > tel->rsx_temp_c) ? tel->cell_temp_c : tel->rsx_temp_c;
    int delta = 70 - max_t;
    char d1[64], d2[64], d3[64], d4[64];
    snprintf(d1, sizeof(d1), "Headroom < 70C : %+d C (%s)", delta, (delta >= 8) ? "OPTIMAL" : "NAIKKAN FAN");
    snprintf(d2, sizeof(d2), "Stability Index: %d%%", tel->stability_score);
    snprintf(d3, sizeof(d3), "Uptime Monitor : %02d:%02d", tel->uptime_sec / 60, tel->uptime_sec % 60);
    snprintf(d4, sizeof(d4), "Firmware Mode  : %s", tel->is_hen ? "PS3 HEN (LV2)" : "PS3 CFW (LV1+LV2)");

    ui_draw_text(550.0f, 378.0f, 0.43f, (delta >= 8) ? COL_OK_SOFT : COL_ALERT_SOFT, d1);
    ui_draw_text(550.0f, 400.0f, 0.43f, COL_WHITE,  d2);
    ui_draw_text(550.0f, 422.0f, 0.43f, COL_SILVER, d3);
    ui_draw_text(550.0f, 444.0f, 0.43f, COL_SILVER, d4);
}

/* ==================== PAGE 3: ABOUT ==================== */

static void draw_page_about(const OcTelemetry *tel) {
    ui_draw_mono_card(192.0f, 80.0f, 636.0f, 404.0f, 10.0f, 0);

    ui_draw_crown_logo(234.0f, 122.0f, 44.0f, 1.0f);
    ui_draw_text(270.0f, 98.0f, 0.86f, COL_WHITE, "Melaliproject v2.0");
    ui_draw_text(270.0f, 128.0f, 0.46f, COL_SILVER, "PS3 Overclock, Thermal Anti-Throttle & Built-In FPS Counter Utility");
    ui_draw_line(212.0f, 158.0f, 808.0f, 158.0f, COL_DIVIDER);

    ui_draw_text(212.0f, 172.0f, 0.50f, COL_WHITE, "Arsitektur & Fitur Maksimum:");
    ui_draw_text(212.0f, 198.0f, 0.44f, COL_SILVER, "- Built-In FPS Counter (VshFpsCounter.sprx): Tekan [L3 + R3] di dalam game.");
    ui_draw_text(212.0f, 220.0f, 0.44f, COL_SILVER, "- Persistent In-Game Fan Lock: Sync LV2 389 + wm_config.bin + In-Game Boost.");
    ui_draw_text(212.0f, 242.0f, 0.44f, COL_SILVER, "- VSH Min-RAM (320KB) & XMB De-Bloat: Maksimalkan RAM bebas untuk game berat.");
    ui_draw_text(212.0f, 264.0f, 0.44f, COL_SILVER, "- RSX Core/VRAM Target: Otomatis aktif penuh di CFW (LV1); HEN memakai Max Boost.");
    ui_draw_text(212.0f, 286.0f, 0.44f, COL_SILVER, "- Safe HDD Stutter Cleaner: Purge cache sampah tanpa menyentuh save/game/HEN.");

    ui_draw_line(212.0f, 318.0f, 808.0f, 318.0f, COL_DIVIDER);

    char st_line[128];
    snprintf(st_line, sizeof(st_line), "Deteksi Sistem: %s  |  FPS Plugin: %s  |  Fan Daemon: %s",
             tel->is_hen ? "PS3 HEN" : "PS3 CFW",
             tel->fps_plugin_active ? "TERPASANG" : "BELUM",
             tel->webman_installed ? "TERPASANG" : "BELUM");
    ui_draw_text(212.0f, 334.0f, 0.45f, COL_WHITE, st_line);

    ui_draw_text(212.0f, 368.0f, 0.48f, COL_WHITE, "Kontrol DualShock 3:");
    ui_draw_text(212.0f, 392.0f, 0.43f, COL_MUTED, "[L1 / R1] Pindah Fokus Panel    |    [D-Pad] Navigasi & Ubah Nilai");
    ui_draw_text(212.0f, 414.0f, 0.43f, COL_MUTED, "[X] Apply / Pilih    |    [START] Apply Cepat    |    [KOTAK] Clean Cache");
    ui_draw_text(212.0f, 436.0f, 0.43f, COL_MUTED, "[SEGITIGA] Restore Default Stock    |    [O] Kembali ke Sidebar");
}

/* ==================== PAGE 4: EXIT ==================== */

static void draw_page_exit(float time_s) {
    ui_draw_mono_card(192.0f, 130.0f, 636.0f, 250.0f, 12.0f, 1);
    ui_draw_crown_logo(510.0f, 186.0f, 52.0f, 0.95f);
    ui_draw_text_centered(510.0f, 228.0f, 0.74f, COL_WHITE, "Keluar ke PS3 XMB?");
    ui_draw_text_centered(510.0f, 260.0f, 0.46f, COL_SILVER,
                          "Semua pengaturan fan, wm_config.bin & FPS plugin sudah tersimpan aman.");

    float pulse = 0.85f + 0.15f * sinf(time_s * 3.5f);
    ui_draw_glow_box(360.0f, 304.0f, 300.0f, 42.0f, 8.0f, pulse);
    ui_draw_cross_badge(406.0f, 325.0f, 9.0f, COL_WHITE, ui_rgba(10, 12, 16, 255));
    ui_draw_text(426.0f, 316.0f, 0.56f, COL_WHITE, "Exit to XMB Now");
}

/* ==================== MAIN LOOP ==================== */

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    if (ui_init() < 0) return -1;

    ioPadInit(7);
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sysutil_exit_callback, NULL);

    OcConfig cfg;
    OcTelemetry tel;
    oc_engine_init(&cfg, &tel);

    PadState pad;
    memset(&pad, 0, sizeof(pad));

    Toast toast;
    memset(&toast, 0, sizeof(toast));
    toast.anim_y = SCREEN_H + 16.0f;
    toast_show(&toast, "Melaliproject v2.0 siap! Gunakan [L1/R1] & tekan [X] Apply.");

    int page_idx   = 0; /* 0=Overclock, 1=Settings, 2=Monitor, 3=About, 4=Exit */
    int zone       = ZONE_SIDEBAR;
    int set_row    = 0;
    int preset_row = cfg.preset_id;
    int cfg_row    = 0;
    int frame_cnt  = 0;
    int probe_done = 0;

    float time_s      = 0.0f;
    float poll_accum  = 0.0f;
    float sec_accum   = 0.0f;
    float sb_anim_y   = 84.0f;
    float set_anim_y  = 269.0f;
    float pre_anim_y  = 271.0f;
    float clean_anim  = 0.0f;
    float apply_flash = 0.0f;

    float sw_anim[3] = {
        (float)cfg.xmb_debloat,
        (float)cfg.auto_clean_cache,
        (float)cfg.buzzer_led
    };

    char clock_str[32];
    format_clock_str(clock_str, sizeof(clock_str));
    char msg[160];

    while (g_running) {
        sysUtilCheckCallback();
        pad_poll(&pad);

        const float dt = 1.0f / 60.0f;
        time_s     += dt;
        poll_accum += dt;
        sec_accum  += dt;
        frame_cnt++;

        if (!probe_done && frame_cnt >= 5) {
            probe_done = 1;
            oc_engine_deferred_probe(&cfg, &tel);
            preset_row = cfg.preset_id;
        }

        if (sec_accum >= 1.0f) {
            sec_accum -= 1.0f;
            tel.uptime_sec++;
            format_clock_str(clock_str, sizeof(clock_str));
        }

        if (probe_done && poll_accum >= 2.0f) {
            poll_accum = 0.0f;
            oc_telemetry_poll(&tel, &cfg);
        }

        /* Global Quick Actions */
        if (pad.pressed & BTN_F_START) {
            oc_apply_all(&cfg, &tel, msg, sizeof(msg));
            apply_flash = 1.0f;
            toast_show(&toast, msg);
        }
        if (pad.pressed & BTN_F_SQUARE) {
            oc_clean_caches(&tel, msg, sizeof(msg));
            if (cfg.buzzer_led) oc_ring_buzzer(1);
            clean_anim = 0.05f;
            toast_show(&toast, msg);
        }
        if (pad.pressed & BTN_F_TRIANGLE) {
            oc_restore_stock(&cfg, &tel, msg, sizeof(msg));
            preset_row = PRESET_DEFAULT;
            toast_show(&toast, msg);
        }

        /* Zone Cycling with L1 / R1 */
        if (page_idx == 0) {
            if (pad.pressed & BTN_F_R1) zone = (zone + 1) % 4;
            if (pad.pressed & BTN_F_L1) zone = (zone + 3) % 4;
        } else if (page_idx == 1 || page_idx == 2) {
            if (pad.pressed & (BTN_F_R1 | BTN_F_L1)) {
                zone = (zone == ZONE_SIDEBAR) ? ZONE_SETTINGS : ZONE_SIDEBAR;
            }
        }

        if (pad.pressed & BTN_F_CIRCLE) {
            if (zone != ZONE_SIDEBAR) {
                zone = ZONE_SIDEBAR;
            } else if (page_idx != 0) {
                page_idx = 0;
            }
        }

        /* Sidebar Navigation */
        if (zone == ZONE_SIDEBAR) {
            if (pad.pressed & BTN_F_UP)   page_idx = (page_idx + 4) % 5;
            if (pad.pressed & BTN_F_DOWN) page_idx = (page_idx + 1) % 5;
            if (pad.pressed & (BTN_F_RIGHT | BTN_F_CROSS)) {
                if (page_idx == 4) {
                    if (pad.pressed & BTN_F_CROSS) g_running = 0;
                } else if (page_idx != 3) {
                    zone = ZONE_SETTINGS;
                }
            }
        } else if (page_idx == 0) {
            /* Page 0: Overclock */
            if (zone == ZONE_SETTINGS) {
                if (pad.pressed & BTN_F_UP)   set_row = (set_row + 3) % 4;
                if (pad.pressed & BTN_F_DOWN) set_row = (set_row + 1) % 4;

                int d = 0;
                if (pad.pressed & BTN_F_LEFT)  d = -1;
                if (pad.pressed & BTN_F_RIGHT) d = +1;
                if (d != 0) {
                    if (set_row == 0)      cfg.rsx_tier     = (cfg.rsx_tier + RSX_TIER_COUNT + d) % RSX_TIER_COUNT;
                    else if (set_row == 1) cfg.fan_opt      = (cfg.fan_opt + FAN_OPT_COUNT + d) % FAN_OPT_COUNT;
                    else if (set_row == 2) cfg.ram_opt      = (cfg.ram_opt + RAM_OPT_COUNT + d) % RAM_OPT_COUNT;
                    else if (set_row == 3) cfg.fps_hud_mode = (cfg.fps_hud_mode + FPS_HUD_COUNT + d) % FPS_HUD_COUNT;
                    cfg.preset_id = PRESET_CUSTOM;
                    preset_row    = PRESET_CUSTOM;
                }
                if (pad.pressed & BTN_F_CROSS) {
                    oc_apply_all(&cfg, &tel, msg, sizeof(msg));
                    apply_flash = 1.0f;
                    toast_show(&toast, msg);
                }
            } else if (zone == ZONE_PRESET) {
                if (pad.pressed & BTN_F_UP)   preset_row = (preset_row + 3) % 4;
                if (pad.pressed & BTN_F_DOWN) preset_row = (preset_row + 1) % 4;
                if (pad.pressed & BTN_F_LEFT) zone = ZONE_SETTINGS;
                if (pad.pressed & BTN_F_CROSS) {
                    oc_select_preset(preset_row, &cfg);
                    oc_apply_all(&cfg, &tel, msg, sizeof(msg));
                    apply_flash = 1.0f;
                    toast_show(&toast, msg);
                }
            } else if (zone == ZONE_APPLY) {
                if (pad.pressed & BTN_F_UP) zone = ZONE_PRESET;
                if (pad.pressed & BTN_F_CROSS) {
                    oc_apply_all(&cfg, &tel, msg, sizeof(msg));
                    apply_flash = 1.0f;
                    toast_show(&toast, msg);
                }
            }
        } else if (page_idx == 1) {
            /* Page 1: Settings */
            if (pad.pressed & BTN_F_UP)   cfg_row = (cfg_row + 6) % 7;
            if (pad.pressed & BTN_F_DOWN) cfg_row = (cfg_row + 1) % 7;

            int d = 0;
            if (pad.pressed & BTN_F_LEFT)  d = -1;
            if (pad.pressed & BTN_F_RIGHT) d = +1;

            if (cfg_row == 0 && (pad.pressed & BTN_F_CROSS)) {
                int target_mode = tel.fps_plugin_active ? FPS_HUD_OFF : (cfg.fps_hud_mode ? cfg.fps_hud_mode : FPS_HUD_TOP_LEFT);
                cfg.fps_hud_mode = target_mode;
                oc_install_fps_plugin(target_mode, &tel, msg, sizeof(msg));
                oc_config_save(&cfg);
                if (cfg.buzzer_led) oc_ring_buzzer(1);
                toast_show(&toast, msg);
            } else if (cfg_row == 1 && (pad.pressed & BTN_F_CROSS)) {
                oc_install_fan_daemon(&cfg, &tel, msg, sizeof(msg));
                if (cfg.buzzer_led) oc_ring_buzzer(1);
                toast_show(&toast, msg);
            } else if (cfg_row == 2 && (d != 0 || (pad.pressed & BTN_F_CROSS))) {
                int step = (d < 0) ? -5 : 5;
                cfg.ingame_fan_boost = (cfg.ingame_fan_boost + 15 + step) % 15;
                oc_config_save(&cfg);
            } else if (cfg_row == 3 && (d != 0 || (pad.pressed & BTN_F_CROSS))) {
                int step = (d < 0) ? -1 : 1;
                cfg.fps_hud_mode = (cfg.fps_hud_mode + FPS_HUD_COUNT + step) % FPS_HUD_COUNT;
                oc_config_save(&cfg);
            } else if (cfg_row == 4 && (d != 0 || (pad.pressed & BTN_F_CROSS))) {
                cfg.xmb_debloat = !cfg.xmb_debloat;
                oc_config_save(&cfg);
            } else if (cfg_row == 5 && (d != 0 || (pad.pressed & BTN_F_CROSS))) {
                cfg.auto_clean_cache = !cfg.auto_clean_cache;
                oc_config_save(&cfg);
            } else if (cfg_row == 6 && (d != 0 || (pad.pressed & BTN_F_CROSS))) {
                cfg.buzzer_led = !cfg.buzzer_led;
                oc_config_save(&cfg);
            }
        } else if (page_idx == 2) {
            /* Page 2: Monitor */
            if (pad.pressed & BTN_F_CROSS) {
                oc_clean_caches(&tel, msg, sizeof(msg));
                if (cfg.buzzer_led) oc_ring_buzzer(1);
                clean_anim = 0.05f;
                toast_show(&toast, msg);
            }
        } else if (page_idx == 4) {
            if (pad.pressed & BTN_F_CROSS) g_running = 0;
        }

        /* Smooth 60 FPS Spring Animations */
        sb_anim_y  = ui_lerp(sb_anim_y,  84.0f  + (float)page_idx   * 48.0f, 0.24f);
        set_anim_y = ui_lerp(set_anim_y, 269.0f + (float)set_row    * 27.0f, 0.26f);
        pre_anim_y = ui_lerp(pre_anim_y, 271.0f + (float)preset_row * 31.0f, 0.26f);

        sw_anim[0] = ui_lerp(sw_anim[0], (float)cfg.xmb_debloat,      0.24f);
        sw_anim[1] = ui_lerp(sw_anim[1], (float)cfg.auto_clean_cache, 0.24f);
        sw_anim[2] = ui_lerp(sw_anim[2], (float)cfg.buzzer_led,       0.24f);

        if (apply_flash > 0.0f) {
            apply_flash -= dt * 3.0f;
            if (apply_flash < 0.0f) apply_flash = 0.0f;
        }
        if (clean_anim > 0.0f) {
            clean_anim += dt * 1.4f;
            if (clean_anim >= 1.15f) clean_anim = 0.0f;
        }
        if (toast.timer > 0.0f) {
            toast.timer -= dt;
            toast.anim_y = ui_lerp(toast.anim_y, 474.0f, 0.22f);
        } else {
            toast.anim_y = ui_lerp(toast.anim_y, SCREEN_H + 16.0f, 0.16f);
        }

        /* ===== RENDER 60 FPS MONOCHROME PS3 XMB LUXURY FRAME ===== */
        ui_begin_frame(0x050608FFu);
        ui_draw_xmb_waves(time_s);

        draw_header(clock_str);
        draw_sidebar(page_idx, zone, sb_anim_y, time_s);

        if (page_idx == 0) {
            draw_page_overclock(&cfg, &tel, zone, set_row, preset_row, set_anim_y, pre_anim_y, apply_flash, time_s);
        } else if (page_idx == 1) {
            draw_page_settings(&cfg, &tel, zone, cfg_row, sw_anim);
        } else if (page_idx == 2) {
            draw_page_monitor(&tel, zone, clean_anim);
        } else if (page_idx == 3) {
            draw_page_about(&tel);
        } else {
            draw_page_exit(time_s);
        }

        draw_toast(&toast);
        ui_end_frame();
    }

    oc_engine_shutdown();
    ioPadEnd();
    return 0;
}
