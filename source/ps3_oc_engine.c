#include "ps3_oc_engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

#include <ppu-lv2.h>
#include <lv2/sysfs.h>
#include <sysmodule/sysmodule.h>

#define APP_USRDIR          "/dev_hdd0/game/MLOC00001/USRDIR"
#define CFG_FILE_PATH       "/dev_hdd0/game/MLOC00001/USRDIR/melali_oc.cfg"
#define BUNDLE_FPS_SPRX     "/dev_hdd0/game/MLOC00001/USRDIR/plugins/VshFpsCounter.sprx"
#define BUNDLE_WM_SPRX      "/dev_hdd0/game/MLOC00001/USRDIR/plugins/webftp_server_lite.sprx"

#define DST_PLUGINS_DIR     "/dev_hdd0/plugins"
#define DST_FPS_SPRX        "/dev_hdd0/plugins/VshFpsCounter.sprx"
#define DST_FPS_YAML        "/dev_hdd0/plugins/VshFpsCounter.yaml"
#define DST_WM_RES_DIR      "/dev_hdd0/tmp/wm_res"
#define DST_WM_FPS_SPRX     "/dev_hdd0/tmp/wm_res/VshFpsCounter.sprx"
#define DST_WM_FPS_YAML     "/dev_hdd0/tmp/wm_res/VshFpsCounter.yaml"
#define DST_WM_SPRX         "/dev_hdd0/plugins/webftp_server.sprx"
#define BOOT_PLUGINS_TXT    "/dev_hdd0/boot_plugins.txt"
#define WM_CONFIG_BIN       "/dev_hdd0/tmp/wm_config.bin"
#define WM_REQUEST_FILE     "/dev_hdd0/tmp/wm_request"

#define SC_COBRA_SYSCALL8   8
#define SC8_OP_IS_HEN       0x1337
#define SC_GET_USER_MEM     352
#define SC_GET_TEMPERATURE  383
#define SC_SET_LEDS         386
#define SC_SET_FAN_POLICY   389
#define SC_RING_BUZZER      392
#define SC_GET_FAN_POLICY   409

/* Verified exact WebmanCfg (1024 bytes) offsets */
#define WM_CFG_SIZE         1024
#define WM_OFF_REFR         32
#define WM_OFF_FOOT         33
#define WM_OFF_NOSS         329
#define WM_OFF_NOSND0       330
#define WM_OFF_MUSIC        333
#define WM_OFF_FANC         336
#define WM_OFF_MAN_SPEED    337
#define WM_OFF_DYN_TEMP     338
#define WM_OFF_MAN_RATE     339
#define WM_OFF_PS2_RATE     340
#define WM_OFF_MINFAN       342
#define WM_OFF_MAXFAN       344
#define WM_OFF_MAN_INGAME   345
#define WM_OFF_GPU_CORE     628
#define WM_OFF_GPU_VRAM     629
#define WM_OFF_GPU2_CORE    888
#define WM_OFF_GPU2_VRAM    889

typedef struct {
    u32 total_user_memory;
    u32 available_user_memory;
} Ps3MemInfo;

const int g_rsx_core_mhz[RSX_TIER_COUNT] = { 500, 550, 600, 650, 700 };
const int g_rsx_vram_mhz[RSX_TIER_COUNT] = { 650, 700, 750, 800, 850 };

const char *g_rsx_tier_labels[RSX_TIER_COUNT] = {
    "500 / 650 MHz (Stock)",
    "550 / 700 MHz (Safe)",
    "600 / 750 MHz (Perf)",
    "650 / 800 MHz (Extreme)",
    "700 / 850 MHz (Max)"
};

const char *g_fan_opt_labels[FAN_OPT_COUNT] = {
    "SYSCON (Stock)",
    "Auto 62C (In-Game)",
    "Auto 58C (In-Game)",
    "Manual 45% Lock",
    "Manual 55% Lock",
    "Manual 65% Lock",
    "Manual 75% Max"
};

const char *g_ram_opt_labels[RAM_OPT_COUNT] = {
    "Standard (896 KB)",
    "Lite Mode (512 KB)",
    "Min-RAM (320 KB Max)"
};

const char *g_fps_hud_labels[FPS_HUD_COUNT] = {
    "OFF (Disabled)",
    "ON - Top Left (L3+R3)",
    "ON - Top Right (L3+R3)",
    "ON - Bot Left (L3+R3)"
};

const char *g_preset_names[PRESET_COUNT] = {
    "Default (Stock)",
    "Performance",
    "Extreme",
    "Custom"
};

static int g_fs_loaded = 0;

/* ==================== PROPER PSL1GHT LV2 SYSCALL WRAPPERS ==================== */

static inline s32 sc_get_temperature(u32 dev, u32 *temp) {
    lv2syscall2(SC_GET_TEMPERATURE, (u64)dev, (u64)(uintptr_t)temp);
    return_to_user_prog(s32);
}

