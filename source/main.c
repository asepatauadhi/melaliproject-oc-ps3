#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>

#include <io/pad.h>
#include <sysutil/sysutil.h>
#include <sys/process.h>

#include "ui_gfx.h"
#include "ps3_oc_engine.h"

SYS_PROCESS_PARAM(1001, 0x100000);

/* Dark Titanium Cyber Telemetry Palette */
#define COL_CARD        ui_rgba(16, 22, 35, 232)
#define COL_CARD_HI     ui_rgba(22, 30, 48, 242)
#define COL_CARD_SUB    ui_rgba(11, 15, 25, 225)
#define COL_BORDER      ui_rgba(120, 155, 200, 42)
#define COL_DIVIDER     ui_rgba(255, 255, 255, 22)

#define COL_CYAN        ui_rgba(0, 240, 255, 255)
#define COL_VIOLET      ui_rgba(139, 92, 246, 255)
#define COL_EMERALD     ui_rgba(16, 185, 129, 255)
#define COL_AMBER       ui_rgba(245, 158, 11, 255)
#define COL_CRIMSON     ui_rgba(255, 46, 91, 255)

#define COL_TEXT_PRI    ui_rgba(245, 250, 255, 255)
#define COL_TEXT_SEC    ui_rgba(154, 170, 198, 255)
#define COL_TEXT_TER    ui_rgba(102, 118, 146, 255)

static volatile int g_running = 1;

static void sysutil_exit_callback(u64 status, u64 param, void *userdata) {
    (void)param;
    (void)userdata;
    if (status == SYSUTIL_EXIT_GAME) {
        g_running = 0;
    }
}

/* ==================== INPUT HANDLING ==================== */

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
    BTN_F_R1       = (1 << 9)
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
        if (ps->hold_timer > 20 && (ps->hold_timer % 5 == 0)) {
            ps->pressed |= (mask & (BTN_F_UP | BTN_F_DOWN | BTN_F_LEFT | BTN_F_RIGHT));
        }
    } else {
        ps->hold_timer = 0;
    }
}

/* ==================== TOAST & HELPERS ==================== */

typedef struct {
    char  text[160];
    u32   accent;
    float timer;
    float anim_y;
} Toast;

static void toast_show(Toast *t, const char *msg, u32 accent) {
    snprintf(t->text, sizeof(t->text), "%s", msg);
    t->accent = accent;
    t->timer  = 3.4f;
}

static u32 temp_color(int temp_c, u32 cool_col) {
    if (temp_c >= 72) return COL_CRIMSON;
    if (temp_c >= 65) return COL_AMBER;
    if (temp_c >= 58) return COL_EMERALD;
    return cool_col;
}

static const char *stability_grade(int score) {
    if (score >= 92) return "S+ ZERO-DROP";
    if (score >= 82) return "A  STABIL";
    if (score >= 68) return "B  HANGAT";
    return "C  PANAS!";
}

static const char *fan_mode_name(int mode) {
    if (mode == FAN_MODE_SYSCON)      return "SYSCON Default";
    if (mode == FAN_MODE_WEBMAN_AUTO) return "webMAN Dynamic Auto";
    return "Manual Anti-Throttle";
}

/* ==================== HEN GUIDE DATA ==================== */

typedef struct {
    const char *tab_label;
    const char *title;
    const char *badge;
    const char *lines[5];
    const char *tip;
} GuidePage;

static const GuidePage k_guides[4] = {
    {
        "1. Konsep HEN",
        "Cara Kerja FPS Stabilizer di PS3 HEN",
        "ARSITEKTUR",
        {
            "1. Di PS3 HEN (HFW), hypervisor LV1 terkunci sehingga clock RSX MHz",
            "   tidak bisa diubah live oleh aplikasi PKG apapun.",
            "2. Penyebab utama FPS drop & stutter di PS3 HEN adalah Thermal",
            "   Throttling, RAM penuh oleh plugin, dan HDD cache yang menumpuk.",
            "3. MelaliProject mengunci headroom suhu + bersihkan cache + sync webMAN!"
        },
        "Hasil: Frame pacing lebih konsisten & bebas drop parah saat game berat."
    },
    {
        "2. Profil Fan",
        "Memilih Profil Fan Terbaik Sesuai Seri PS3",
        "THERMAL",
        {
            "1. PS3 Super Slim (40xx/42xx/43xx): Cocok di BALANCED (42%) atau",
            "   TURBO FPS LOCK (52%) - suhu stabil di 52C - 59C.",
            "2. PS3 Slim (25xx/30xx): Sangat direkomendasikan TURBO (52%) atau",
            "   EXTREME (65%) saat main GTA V, TLOU, RDR & God of War.",
            "3. Mode Manual Lock via LV2 langsung aktif walau tanpa webMAN MOD."
        },
        "Tips: Jaga CELL & RSX selalu di bawah 65C untuk umur PS3 maksimal."
    },
    {
        "3. webMAN Sync",
        "Integrasi Otomatis dengan webMAN MOD",
        "PLUGIN SYNC",
        {
            "1. Jika webMAN MOD terpasang, MelaliProject otomatis mengirim perintah",
            "   via 127.0.0.1 agar kurva Fan & Min-RAM tetap aktif di dalam game.",
            "2. Mode MIN-RAM menghemat memori VSH sehingga game berat seperti",
            "   GTA V & TLOU tidak mudah freeze atau texture delay.",
            "3. Tekan [SEGITIGA] di aplikasi ini untuk toggle FPS Overlay in-game."
        },
        "Shortcut webMAN di XMB/Game: tahan START + SELECT untuk lihat FPS & Suhu."
    },
    {
        "4. Rawat PS3",
        "Checklist Anti-Drop Sebelum Main Game Berat",
        "CHECKLIST",
        {
            "1. Jalankan [Enable HEN] terlebih dahulu di XMB.",
            "2. Buka MelaliProject -> pilih TURBO FPS LOCK lalu tekan [X].",
            "3. Tunggu 10-15 detik sampai suhu CELL/RSX turun di bawah 58C.",
            "4. Tekan [KOTAK] seminggu sekali untuk purge sampah cache HDD.",
            "5. Keluar ke XMB (PS Button) lalu langsung luncurkan game favoritmu!"
        },
        "Saran Hardware: Ganti thermal paste tiap 1-2 tahun agar tetap dingin."
    }
};