static inline s32 sc_get_fan_policy(u8 id, u8 *st, u8 *mode, u8 *speed, u8 *unk) {
    lv2syscall5(SC_GET_FAN_POLICY, (u64)id,
                (u64)(uintptr_t)st, (u64)(uintptr_t)mode,
                (u64)(uintptr_t)speed, (u64)(uintptr_t)unk);
    return_to_user_prog(s32);
}

static inline s32 sc_set_fan_policy(u8 id, u8 mode, u8 speed) {
    lv2syscall3(SC_SET_FAN_POLICY, (u64)id, (u64)mode, (u64)speed);
    return_to_user_prog(s32);
}

static inline s32 sc_ring_buzzer(u64 arg1, u64 arg2, u64 pattern) {
    lv2syscall3(SC_RING_BUZZER, arg1, arg2, pattern);
    return_to_user_prog(s32);
}

static inline s32 sc_set_leds(u64 color, u64 state) {
    lv2syscall2(SC_SET_LEDS, color, state);
    return_to_user_prog(s32);
}

static inline s32 sc_get_user_memory(Ps3MemInfo *mi) {
    lv2syscall1(SC_GET_USER_MEM, (u64)(uintptr_t)mi);
    return_to_user_prog(s32);
}

static inline s32 sc_check_is_hen(void) {
    lv2syscall1(SC_COBRA_SYSCALL8, SC8_OP_IS_HEN);
    return_to_user_prog(s32);
}

/* ==================== HARDWARE & FILE HELPERS ==================== */

static int lv2_get_temp(u32 sensor_id) {
    u32 temp = 0;
    if (sc_get_temperature(sensor_id, &temp) != 0) return 0;
    int c = (int)(temp >> 24);
    if (c < 15 || c > 110) return 0;
    return c;
}

static int lv2_get_fan_policy(u8 *mode_out, u8 *speed_out) {
    u8 st = 0, mode = 0, speed = 0, unk = 0;
    if (sc_get_fan_policy(0, &st, &mode, &speed, &unk) != 0) return -1;
    if (mode_out)  *mode_out  = mode;
    if (speed_out) *speed_out = (speed > 0) ? speed : unk;
    return 0;
}

static int lv2_set_fan_policy(u8 mode, u8 speed) {
    if (mode == 2) {
        if (speed < 0x40) speed = 0x40;
        if (speed > 0xEB) speed = 0xEB;
    }
    return (int)sc_set_fan_policy(0, mode, speed);
}

void oc_ring_buzzer(int count) {
    u64 pattern = 0x0006;
    if (count == 2) pattern = 0x0036;
    else if (count >= 3) pattern = 0x01B6;
    sc_ring_buzzer(0x1004, 0x0004, pattern);
}

void oc_set_boost_led(int boost_on) {
    /* 1 = Green LED, 2 = Red LED; state 1 = ON, 0 = OFF */
    if (boost_on) {
        sc_set_leds(1, 1);
        sc_set_leds(2, 1); /* Subtle amber-gold boost glow */
    } else {
        sc_set_leds(2, 0);
        sc_set_leds(1, 1); /* Clean standard Green LED */
    }
}

static void lv2_get_user_memory(int *total_mb, int *avail_mb) {
    Ps3MemInfo mi;
    memset(&mi, 0, sizeof(mi));
    if (sc_get_user_memory(&mi) == 0 && mi.total_user_memory > 0) {
        if (total_mb) *total_mb = (int)(mi.total_user_memory / (1024u * 1024u));
        if (avail_mb) *avail_mb = (int)(mi.available_user_memory / (1024u * 1024u));
    } else {
        if (total_mb) *total_mb = 213;
        if (avail_mb) *avail_mb = 160;
    }
}

static u8 pct_to_fan_byte(int pct) {
    if (pct < 25) pct = 25;
    if (pct > 85) pct = 85;
    int raw = (pct * 255 + 50) / 100;
    if (raw < 0x40) raw = 0x40;
    if (raw > 0xEB) raw = 0xEB;
    return (u8)raw;
}

static int fan_byte_to_pct(u8 raw) {
    int pct = ((int)raw * 100 + 127) / 255;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

static int file_exists(const char *path) {
    struct stat st;
    return (stat(path, &st) == 0);
}

static int copy_file_binary(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return -1;
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return -2;
    }
    u8 buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            fclose(in);
            fclose(out);
            return -3;
        }
    }
    fclose(in);
    fclose(out);
    return 0;
}

static void refresh_hdd_free_space(OcTelemetry *tel) {
    if (!g_fs_loaded) return;
    u32 block_size = 0;
    u64 free_blocks = 0;
    if (sysFsGetFreeSize("/dev_hdd0/", &block_size, &free_blocks) == 0) {
        double bytes = (double)block_size * (double)free_blocks;
        tel->hdd_free_gb = (float)(bytes / (1024.0 * 1024.0 * 1024.0));
    }
}

/* ==================== BOOT_PLUGINS.TXT SAFE MANAGER ==================== */