/* ==================== RENDERING SECTIONS ==================== */

static void draw_header(int active_tab, float tab_anim_x, float time_s, const OcTelemetry *tel) {
    /* Top dark titanium header strip */
    ui_draw_rect(0.0f, 0.0f, SCREEN_W, 58.0f, ui_rgba(10, 14, 24, 232));
    ui_draw_rect_grad_h(0.0f, 57.0f, SCREEN_W, 1.5f, COL_CYAN, COL_VIOLET);

    /* Vector Hex Logo + Brand */
    ui_draw_hex_emblem(34.0f, 29.0f, 17.5f, time_s);
    ui_draw_text(60.0f, 11.0f, 0.84f, COL_TEXT_PRI, "MelaliProject");
    ui_draw_text(60.0f, 34.0f, 0.44f, COL_CYAN, "PS3 HEN OVERCLOCK & FPS STABILIZER");

    /* Segmented Cyber Navigation Tabs */
    static const char *k_tabs[4] = { "DASHBOARD", "TUNER", "MONITOR", "HEN GUIDE" };
    float nav_x = 342.0f;
    float nav_y = 13.0f;
    float tab_w = 96.0f;
    float nav_h = 32.0f;

    ui_draw_rounded_rect(nav_x - 4.0f, nav_y - 2.0f, tab_w * 4.0f + 8.0f, nav_h + 4.0f, 10.0f, ui_rgba(16, 22, 36, 235));
    ui_draw_rounded_border(nav_x - 4.0f, nav_y - 2.0f, tab_w * 4.0f + 8.0f, nav_h + 4.0f, 10.0f, COL_BORDER);

    /* Smooth animated neon tab indicator */
    float pill_x = nav_x + tab_anim_x * tab_w;
    ui_draw_rounded_rect(pill_x, nav_y, tab_w, nav_h, 8.0f, ui_rgba(0, 240, 255, 36));
    ui_draw_rounded_border(pill_x, nav_y, tab_w, nav_h, 8.0f, ui_with_alpha(COL_CYAN, 0.85f));
    ui_draw_rect_grad_h(pill_x + 12.0f, nav_y + nav_h - 2.0f, tab_w - 24.0f, 2.0f, COL_CYAN, COL_VIOLET);

    for (int i = 0; i < 4; i++) {
        float cx = nav_x + (float)i * tab_w + tab_w * 0.5f;
        u32 tc = (i == active_tab) ? COL_TEXT_PRI : COL_TEXT_SEC;
        ui_draw_text_centered(cx, nav_y + 9.0f, 0.48f, tc, k_tabs[i]);
    }

    /* Right HEN Status Badge */
    float bx = 746.0f;
    ui_draw_rounded_rect(bx, 16.0f, 82.0f, 26.0f, 13.0f, ui_rgba(16, 185, 129, 28));
    ui_draw_rounded_border(bx, 16.0f, 82.0f, 26.0f, 13.0f, ui_with_alpha(COL_EMERALD, 0.75f));
    ui_draw_circle(bx + 13.0f, 29.0f, 3.8f, COL_EMERALD, 10);
    ui_draw_text(bx + 22.0f, 22.0f, 0.45f, COL_TEXT_PRI, tel->hen_detected ? "PS3 HEN" : "PS3 LV2");
}

static void draw_footer(int active_tab) {
    ui_draw_rect(0.0f, 472.0f, SCREEN_W, 40.0f, ui_rgba(9, 13, 22, 238));
    ui_draw_rect(0.0f, 472.0f, SCREEN_W, 1.0f, COL_DIVIDER);

    const char *hint = "[L1/R1] Ganti Tab   |   [X] Aktifkan Profil   |   [KOTAK] Bersihkan Cache   |   [SEGITIGA] FPS HUD   |   [O] Reset SYSCON";
    if (active_tab == 1) {
        hint = "[L1/R1] Tab   |   [ATAS/BAWAH] Pilih   |   [KIRI/KANAN] Atur Nilai   |   [X] Terapkan & Simpan   |   [O] SYSCON";
    } else if (active_tab == 2) {
        hint = "[L1/R1] Tab   |   [X] / [KOTAK] Jalankan HDD Cache Purge Sekarang   |   [SEGITIGA] Toggle FPS HUD";
    } else if (active_tab == 3) {
        hint = "[L1/R1] Tab   |   [KIRI/KANAN] Ganti Langkah Panduan   |   [KOTAK] Clean Cache   |   [PS] Keluar ke XMB";
    }
    ui_draw_text_centered(SCREEN_W * 0.5f, 484.0f, 0.46f, COL_TEXT_SEC, hint);
}

static void draw_toast(const Toast *t) {
    if (t->timer <= 0.0f && t->anim_y >= SCREEN_H + 8.0f) return;
    float tw = ui_measure_text(t->text, 0.52f) + 46.0f;
    if (tw < 220.0f) tw = 220.0f;
    if (tw > 760.0f) tw = 760.0f;
    float tx = (SCREEN_W - tw) * 0.5f;
    float ty = t->anim_y;

    ui_draw_rounded_rect(tx + 2.0f, ty + 4.0f, tw, 34.0f, 17.0f, ui_rgba(0, 0, 0, 165));
    ui_draw_rounded_rect(tx, ty, tw, 34.0f, 17.0f, ui_rgba(12, 18, 32, 250));
    ui_draw_rounded_border(tx, ty, tw, 34.0f, 17.0f, t->accent);
    ui_draw_circle(tx + 17.0f, ty + 17.0f, 4.8f, t->accent, 12);
    ui_draw_text(tx + 30.0f, ty + 10.0f, 0.52f, COL_TEXT_PRI, t->text);
}