static int boot_plugins_has_entry(const char *needle) {
    FILE *fp = fopen(BOOT_PLUGINS_TXT, "r");
    if (!fp) return 0;
    char line[256];
    int found = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, needle)) {
            found = 1;
            break;
        }
    }
    fclose(fp);
    return found;
}

static int boot_plugins_set_entry(const char *entry_path, const char *match_token, int enable) {
    char lines[32][256];
    int count = 0;
    int exists = 0;

    FILE *fp = fopen(BOOT_PLUGINS_TXT, "r");
    if (fp) {
        char buf[256];
        while (fgets(buf, sizeof(buf), fp) && count < 31) {
            /* Strip trailing CR/LF */
            size_t len = strlen(buf);
            while (len > 0 && (buf[len - 1] == '\r' || buf[len - 1] == '\n' || buf[len - 1] == ' ')) {
                buf[--len] = '\0';
            }
            if (len == 0) continue;

            if (strstr(buf, match_token)) {
                exists = 1;
                if (!enable) continue; /* Remove line */
                snprintf(lines[count++], sizeof(lines[0]), "%s", entry_path);
            } else {
                snprintf(lines[count++], sizeof(lines[0]), "%s", buf);
            }
        }
        fclose(fp);
    }

    if (enable && !exists && count < 32) {
        snprintf(lines[count++], sizeof(lines[0]), "%s", entry_path);
    }

    fp = fopen(BOOT_PLUGINS_TXT, "w");
    if (!fp) return -1;
    for (int i = 0; i < count; i++) {
        fprintf(fp, "%s\n", lines[i]);
    }
    fclose(fp);
    return 0;
}

/* ==================== VSH FPS COUNTER PLUGIN (VshFpsCounter.sprx) ==================== */

static int write_fps_yaml(const char *path, int fps_mode) {
    const char *pos = "TOP_LEFT";
    if (fps_mode == FPS_HUD_TOP_RIGHT) pos = "TOP_RIGHT";
    else if (fps_mode == FPS_HUD_BOT_LEFT) pos = "BOTTOM_LEFT";

    FILE *fp = fopen(path, "w");
    if (!fp) return -1;

    fprintf(fp, "version: 3\n");
    fprintf(fp, "overlay:\n");
    fprintf(fp, "  displayMode: \"XMB_GAME\"\n");
    fprintf(fp, "  type:\n");
    fprintf(fp, "    xmb:\n");
    fprintf(fp, "      position: \"%s\"\n", pos);
    fprintf(fp, "      showFPS: true\n");
    fprintf(fp, "      showCpuInfo: true\n");
    fprintf(fp, "      showGpuInfo: true\n");
    fprintf(fp, "      showRamInfo: true\n");
    fprintf(fp, "      showFanSpeed: true\n");
    fprintf(fp, "      showFirmware: false\n");
    fprintf(fp, "      showAppName: false\n");
    fprintf(fp, "      showClockSpeeds: true\n");
    fprintf(fp, "      temperatureType: \"CELSIUS\"\n");
    fprintf(fp, "      textSize: 16.0\n");
    fprintf(fp, "      showPlayTime: false\n");
    fprintf(fp, "    game:\n");
    fprintf(fp, "      position: \"%s\"\n", pos);
    fprintf(fp, "      showFPS: true\n");
    fprintf(fp, "      showCpuInfo: true\n");
    fprintf(fp, "      showGpuInfo: true\n");
    fprintf(fp, "      showRamInfo: true\n");
    fprintf(fp, "      showFanSpeed: true\n");
    fprintf(fp, "      showFirmware: false\n");
    fprintf(fp, "      showAppName: false\n");
    fprintf(fp, "      showClockSpeeds: true\n");
    fprintf(fp, "      temperatureType: \"CELSIUS\"\n");
    fprintf(fp, "      textSize: 16.0\n");
    fprintf(fp, "      showPlayTime: true\n");

    fclose(fp);
    return 0;
}

int oc_install_fps_plugin(int fps_mode, OcTelemetry *tel, char *out_msg, int msg_len) {
    if (fps_mode == FPS_HUD_OFF) {
        boot_plugins_set_entry(DST_FPS_SPRX, "VshFpsCounter.sprx", 0);
        tel->fps_plugin_active = 0;
        if (out_msg && msg_len > 0) {
            snprintf(out_msg, (size_t)msg_len, "Built-In FPS Counter dinonaktifkan dari boot_plugins.txt.");
        }
        return 0;
    }

    mkdir(DST_PLUGINS_DIR, 0777);
    mkdir(DST_WM_RES_DIR, 0777);

    int c1 = copy_file_binary(BUNDLE_FPS_SPRX, DST_FPS_SPRX);
    copy_file_binary(BUNDLE_FPS_SPRX, DST_WM_FPS_SPRX);
    write_fps_yaml(DST_FPS_YAML, fps_mode);
    write_fps_yaml(DST_WM_FPS_YAML, fps_mode);

    if (c1 == 0) {
        boot_plugins_set_entry(DST_FPS_SPRX, "VshFpsCounter.sprx", 1);
        tel->fps_plugin_active = 1;
        if (out_msg && msg_len > 0) {
            snprintf(out_msg, (size_t)msg_len, "FPS Counter terpasang! Tekan [L3+R3] di game (reboot/Enable HEN).");
        }
        return 0;
    }

    if (out_msg && msg_len > 0) {
        snprintf(out_msg, (size_t)msg_len, "Gagal menyalin VshFpsCounter.sprx ke /dev_hdd0/plugins.");
    }
    return -1;
}

/* ==================== PERSISTENT WEBMAN WM_CONFIG.BIN + WM_REQUEST SYNC ==================== */

static void compute_fan_targets(const OcConfig *cfg, int *out_is_syscon, int *out_is_auto, int *out_man_pct, int *out_auto_temp) {
    *out_is_syscon = 0;
    *out_is_auto   = 0;
    *out_man_pct   = 55;
    *out_auto_temp = 0;

    switch (cfg->fan_opt) {
        case FAN_OPT_SYSCON:  *out_is_syscon = 1; *out_man_pct = 30; break;
        case FAN_OPT_AUTO_62: *out_is_auto   = 1; *out_auto_temp = 62; *out_man_pct = 45; break;
        case FAN_OPT_AUTO_58: *out_is_auto   = 1; *out_auto_temp = 58; *out_man_pct = 52; break;
        case FAN_OPT_MAN_45:  *out_man_pct   = 45; break;
        case FAN_OPT_MAN_55:  *out_man_pct   = 55; break;
        case FAN_OPT_MAN_65:  *out_man_pct   = 65; break;
        case FAN_OPT_MAN_75:  *out_man_pct   = 75; break;
        default:              *out_man_pct   = 55; break;
    }
}

static int sync_wm_config_bin(const OcConfig *cfg, int create_if_missing) {
    u8 buf[WM_CFG_SIZE];
    memset(buf, 0, sizeof(buf));

    int existed = 0;
    FILE *fp = fopen(WM_CONFIG_BIN, "rb");
    if (fp) {
        size_t nr = fread(buf, 1, sizeof(buf), fp);
        fclose(fp);
        if (nr >= 900 && buf[0] == 0x13 && buf[1] == 0x37) {
            existed = 1;
        }
    }

    if (!existed && !create_if_missing) {
        return -1;
    }

    if (!existed) {
        memset(buf, 0, sizeof(buf));
        buf[0] = 0x13;
        buf[1] = 0x37;
    }

    /* 1. RAM Footprint & XMB De-Bloat */
    if (cfg->ram_opt == RAM_OPT_MIN_320)      buf[WM_OFF_FOOT] = 1; /* 320 KB MIN-RAM */
    else if (cfg->ram_opt == RAM_OPT_LITE)    buf[WM_OFF_FOOT] = 3; /* 512 KB Lite */
    else                                      buf[WM_OFF_FOOT] = 0; /* 896 KB Standard */

    if (cfg->xmb_debloat) {
        buf[WM_OFF_REFR]   = 1; /* Skip startup HDD scan */
        buf[WM_OFF_NOSS]   = 1; /* Remove SingStar icon bloat */
        buf[WM_OFF_NOSND0] = 1; /* Mute heavy XMB SND0/PAM preview */
        buf[WM_OFF_MUSIC]  = 0; /* No background XMB music */
    }

    /* 2. Persistent In-Game Fan Policy (FIXES fan slowing down inside games!) */
    int is_syscon = 0, is_auto = 0, man_pct = 55, auto_temp = 0;
    compute_fan_targets(cfg, &is_syscon, &is_auto, &man_pct, &auto_temp);

    if (is_syscon) {
        buf[WM_OFF_FANC]       = 0;
        buf[WM_OFF_MAN_RATE]   = 0;
        buf[WM_OFF_DYN_TEMP]   = 0;
        buf[WM_OFF_MAN_INGAME] = 0;
    } else if (is_auto) {
        buf[WM_OFF_FANC]       = 1;
        buf[WM_OFF_DYN_TEMP]   = (u8)auto_temp;
        buf[WM_OFF_MAN_RATE]   = 0; /* 0 = dynamic auto mode */
        buf[WM_OFF_MAN_SPEED]  = pct_to_fan_byte(man_pct);
        buf[WM_OFF_MINFAN]     = (u8)((auto_temp <= 58) ? 42 : 36);
        buf[WM_OFF_MAXFAN]     = 80;
        buf[WM_OFF_PS2_RATE]   = 52;
        buf[WM_OFF_MAN_INGAME] = (u8)cfg->ingame_fan_boost;
    } else {
        buf[WM_OFF_FANC]       = 1;
        buf[WM_OFF_DYN_TEMP]   = 0; /* 0 = fixed manual lock */
        buf[WM_OFF_MAN_RATE]   = (u8)man_pct;
        buf[WM_OFF_MAN_SPEED]  = pct_to_fan_byte(man_pct);
        buf[WM_OFF_MINFAN]     = (u8)man_pct;
        buf[WM_OFF_MAXFAN]     = 85;
        buf[WM_OFF_PS2_RATE]   = (u8)(man_pct >= 50 ? man_pct : 50);
        buf[WM_OFF_MAN_INGAME] = (u8)cfg->ingame_fan_boost;
    }

    /* 3. RSX Core & VRAM Overclock Target (applied automatically on unlocked LV1 / CFW) */
    int tier = cfg->rsx_tier;
    if (tier < 0) tier = 0;
    if (tier >= RSX_TIER_COUNT) tier = RSX_TIER_COUNT - 1;
    if (tier == RSX_TIER_STOCK) {
        buf[WM_OFF_GPU_CORE]  = 0;
        buf[WM_OFF_GPU_VRAM]  = 0;
        buf[WM_OFF_GPU2_CORE] = 0;
        buf[WM_OFF_GPU2_VRAM] = 0;
    } else {
        u8 core_div = (u8)(g_rsx_core_mhz[tier] / 50);
        u8 vram_div = (u8)(g_rsx_vram_mhz[tier] / 25);
        buf[WM_OFF_GPU_CORE]  = core_div;
        buf[WM_OFF_GPU_VRAM]  = vram_div;
        buf[WM_OFF_GPU2_CORE] = core_div;
        buf[WM_OFF_GPU2_VRAM] = vram_div;
    }

    fp = fopen(WM_CONFIG_BIN, "wb");
    if (!fp) return -2;
    size_t nw = fwrite(buf, 1, sizeof(buf), fp);
    fclose(fp);
    if (nw != sizeof(buf)) return -3;

    /* 4. Live IPC command to webMAN MOD via /dev_hdd0/tmp/wm_request (0.5 ms, zero sockets!) */
    FILE *rq = fopen(WM_REQUEST_FILE, "w");
    if (rq) {
        if (is_syscon) {
            fprintf(rq, "/cpursx.ps3?man=0");
        } else if (is_auto) {
            fprintf(rq, "/cpursx.ps3?max=%d", auto_temp);
        } else {
            fprintf(rq, "/cpursx.ps3?fan=%d", man_pct);
        }
        fclose(rq);
    }

    return 0;
}