static void draw_tab_dashboard(const OcConfig *cfg, const OcTelemetry *tel,
                               int selected_profile,
                               float disp_cell, float disp_rsx, float disp_fan, float disp_score) {
    /* ===== LEFT TOP: LIVE CYBER TELEMETRY GAUGES ===== */
    ui_draw_cyber_card(22.0f, 70.0f, 452.0f, 186.0f, 14.0f, COL_CARD, COL_BORDER, COL_CYAN, 0);
    ui_draw_text(38.0f, 80.0f, 0.50f, COL_CYAN, "LIVE HARDWARE TELEMETRY");
    ui_draw_text_right(458.0f, 81.0f, 0.44f, COL_TEXT_TER, "LV2 SYSCALL 383 / 409");

    char v_cell[16], v_rsx[16], v_fan[16];
    snprintf(v_cell, sizeof(v_cell), "%d", (int)(disp_cell + 0.5f));
    snprintf(v_rsx,  sizeof(v_rsx),  "%d", (int)(disp_rsx + 0.5f));
    snprintf(v_fan,  sizeof(v_fan),  "%d", (int)(disp_fan + 0.5f));

    u32 c_cell = temp_color(tel->cell_temp_c, COL_CYAN);
    u32 c_rsx  = temp_color(tel->rsx_temp_c,  COL_VIOLET);
    u32 c_fan  = (tel->fan_duty_pct >= 50) ? COL_CYAN : COL_EMERALD;

    ui_draw_radial_gauge(100.0f, 168.0f, 56.0f, (disp_cell - 30.0f) / 55.0f, COL_CYAN, c_cell, v_cell, "DEG C", "CELL CPU");
    ui_draw_radial_gauge(248.0f, 168.0f, 56.0f, (disp_rsx  - 30.0f) / 55.0f, COL_VIOLET, c_rsx, v_rsx, "DEG C", "RSX GPU");
    ui_draw_radial_gauge(396.0f, 168.0f, 56.0f, disp_fan / 100.0f, COL_EMERALD, c_fan, v_fan, "% DUTY", "COOLING FAN");

    /* ===== LEFT BOTTOM: ANTI-DROP STABILITY & SYSTEM PILLS ===== */
    ui_draw_cyber_card(22.0f, 268.0f, 452.0f, 190.0f, 14.0f, COL_CARD, COL_BORDER, COL_VIOLET, 0);
    ui_draw_text(38.0f, 280.0f, 0.50f, COL_TEXT_PRI, "STABILITY & ANTI-THROTTLE INDEX");

    u32 score_col = (tel->stability_score >= 82) ? COL_EMERALD : ((tel->stability_score >= 68) ? COL_AMBER : COL_CRIMSON);
    char score_buf[32];
    snprintf(score_buf, sizeof(score_buf), "%d%%  %s", tel->stability_score, stability_grade(tel->stability_score));
    ui_draw_text_right(458.0f, 280.0f, 0.50f, score_col, score_buf);

    ui_draw_progress_bar(38.0f, 306.0f, 420.0f, 12.0f, disp_score / 100.0f,
                         ui_rgba(24, 32, 50, 235), COL_CYAN, score_col);

    /* 3 Compact Metric Sub-Cards */
    float sx = 38.0f;
    float sw = 132.0f;
    float sy = 330.0f;
    float sh = 62.0f;

    /* RAM Card */
    ui_draw_rounded_rect(sx, sy, sw, sh, 10.0f, COL_CARD_SUB);
    ui_draw_rounded_border(sx, sy, sw, sh, 10.0f, COL_BORDER);
    ui_draw_text(sx + 10.0f, sy + 9.0f, 0.42f, COL_TEXT_TER, "PS3 USER RAM");
    char ram_s[32];
    snprintf(ram_s, sizeof(ram_s), "%d / %d MB", tel->ram_used_mb, tel->ram_total_mb);
    ui_draw_text(sx + 10.0f, sy + 28.0f, 0.52f, COL_TEXT_PRI, ram_s);
    ui_draw_text(sx + 10.0f, sy + 45.0f, 0.39f, cfg->webman_min_ram ? COL_EMERALD : COL_TEXT_SEC,
                 cfg->webman_min_ram ? "MIN-RAM: ON" : "RAM: STANDARD");

    /* HDD Card */
    sx += sw + 12.0f;
    ui_draw_rounded_rect(sx, sy, sw, sh, 10.0f, COL_CARD_SUB);
    ui_draw_rounded_border(sx, sy, sw, sh, 10.0f, COL_BORDER);
    ui_draw_text(sx + 10.0f, sy + 9.0f, 0.42f, COL_TEXT_TER, "HDD0 FREE SPACE");
    char hdd_s[32];
    snprintf(hdd_s, sizeof(hdd_s), "%.1f GB", tel->hdd_free_gb);
    ui_draw_text(sx + 10.0f, sy + 28.0f, 0.54f, COL_CYAN, hdd_s);
    char cln_s[32];
    snprintf(cln_s, sizeof(cln_s), "Purged: %d files", tel->total_cleaned_files);
    ui_draw_text(sx + 10.0f, sy + 45.0f, 0.39f, COL_TEXT_SEC, cln_s);

    /* webMAN Sync Card */
    sx += sw + 12.0f;
    ui_draw_rounded_rect(sx, sy, sw, sh, 10.0f, COL_CARD_SUB);
    ui_draw_rounded_border(sx, sy, sw, sh, 10.0f, COL_BORDER);
    ui_draw_text(sx + 10.0f, sy + 9.0f, 0.42f, COL_TEXT_TER, "WEBMAN MOD SYNC");
    const char *wm_st = tel->webman_http_online ? "ONLINE" : (tel->webman_installed ? "INSTALLED" : "LV2 DIRECT");
    u32 wm_col = tel->webman_http_online ? COL_EMERALD : (tel->webman_installed ? COL_CYAN : COL_AMBER);
    ui_draw_text(sx + 10.0f, sy + 28.0f, 0.52f, wm_col, wm_st);
    ui_draw_text(sx + 10.0f, sy + 45.0f, 0.39f, COL_TEXT_SEC,
                 cfg->vsh_fps_hud ? "FPS HUD: READY" : "FPS HUD: OFF");

    /* Quick Hardware Status Footer Strip */
    char mode_line[96];
    snprintf(mode_line, sizeof(mode_line), "Policy Aktif: %s  |  Peak CELL %dC / RSX %dC",
             (tel->fan_mode_raw == 2) ? "MANUAL ANTI-THROTTLE" : "SYSCON AUTO",
             tel->peak_cell_c, tel->peak_rsx_c);
    ui_draw_rounded_rect(38.0f, 406.0f, 420.0f, 36.0f, 9.0f, ui_rgba(0, 240, 255, 16));
    ui_draw_rounded_border(38.0f, 406.0f, 420.0f, 36.0f, 9.0f, ui_rgba(0, 240, 255, 55));
    ui_draw_text(50.0f, 417.0f, 0.46f, COL_TEXT_PRI, mode_line);

    /* ===== RIGHT COLUMN: 4 PRO-TUNED BOOST PROFILES ===== */
    ui_draw_text(490.0f, 74.0f, 0.56f, COL_TEXT_PRI, "BOOST PROFILES");
    ui_draw_text_right(824.0f, 76.0f, 0.44f, COL_CYAN, "Tekan [X] untuk Aktifkan");

    static const u32 k_prof_accent[4] = {
        0x10B981FFu, /* Emerald */
        0x00F0FFFFu, /* Cyan */
        0x8B5CF6FFu, /* Violet */
        0xFF2E5BFFu  /* Crimson */
    };

    float py = 100.0f;
    for (int i = 0; i < 4; i++) {
        const OcPresetInfo *p = &g_oc_presets[i];
        int is_sel = (i == selected_profile);
        int is_act = (cfg->active_profile == i);
        u32 acc = k_prof_accent[i];

        ui_draw_cyber_card(488.0f, py, 338.0f, 80.0f, 12.0f,
                           is_sel ? COL_CARD_HI : COL_CARD,
                           COL_BORDER, acc, is_sel);

        ui_draw_text(504.0f, py + 11.0f, 0.60f, is_sel ? COL_TEXT_PRI : ui_rgba(220, 230, 246, 240), p->name);

        /* Tag pill on top right */
        float tag_w = ui_measure_text(p->tag, 0.42f) + 16.0f;
        ui_draw_rounded_rect(814.0f - tag_w, py + 11.0f, tag_w, 20.0f, 10.0f, ui_with_alpha(acc, 0.22f));
        ui_draw_rounded_border(814.0f - tag_w, py + 11.0f, tag_w, 20.0f, 10.0f, ui_with_alpha(acc, 0.72f));
        ui_draw_text_centered(814.0f - tag_w * 0.5f, py + 15.0f, 0.42f, acc, p->tag);

        ui_draw_text(504.0f, py + 38.0f, 0.43f, COL_TEXT_SEC, p->desc);

        /* Active status indicator bottom-left */
        if (is_act) {
            ui_draw_circle(510.0f, py + 64.0f, 3.6f, COL_EMERALD, 10);
            ui_draw_text(520.0f, py + 58.0f, 0.42f, COL_EMERALD, "ACTIVE PROFILE");
        } else if (is_sel) {
            ui_draw_text(504.0f, py + 58.0f, 0.42f, acc, "> Tekan [X] untuk terapkan profil ini");
        } else {
            ui_draw_text(504.0f, py + 58.0f, 0.40f, COL_TEXT_TER,
                         p->min_ram ? "Includes: Min-RAM + Cache Purge" : "Includes: Thermal Control");
        }

        py += 90.0f;
    }
}

static void draw_tab_tuner(const OcConfig *cfg, int sel_row, const float sw_anim[4]) {
    ui_draw_cyber_card(24.0f, 70.0f, 800.0f, 388.0f, 14.0f, COL_CARD, COL_BORDER, COL_CYAN, 0);
    ui_draw_text(42.0f, 82.0f, 0.60f, COL_TEXT_PRI, "CUSTOM FAN & ANTI-DROP ENGINE TUNER");
    ui_draw_text_right(806.0f, 85.0f, 0.44f, COL_CYAN, "Gunakan [KIRI/KANAN] untuk ubah, [X] Terapkan");

    float ry = 112.0f;
    float rh = 35.0f;
    float rw = 768.0f;

    /* Row 0: Fan Mode */
    int f0 = (sel_row == 0);
    ui_draw_rounded_rect(40.0f, ry, rw, rh, 9.0f, f0 ? COL_CARD_HI : COL_CARD_SUB);
    ui_draw_rounded_border(40.0f, ry, rw, rh, 9.0f, f0 ? COL_CYAN : COL_BORDER);
    ui_draw_text(54.0f, ry + 10.0f, 0.50f, COL_TEXT_PRI, "1. Mode Kontrol Fan");
    char mode_v[64];
    snprintf(mode_v, sizeof(mode_v), "<  %s  >", fan_mode_name(cfg->fan_mode));
    ui_draw_text_right(792.0f, ry + 10.0f, 0.50f, COL_CYAN, mode_v);
    ry += 41.0f;

    /* Row 1: Manual Fan % Slider */
    int f1 = (sel_row == 1);
    ui_draw_rounded_rect(40.0f, ry, rw, rh, 9.0f, f1 ? COL_CARD_HI : COL_CARD_SUB);
    ui_draw_rounded_border(40.0f, ry, rw, rh, 9.0f, f1 ? COL_CYAN : COL_BORDER);
    ui_draw_text(54.0f, ry + 10.0f, 0.50f, COL_TEXT_PRI, "2. Manual Fan Lock Speed (Safe 25% - 85%)");
    ui_draw_slider(455.0f, ry + 7.0f, 265.0f, 21.0f, (float)(cfg->manual_fan_pct - 25) / 60.0f, COL_CYAN, COL_VIOLET, f1);
    char fan_v[24];
    snprintf(fan_v, sizeof(fan_v), "%d%%", cfg->manual_fan_pct);
    ui_draw_text_right(792.0f, ry + 10.0f, 0.52f, COL_TEXT_PRI, fan_v);
    ry += 41.0f;

    /* Row 2: Target Temp Slider */
    int f2 = (sel_row == 2);
    ui_draw_rounded_rect(40.0f, ry, rw, rh, 9.0f, f2 ? COL_CARD_HI : COL_CARD_SUB);
    ui_draw_rounded_border(40.0f, ry, rw, rh, 9.0f, f2 ? COL_CYAN : COL_BORDER);
    ui_draw_text(54.0f, ry + 10.0f, 0.50f, COL_TEXT_PRI, "3. Target Suhu Dynamic (50C - 72C)");
    ui_draw_slider(455.0f, ry + 7.0f, 265.0f, 21.0f, (float)(cfg->target_temp_c - 50) / 22.0f, COL_EMERALD, COL_AMBER, f2);
    char tmp_v[24];
    snprintf(tmp_v, sizeof(tmp_v), "%d C", cfg->target_temp_c);
    ui_draw_text_right(792.0f, ry + 10.0f, 0.52f, COL_TEXT_PRI, tmp_v);
    ry += 41.0f;

    /* Rows 3..6: 4 Toggle Switches */
    static const char *k_sw_labels[4] = {
        "4. Mode Hemat RAM (Optimal untuk GTA V / TLOU)",
        "5. Tanda VSH In-Game FPS & Temp Overlay",
        "6. Auto Bersihkan HDD Cache setiap Apply Profil",
        "7. Suara Beep Hardware PS3 (Syscall 392)"
    };
    static const u32 k_sw_cols[4] = {
        0x00F0FFFFu, 0x8B5CF6FFu, 0x10B981FFu, 0xF59E0BFFu
    };

    for (int i = 0; i < 4; i++) {
        int focused = (sel_row == 3 + i);
        ui_draw_rounded_rect(40.0f, ry, rw, rh, 9.0f, focused ? COL_CARD_HI : COL_CARD_SUB);
        ui_draw_rounded_border(40.0f, ry, rw, rh, 9.0f, focused ? k_sw_cols[i] : COL_BORDER);
        ui_draw_text(54.0f, ry + 10.0f, 0.49f, COL_TEXT_PRI, k_sw_labels[i]);
        ui_draw_switch(742.0f, ry + 6.0f, 48.0f, 23.0f, sw_anim[i], k_sw_cols[i]);
        ry += 40.0f;
    }

    /* Row 7: Big Glowing Apply CTA */
    int f_apply = (sel_row == 7);
    u32 btn_l = f_apply ? COL_CYAN : ui_rgba(0, 170, 200, 185);
    u32 btn_r = f_apply ? COL_VIOLET : ui_rgba(95, 65, 190, 185);
    ui_draw_rounded_rect(40.0f, ry + 6.0f, rw, 35.0f, 11.0f, btn_l);
    ui_draw_rect_grad_h(48.0f, ry + 6.0f, rw - 16.0f, 35.0f, btn_l, btn_r);
    ui_draw_rounded_border(40.0f, ry + 6.0f, rw, 35.0f, 11.0f, f_apply ? COL_TEXT_PRI : ui_rgba(255, 255, 255, 70));
    ui_draw_text_centered(424.0f, ry + 15.0f, 0.54f, ui_rgba(8, 12, 22, 255),
                          "[X]  TERAPKAN & SIMPAN KONFIGURASI CUSTOM");
}