int oc_install_fan_daemon(const OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len) {
    mkdir(DST_PLUGINS_DIR, 0777);

    if (!file_exists(DST_WM_SPRX)) {
        if (copy_file_binary(BUNDLE_WM_SPRX, DST_WM_SPRX) != 0) {
            if (out_msg && msg_len > 0) {
                snprintf(out_msg, (size_t)msg_len, "Gagal pasang Background Fan Daemon (webftp_server.sprx).");
            }
            return -1;
        }
    }

    boot_plugins_set_entry(DST_WM_SPRX, "webftp_server", 1);
    int s = sync_wm_config_bin(cfg, 1);

    tel->webman_installed = 1;
    tel->wm_config_synced = (s == 0) ? 1 : 0;

    if (out_msg && msg_len > 0) {
        snprintf(out_msg, (size_t)msg_len, "Fan & RAM Daemon aktif di boot_plugins.txt! Reboot/Enable HEN agar permanen.");
    }
    return 0;
}

/* ==================== CONFIG PERSISTENCE ==================== */

void oc_config_defaults(OcConfig *cfg) {
    cfg->preset_id        = PRESET_PERFORMANCE;
    cfg->rsx_tier         = RSX_TIER_600;
    cfg->fan_opt          = FAN_OPT_MAN_55;
    cfg->ram_opt          = RAM_OPT_MIN_320;
    cfg->fps_hud_mode     = FPS_HUD_TOP_LEFT;
    cfg->ingame_fan_boost = 5;
    cfg->xmb_debloat      = 1;
    cfg->auto_clean_cache = 1;
    cfg->buzzer_led       = 1;
}

void oc_select_preset(int preset_id, OcConfig *cfg) {
    cfg->preset_id = preset_id;
    if (preset_id == PRESET_DEFAULT) {
        cfg->rsx_tier         = RSX_TIER_STOCK;
        cfg->fan_opt          = FAN_OPT_SYSCON;
        cfg->ram_opt          = RAM_OPT_STANDARD;
        cfg->fps_hud_mode     = FPS_HUD_OFF;
        cfg->ingame_fan_boost = 0;
        cfg->xmb_debloat      = 0;
        cfg->auto_clean_cache = 0;
    } else if (preset_id == PRESET_PERFORMANCE) {
        cfg->rsx_tier         = RSX_TIER_600;
        cfg->fan_opt          = FAN_OPT_MAN_55;
        cfg->ram_opt          = RAM_OPT_MIN_320;
        cfg->fps_hud_mode     = FPS_HUD_TOP_LEFT;
        cfg->ingame_fan_boost = 5;
        cfg->xmb_debloat      = 1;
        cfg->auto_clean_cache = 1;
    } else if (preset_id == PRESET_EXTREME) {
        cfg->rsx_tier         = RSX_TIER_650;
        cfg->fan_opt          = FAN_OPT_MAN_65;
        cfg->ram_opt          = RAM_OPT_MIN_320;
        cfg->fps_hud_mode     = FPS_HUD_TOP_LEFT;
        cfg->ingame_fan_boost = 10;
        cfg->xmb_debloat      = 1;
        cfg->auto_clean_cache = 1;
    }
}