static void draw_tab_monitor(const OcTelemetry *tel, float clean_anim) {
    /* ===== TOP: LIVE DUAL-TRACE THERMAL WAVEFORM ===== */
    ui_draw_cyber_card(22.0f, 70.0f, 804.0f, 226.0f, 14.0f, COL_CARD, COL_BORDER, COL_CYAN, 0);
    ui_draw_text(38.0f, 82.0f, 0.56f, COL_TEXT_PRI, "LIVE THERMAL WAVEFORM TELEMETRY");

    /* Legend pills top right */
    char leg[128];
    snprintf(leg, sizeof(leg), "CELL: %dC (Peak %dC)   |   RSX: %dC (Peak %dC)   |   FAN: %d%%",
             tel->cell_temp_c, tel->peak_cell_c, tel->rsx_temp_c, tel->peak_rsx_c, tel->fan_duty_pct);
    ui_draw_text_right(810.0f, 84.0f, 0.45f, COL_CYAN, leg);

    /* Plot Area */
    float gx = 68.0f, gy = 112.0f, gw = 736.0f, gh = 158.0f;
    ui_draw_rounded_rect(gx, gy, gw, gh, 8.0f, COL_CARD_SUB);
    ui_draw_rounded_border(gx, gy, gw, gh, 8.0f, COL_BORDER);

    /* Reference temperature gridlines: 85C, 70C, 55C, 40C */
    static const int k_ref_t[4] = { 85, 70, 55, 40 };
    for (int i = 0; i < 4; i++) {
        float ly = gy + gh - ((float)(k_ref_t[i] - 30) / 60.0f) * gh;
        u32 lc = (k_ref_t[i] == 70) ? ui_rgba(255, 46, 91, 70) : ui_rgba(255, 255, 255, 18);
        ui_draw_line(gx, ly, gx + gw, ly, lc);
        char lbl[12];
        snprintf(lbl, sizeof(lbl), "%dC", k_ref_t[i]);
        ui_draw_text_right(gx - 8.0f, ly - 6.0f, 0.40f, (k_ref_t[i] == 70) ? COL_CRIMSON : COL_TEXT_TER, lbl);
    }

    /* Draw Fan Duty trace, RSX trace, and CELL trace */
    ui_draw_sparkline(gx + 4.0f, gy + 4.0f, gw - 8.0f, gh - 8.0f,
                      tel->hist_fan, tel->hist_count, 0.0f, 100.0f,
                      ui_with_alpha(COL_EMERALD, 0.60f), ui_rgba(16, 185, 129, 24));
    ui_draw_sparkline(gx + 4.0f, gy + 4.0f, gw - 8.0f, gh - 8.0f,
                      tel->hist_rsx, tel->hist_count, 30.0f, 90.0f,
                      COL_VIOLET, ui_rgba(139, 92, 246, 48));
    ui_draw_sparkline(gx + 4.0f, gy + 4.0f, gw - 8.0f, gh - 8.0f,
                      tel->hist_cell, tel->hist_count, 30.0f, 90.0f,
                      COL_CYAN, ui_rgba(0, 240, 255, 52));

    ui_draw_text(68.0f, 275.0f, 0.40f, COL_CYAN, "-- CELL CPU (C)");
    ui_draw_text(192.0f, 275.0f, 0.40f, COL_VIOLET, "-- RSX GPU (C)");
    ui_draw_text(312.0f, 275.0f, 0.40f, COL_EMERALD, "-- FAN DUTY (%)");
    ui_draw_text_right(804.0f, 275.0f, 0.40f, COL_CRIMSON, "Garis Merah = 70C Throttle Warning");

    /* ===== BOTTOM LEFT: SAFE HDD CACHE & STUTTER CLEANER ===== */
    ui_draw_cyber_card(22.0f, 308.0f, 412.0f, 150.0f, 14.0f, COL_CARD, COL_BORDER, COL_EMERALD, 1);
    ui_draw_text(38.0f, 320.0f, 0.54f, COL_EMERALD, "HDD STUTTER & CACHE PURGE");
    ui_draw_text(38.0f, 344.0f, 0.43f, COL_TEXT_SEC, "Target Aman: /tmp/explore, /tmp/wmtmp, /tmp/np, /vsh/task");
    ui_draw_text(38.0f, 362.0f, 0.42f, COL_TEXT_TER, "100% Aman - Tidak pernah menyentuh Save Game, HEN, atau Game Data.");

    char st_cln[96];
    snprintf(st_cln, sizeof(st_cln), "Terakhir: %d file (%.2f MB)   |   Total Sesi: %d file (%.2f MB)",
             tel->last_cleaned_files, tel->last_cleaned_mb,
             tel->total_cleaned_files, tel->total_cleaned_mb);
    ui_draw_text(38.0f, 384.0f, 0.44f, COL_TEXT_PRI, st_cln);

    if (clean_anim > 0.01f) {
        ui_draw_progress_bar(38.0f, 412.0f, 380.0f, 12.0f, clean_anim, ui_rgba(24, 34, 52, 235), COL_CYAN, COL_EMERALD);
    } else {
        ui_draw_rounded_rect(38.0f, 408.0f, 380.0f, 34.0f, 9.0f, ui_rgba(16, 185, 129, 36));
        ui_draw_rounded_border(38.0f, 408.0f, 380.0f, 34.0f, 9.0f, COL_EMERALD);
        ui_draw_text_centered(228.0f, 418.0f, 0.50f, COL_TEXT_PRI, "[X]  BERSIHKAN CACHE HDD SEKARANG");
    }

    /* ===== BOTTOM RIGHT: THERMAL HEADROOM DIAGNOSTICS ===== */
    ui_draw_cyber_card(446.0f, 308.0f, 380.0f, 150.0f, 14.0f, COL_CARD, COL_BORDER, COL_VIOLET, 0);
    ui_draw_text(462.0f, 320.0f, 0.54f, COL_VIOLET, "THERMAL HEADROOM DIAGNOSTICS");

    int max_t = (tel->cell_temp_c > tel->rsx_temp_c) ? tel->cell_temp_c : tel->rsx_temp_c;
    int delta = 70 - max_t;
    char d1[64], d2[64], d3[64], d4[64];
    snprintf(d1, sizeof(d1), "Headroom < 70C : %+d C (%s)", delta, (delta >= 8) ? "OPTIMAL" : "NAIKKAN FAN");
    snprintf(d2, sizeof(d2), "LV2 Fan Policy : %s (0x%02X)", (tel->fan_mode_raw == 2) ? "MANUAL LOCK" : "SYSCON", tel->fan_duty_raw);
    snprintf(d3, sizeof(d3), "Durasi Monitor : %02d:%02d menit", tel->uptime_sec / 60, tel->uptime_sec % 60);
    snprintf(d4, sizeof(d4), "Environment    : PS3 HEN (LV2 Active)");

    ui_draw_text(462.0f, 350.0f, 0.44f, (delta >= 8) ? COL_EMERALD : COL_AMBER, d1);
    ui_draw_text(462.0f, 374.0f, 0.44f, COL_TEXT_PRI, d2);
    ui_draw_text(462.0f, 398.0f, 0.44f, COL_TEXT_SEC, d3);
    ui_draw_text(462.0f, 422.0f, 0.44f, COL_CYAN, d4);
}

static void draw_tab_guide(int step_idx) {
    if (step_idx < 0) step_idx = 0;
    if (step_idx > 3) step_idx = 3;
    const GuidePage *g = &k_guides[step_idx];

    /* Top Step Selector Strip */
    float sx = 24.0f;
    float sw = 192.0f;
    for (int i = 0; i < 4; i++) {
        int act = (i == step_idx);
        ui_draw_rounded_rect(sx, 72.0f, sw, 36.0f, 10.0f, act ? ui_rgba(0, 240, 255, 32) : COL_CARD);
        ui_draw_rounded_border(sx, 72.0f, sw, 36.0f, 10.0f, act ? COL_CYAN : COL_BORDER);
        ui_draw_text_centered(sx + sw * 0.5f, 83.0f, 0.48f, act ? COL_TEXT_PRI : COL_TEXT_SEC, k_guides[i].tab_label);
        sx += sw + 10.0f;
    }

    /* Main Guide Card */
    ui_draw_cyber_card(24.0f, 122.0f, 800.0f, 336.0f, 14.0f, COL_CARD, COL_BORDER, COL_CYAN, 1);

    float bw = ui_measure_text(g->badge, 0.44f) + 22.0f;
    ui_draw_rounded_rect(44.0f, 140.0f, bw, 22.0f, 11.0f, ui_rgba(139, 92, 246, 48));
    ui_draw_rounded_border(44.0f, 140.0f, bw, 22.0f, 11.0f, COL_VIOLET);
    ui_draw_text_centered(44.0f + bw * 0.5f, 145.0f, 0.44f, COL_TEXT_PRI, g->badge);

    ui_draw_text(44.0f, 174.0f, 0.72f, COL_TEXT_PRI, g->title);
    ui_draw_rect_grad_h(44.0f, 204.0f, 756.0f, 1.5f, COL_CYAN, ui_rgba(139, 92, 246, 30));

    float ly = 222.0f;
    for (int i = 0; i < 5; i++) {
        ui_draw_text(44.0f, ly, 0.52f, ui_rgba(222, 232, 248, 248), g->lines[i]);
        ly += 32.0f;
    }

    /* Bottom Tip Callout */
    ui_draw_rounded_rect(44.0f, 396.0f, 756.0f, 42.0f, 10.0f, ui_rgba(16, 185, 129, 22));
    ui_draw_rounded_border(44.0f, 396.0f, 756.0f, 42.0f, 10.0f, ui_with_alpha(COL_EMERALD, 0.75f));
    ui_draw_text(60.0f, 410.0f, 0.49f, COL_EMERALD, g->tip);
}