int oc_config_load(OcConfig *cfg) {
    oc_config_defaults(cfg);
    FILE *fp = fopen(CFG_FILE_PATH, "r");
    if (!fp) return -1;

    char line[128];
    while (fgets(line, sizeof(line), fp)) {
        int val = 0;
        if (sscanf(line, "preset_id=%d", &val) == 1)        cfg->preset_id = val;
        else if (sscanf(line, "rsx_tier=%d", &val) == 1)    cfg->rsx_tier = val;
        else if (sscanf(line, "fan_opt=%d", &val) == 1)     cfg->fan_opt = val;
        else if (sscanf(line, "ram_opt=%d", &val) == 1)     cfg->ram_opt = val;
        else if (sscanf(line, "fps_hud=%d", &val) == 1)     cfg->fps_hud_mode = val;
        else if (sscanf(line, "ingame_boost=%d", &val) == 1) cfg->ingame_fan_boost = val;
        else if (sscanf(line, "xmb_debloat=%d", &val) == 1) cfg->xmb_debloat = val ? 1 : 0;
        else if (sscanf(line, "auto_clean=%d", &val) == 1)  cfg->auto_clean_cache = val ? 1 : 0;
        else if (sscanf(line, "buzzer_led=%d", &val) == 1)  cfg->buzzer_led = val ? 1 : 0;
    }
    fclose(fp);

    if (cfg->preset_id < 0 || cfg->preset_id >= PRESET_COUNT)       cfg->preset_id = PRESET_PERFORMANCE;
    if (cfg->rsx_tier < 0 || cfg->rsx_tier >= RSX_TIER_COUNT)       cfg->rsx_tier = RSX_TIER_600;
    if (cfg->fan_opt < 0 || cfg->fan_opt >= FAN_OPT_COUNT)          cfg->fan_opt = FAN_OPT_MAN_55;
    if (cfg->ram_opt < 0 || cfg->ram_opt >= RAM_OPT_COUNT)          cfg->ram_opt = RAM_OPT_MIN_320;
    if (cfg->fps_hud_mode < 0 || cfg->fps_hud_mode >= FPS_HUD_COUNT) cfg->fps_hud_mode = FPS_HUD_TOP_LEFT;
    if (cfg->ingame_fan_boost != 0 && cfg->ingame_fan_boost != 5 && cfg->ingame_fan_boost != 10) {
        cfg->ingame_fan_boost = 5;
    }
    return 0;
}

int oc_config_save(const OcConfig *cfg) {
    mkdir(APP_USRDIR, 0777);
    FILE *fp = fopen(CFG_FILE_PATH, "w");
    if (!fp) return -1;

    fprintf(fp, "# Melaliproject PS3 Overclock Utility v2.0\n");
    fprintf(fp, "preset_id=%d\n", cfg->preset_id);
    fprintf(fp, "rsx_tier=%d\n", cfg->rsx_tier);
    fprintf(fp, "fan_opt=%d\n", cfg->fan_opt);
    fprintf(fp, "ram_opt=%d\n", cfg->ram_opt);
    fprintf(fp, "fps_hud=%d\n", cfg->fps_hud_mode);
    fprintf(fp, "ingame_boost=%d\n", cfg->ingame_fan_boost);
    fprintf(fp, "xmb_debloat=%d\n", cfg->xmb_debloat);
    fprintf(fp, "auto_clean=%d\n", cfg->auto_clean_cache);
    fprintf(fp, "buzzer_led=%d\n", cfg->buzzer_led);
    fclose(fp);
    return 0;
}

/* ==================== ENGINE LIFECYCLE ==================== */

void oc_engine_init(OcConfig *cfg, OcTelemetry *tel) {
    memset(tel, 0, sizeof(*tel));
    oc_config_defaults(cfg);

    if (sysModuleLoad(SYSMODULE_FS) == 0) {
        g_fs_loaded = 1;
    }

    tel->cell_temp_c     = 48;
    tel->rsx_temp_c      = 50;
    tel->peak_cell_c     = 48;
    tel->peak_rsx_c      = 50;
    tel->fan_mode_raw    = 1;
    tel->fan_duty_pct    = 32;
    tel->ram_total_mb    = 213;
    tel->ram_avail_mb    = 155;
    tel->ram_used_mb     = 58;
    tel->stability_score = 90;
    tel->is_hen          = 1;
}

void oc_engine_deferred_probe(OcConfig *cfg, OcTelemetry *tel) {
    oc_config_load(cfg);

    s32 hen_ret = sc_check_is_hen();
    if (hen_ret == SC8_OP_IS_HEN) {
        tel->is_hen = 1;
    } else if (file_exists("/dev_hdd0/hen/PS3HEN.BIN") || file_exists("/dev_flash/hen/PS3HEN.BIN")) {
        tel->is_hen = 1;
    } else {
        tel->is_hen = 0;
    }

    tel->webman_installed = (
        file_exists(DST_WM_SPRX) ||
        file_exists("/dev_hdd0/webftp_server.sprx") ||
        file_exists(WM_CONFIG_BIN)
    ) ? 1 : 0;

    tel->wm_config_synced  = file_exists(WM_CONFIG_BIN) ? 1 : 0;
    tel->fps_plugin_active = (file_exists(DST_FPS_SPRX) && boot_plugins_has_entry("VshFpsCounter.sprx")) ? 1 : 0;

    refresh_hdd_free_space(tel);
    oc_telemetry_poll(tel, cfg);
}

void oc_engine_shutdown(void) {
    oc_set_boost_led(0); /* Always restore normal Green PS3 LED on exit */
    if (g_fs_loaded) {
        sysModuleUnload(SYSMODULE_FS);
        g_fs_loaded = 0;
    }
}

/* ==================== TELEMETRY POLLING ==================== */

static void push_history(OcTelemetry *tel, float cell_c, float rsx_c, float fan_p) {
    if (tel->hist_count < TELEM_HISTORY_LEN) {
        tel->hist_cell[tel->hist_count] = cell_c;
        tel->hist_rsx[tel->hist_count]  = rsx_c;
        tel->hist_fan[tel->hist_count]  = fan_p;
        tel->hist_count++;
    } else {
        memmove(&tel->hist_cell[0], &tel->hist_cell[1], sizeof(float) * (TELEM_HISTORY_LEN - 1));
        memmove(&tel->hist_rsx[0],  &tel->hist_rsx[1],  sizeof(float) * (TELEM_HISTORY_LEN - 1));
        memmove(&tel->hist_fan[0],  &tel->hist_fan[1],  sizeof(float) * (TELEM_HISTORY_LEN - 1));
        tel->hist_cell[TELEM_HISTORY_LEN - 1] = cell_c;
        tel->hist_rsx[TELEM_HISTORY_LEN - 1]  = rsx_c;
        tel->hist_fan[TELEM_HISTORY_LEN - 1]  = fan_p;
    }
}

void oc_telemetry_poll(OcTelemetry *tel, const OcConfig *cfg) {
    int cell = lv2_get_temp(0);
    int rsx  = lv2_get_temp(1);

    if (cell > 0) tel->cell_temp_c = cell;
    if (rsx  > 0) tel->rsx_temp_c  = rsx;

    if (tel->cell_temp_c > tel->peak_cell_c) tel->peak_cell_c = tel->cell_temp_c;
    if (tel->rsx_temp_c  > tel->peak_rsx_c)  tel->peak_rsx_c  = tel->rsx_temp_c;

    u8 fmode = 0, fspeed = 0;
    if (lv2_get_fan_policy(&fmode, &fspeed) == 0) {
        tel->fan_mode_raw = (int)fmode;
        tel->fan_duty_raw = (int)fspeed;
        tel->fan_duty_pct = fan_byte_to_pct(fspeed);
    }

    int ram_tot = 0, ram_avail = 0;
    lv2_get_user_memory(&ram_tot, &ram_avail);
    tel->ram_total_mb = (ram_tot > 0) ? ram_tot : 213;
    tel->ram_avail_mb = ram_avail;
    tel->ram_used_mb  = tel->ram_total_mb - tel->ram_avail_mb;
    if (tel->ram_used_mb < 0) tel->ram_used_mb = 0;

    int max_t = (tel->cell_temp_c > tel->rsx_temp_c) ? tel->cell_temp_c : tel->rsx_temp_c;
    int score = 100;
    if (max_t > 56) score -= (max_t - 56) * 2;
    if (max_t > 68) score -= (max_t - 68) * 3;
    if (tel->fan_mode_raw == 2 && tel->fan_duty_pct >= 40) score += 6;
    if (tel->wm_config_synced) score += 4;
    if (cfg && cfg->ram_opt == RAM_OPT_MIN_320) score += 3;
    if (tel->total_cleaned_files > 0) score += 3;
    if (score > 100) score = 100;
    if (score < 20)  score = 20;
    tel->stability_score = score;

    push_history(tel, (float)tel->cell_temp_c, (float)tel->rsx_temp_c, (float)tel->fan_duty_pct);
}

/* ==================== SAFE HDD CACHE CLEANER ==================== */

static void clean_dir_safe(const char *dir_path, int depth, int *files_removed, uint64_t *bytes_freed) {
    if (depth > 2) return;
    DIR *d = opendir(dir_path);
    if (!d) return;

    struct dirent *ent;
    char full[512];
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        if (strstr(ent->d_name, "wm_config") || strstr(ent->d_name, ".sprx") || strstr(ent->d_name, "HEN")) {
            continue;
        }
        snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            clean_dir_safe(full, depth + 1, files_removed, bytes_freed);
        } else if (S_ISREG(st.st_mode)) {
            uint64_t sz = (uint64_t)st.st_size;
            if (unlink(full) == 0) {
                (*files_removed)++;
                (*bytes_freed) += sz;
            }
        }
    }
    closedir(d);
}