/* ==================== MAIN LOOP ==================== */

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    if (ui_init() < 0) {
        return -1;
    }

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
    toast_show(&toast, "MelaliProject OC siap! Pilih profil lalu tekan [X].", COL_CYAN);

    int active_tab   = 0;
    int sel_profile  = (cfg.active_profile >= 0 && cfg.active_profile < 4) ? cfg.active_profile : OC_PROFILE_TURBO;
    int tuner_row    = 0;
    int guide_step   = 0;
    int frame_count  = 0;
    int probe_done   = 0;

    float time_s     = 0.0f;
    float poll_accum = 0.0f;
    float sec_accum  = 0.0f;
    float tab_anim_x = 0.0f;
    float clean_anim = 0.0f;

    float disp_cell  = (float)(tel.cell_temp_c > 0 ? tel.cell_temp_c : 48);
    float disp_rsx   = (float)(tel.rsx_temp_c  > 0 ? tel.rsx_temp_c  : 50);
    float disp_fan   = (float)(tel.fan_duty_pct > 0 ? tel.fan_duty_pct : 35);
    float disp_score = (float)tel.stability_score;

    float sw_anim[4] = {
        (float)cfg.webman_min_ram,
        (float)cfg.vsh_fps_hud,
        (float)cfg.auto_clean_cache,
        (float)cfg.buzzer_feedback
    };

    char msg[160];

    while (g_running) {
        sysUtilCheckCallback();
        pad_poll(&pad);

        const float dt = 1.0f / 60.0f;
        time_s     += dt;
        poll_accum += dt;
        sec_accum  += dt;
        frame_count++;

        /* Defer initial disk/sensor probe until UI is already live on screen */
        if (!probe_done && frame_count >= 5) {
            probe_done = 1;
            oc_engine_deferred_probe(&cfg, &tel);
            if (cfg.active_profile >= 0 && cfg.active_profile < 4) {
                sel_profile = cfg.active_profile;
            }
        }

        if (sec_accum >= 1.0f) {
            sec_accum -= 1.0f;
            tel.uptime_sec++;
        }

        if (probe_done && poll_accum >= 2.0f) {
            poll_accum = 0.0f;
            oc_telemetry_poll(&tel, &cfg);
        }

        /* Global tab switching L1 / R1 */
        if (pad.pressed & BTN_F_L1) {
            active_tab = (active_tab + 3) % 4;
        }
        if (pad.pressed & BTN_F_R1) {
            active_tab = (active_tab + 1) % 4;
        }

        /* Global Quick Shortcuts */
        if (pad.pressed & BTN_F_SQUARE) {
            oc_clean_caches(&tel, msg, sizeof(msg));
            if (cfg.buzzer_feedback) oc_ring_buzzer(1);
            clean_anim = 0.05f;
            toast_show(&toast, msg, COL_EMERALD);
        }
        if (pad.pressed & BTN_F_TRIANGLE) {
            oc_toggle_fps_overlay(&cfg, &tel, msg, sizeof(msg));
            toast_show(&toast, msg, COL_VIOLET);
        }
        if (pad.pressed & BTN_F_CIRCLE) {
            oc_restore_syscon(&cfg, &tel, msg, sizeof(msg));
            sel_profile = OC_PROFILE_SILENT;
            toast_show(&toast, msg, COL_AMBER);
        }

        /* Tab-specific controls */
        if (active_tab == 0) {
            if (pad.pressed & BTN_F_UP)   sel_profile = (sel_profile + 3) % 4;
            if (pad.pressed & BTN_F_DOWN) sel_profile = (sel_profile + 1) % 4;
            if (pad.pressed & BTN_F_CROSS) {
                oc_apply_profile(sel_profile, &cfg, &tel, msg, sizeof(msg));
                toast_show(&toast, msg, COL_CYAN);
            }
        } else if (active_tab == 1) {
            if (pad.pressed & BTN_F_UP)   tuner_row = (tuner_row + 7) % 8;
            if (pad.pressed & BTN_F_DOWN) tuner_row = (tuner_row + 1) % 8;

            int delta = 0;
            if (pad.pressed & BTN_F_LEFT)  delta = -1;
            if (pad.pressed & BTN_F_RIGHT) delta = +1;

            if (tuner_row == 0 && delta != 0) {
                cfg.fan_mode = (cfg.fan_mode + 3 + delta) % 3;
            } else if (tuner_row == 1 && delta != 0) {
                cfg.manual_fan_pct += delta;
                if (cfg.manual_fan_pct < 25) cfg.manual_fan_pct = 25;
                if (cfg.manual_fan_pct > 85) cfg.manual_fan_pct = 85;
                cfg.fan_mode = FAN_MODE_MANUAL;
            } else if (tuner_row == 2 && delta != 0) {
                cfg.target_temp_c += delta;
                if (cfg.target_temp_c < 50) cfg.target_temp_c = 50;
                if (cfg.target_temp_c > 72) cfg.target_temp_c = 72;
                cfg.fan_mode = FAN_MODE_WEBMAN_AUTO;
            } else if (tuner_row == 3 && (delta != 0 || (pad.pressed & BTN_F_CROSS))) {
                cfg.webman_min_ram = !cfg.webman_min_ram;
            } else if (tuner_row == 4 && (delta != 0 || (pad.pressed & BTN_F_CROSS))) {
                cfg.vsh_fps_hud = !cfg.vsh_fps_hud;
            } else if (tuner_row == 5 && (delta != 0 || (pad.pressed & BTN_F_CROSS))) {
                cfg.auto_clean_cache = !cfg.auto_clean_cache;
            } else if (tuner_row == 6 && (delta != 0 || (pad.pressed & BTN_F_CROSS))) {
                cfg.buzzer_feedback = !cfg.buzzer_feedback;
            } else if (tuner_row == 7 && (pad.pressed & BTN_F_CROSS)) {
                cfg.active_profile = OC_PROFILE_CUSTOM;
                oc_apply_custom(&cfg, &tel, msg, sizeof(msg));
                toast_show(&toast, msg, COL_CYAN);
            }
        } else if (active_tab == 2) {
            if (pad.pressed & BTN_F_CROSS) {
                oc_clean_caches(&tel, msg, sizeof(msg));
                if (cfg.buzzer_feedback) oc_ring_buzzer(1);
                clean_anim = 0.05f;
                toast_show(&toast, msg, COL_EMERALD);
            }
        } else if (active_tab == 3) {
            if (pad.pressed & BTN_F_LEFT)  guide_step = (guide_step + 3) % 4;
            if (pad.pressed & BTN_F_RIGHT) guide_step = (guide_step + 1) % 4;
        }

        /* Smooth 60 FPS spring interpolations */
        tab_anim_x = ui_lerp(tab_anim_x, (float)active_tab, 0.22f);
        disp_cell  = ui_lerp(disp_cell,  (float)tel.cell_temp_c, 0.12f);
        disp_rsx   = ui_lerp(disp_rsx,   (float)tel.rsx_temp_c,  0.12f);
        disp_fan   = ui_lerp(disp_fan,   (float)tel.fan_duty_pct, 0.14f);
        disp_score = ui_lerp(disp_score, (float)tel.stability_score, 0.12f);

        sw_anim[0] = ui_lerp(sw_anim[0], (float)cfg.webman_min_ram, 0.24f);
        sw_anim[1] = ui_lerp(sw_anim[1], (float)cfg.vsh_fps_hud, 0.24f);
        sw_anim[2] = ui_lerp(sw_anim[2], (float)cfg.auto_clean_cache, 0.24f);
        sw_anim[3] = ui_lerp(sw_anim[3], (float)cfg.buzzer_feedback, 0.24f);

        if (clean_anim > 0.0f) {
            clean_anim += dt * 1.4f;
            if (clean_anim >= 1.15f) clean_anim = 0.0f;
        }

        if (toast.timer > 0.0f) {
            toast.timer -= dt;
            toast.anim_y = ui_lerp(toast.anim_y, 428.0f, 0.20f);
        } else {
            toast.anim_y = ui_lerp(toast.anim_y, SCREEN_H + 16.0f, 0.16f);
        }

        /* ===== RENDER FRAME ===== */
        ui_begin_frame(0x070A11FFu);
        ui_draw_cyber_grid(time_s);

        if (active_tab == 0) {
            draw_tab_dashboard(&cfg, &tel, sel_profile, disp_cell, disp_rsx, disp_fan, disp_score);
        } else if (active_tab == 1) {
            draw_tab_tuner(&cfg, tuner_row, sw_anim);
        } else if (active_tab == 2) {
            draw_tab_monitor(&tel, clean_anim);
        } else {
            draw_tab_guide(guide_step);
        }

        draw_header(active_tab, tab_anim_x, time_s, &tel);
        draw_footer(active_tab);
        draw_toast(&toast);

        ui_end_frame();
    }

    oc_engine_shutdown();
    ioPadEnd();
    return 0;
}