int oc_clean_caches(OcTelemetry *tel, char *out_msg, int msg_len) {
    static const char *k_safe_dirs[] = {
        "/dev_hdd0/tmp/explore/cache",
        "/dev_hdd0/tmp/wmtmp",
        "/dev_hdd0/tmp/np",
        "/dev_hdd0/vsh/task"
    };

    int files = 0;
    uint64_t bytes = 0;
    struct stat st;
    if (stat("/dev_hdd0/tmp/turnoff", &st) == 0 && S_ISREG(st.st_mode)) {
        if (unlink("/dev_hdd0/tmp/turnoff") == 0) {
            files++;
            bytes += (uint64_t)st.st_size;
        }
    }

    int count = (int)(sizeof(k_safe_dirs) / sizeof(k_safe_dirs[0]));
    for (int i = 0; i < count; i++) {
        clean_dir_safe(k_safe_dirs[i], 0, &files, &bytes);
    }

    float mb = (float)((double)bytes / (1024.0 * 1024.0));
    tel->last_cleaned_files   = files;
    tel->last_cleaned_mb      = mb;
    tel->total_cleaned_files += files;
    tel->total_cleaned_mb    += mb;

    refresh_hdd_free_space(tel);

    if (out_msg && msg_len > 0) {
        if (files > 0) {
            snprintf(out_msg, (size_t)msg_len, "HDD Cache bersih: %d file dihapus (%.2f MB bebas)!", files, mb);
        } else {
            snprintf(out_msg, (size_t)msg_len, "HDD Cache sudah bersih (0 file sampah).");
        }
    }
    return files;
}

/* ==================== APPLY ALL OVERCLOCK & BOOST ENGINE ==================== */

int oc_apply_all(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len) {
    int is_syscon = 0, is_auto = 0, man_pct = 55, auto_temp = 0;
    compute_fan_targets(cfg, &is_syscon, &is_auto, &man_pct, &auto_temp);

    /* 1. Immediate LV2 Fan Lock (Syscall 389) */
    int fan_ret = 0;
    if (is_syscon) {
        fan_ret = lv2_set_fan_policy(1, 0);
        if (fan_ret == 0) tel->fan_mode_raw = 1;
    } else {
        u8 sb = pct_to_fan_byte(man_pct);
        fan_ret = lv2_set_fan_policy(2, sb);
        if (fan_ret == 0) {
            tel->fan_mode_raw = 2;
            tel->fan_duty_raw = (int)sb;
            tel->fan_duty_pct = man_pct;
        }
    }

    /* 2. Sync Persistent In-Game Fan + RSX Clock + Min-RAM + XMB De-Bloat to wm_config.bin */
    int wm_ok = (sync_wm_config_bin(cfg, tel->webman_installed) == 0);
    if (wm_ok) tel->wm_config_synced = 1;

    /* 3. Install / Sync Built-In VshFpsCounter.sprx */
    oc_install_fps_plugin(cfg->fps_hud_mode, tel, NULL, 0);

    /* 4. Optional Safe HDD Cache Purge */
    int cleaned = 0;
    if (cfg->auto_clean_cache) {
        cleaned = oc_clean_caches(tel, NULL, 0);
    }

    /* 5. Save Melaliproject config & hardware feedback */
    oc_config_save(cfg);
    oc_telemetry_poll(tel, cfg);

    if (cfg->buzzer_led) {
        oc_set_boost_led(!is_syscon);
        oc_ring_buzzer(1);
    }

    if (out_msg && msg_len > 0) {
        snprintf(out_msg, (size_t)msg_len,
                 "Applied! Fan %s%s%s%s",
                 is_syscon ? "SYSCON" : (is_auto ? "Auto" : "Lock"),
                 wm_ok ? " + webMAN Sync" : " (Install Daemon di Settings)",
                 tel->fps_plugin_active ? " + FPS HUD(L3+R3)" : "",
                 cleaned > 0 ? " + Cache OK" : "");
    }
    return fan_ret;
}

int oc_restore_stock(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len) {
    int saved_buzz = cfg->buzzer_led;
    oc_select_preset(PRESET_DEFAULT, cfg);
    cfg->buzzer_led = 0;
    int rc = oc_apply_all(cfg, tel, out_msg, msg_len);
    cfg->buzzer_led = saved_buzz;
    oc_config_save(cfg);
    oc_set_boost_led(0);
    if (saved_buzz) oc_ring_buzzer(2);
    if (out_msg && msg_len > 0) {
        snprintf(out_msg, (size_t)msg_len, "Default (Stock) aktif: Fan SYSCON & pengaturan standar dipulihkan.");
    }
    return rc;
}
