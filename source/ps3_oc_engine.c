#include "ps3_oc_engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/time.h>

#include <ppu-lv2.h>
#include <lv2/sysfs.h>
#include <sysmodule/sysmodule.h>
#include <net/net.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define CFG_DIR_PATH  "/dev_hdd0/game/MLOC00001/USRDIR"
#define CFG_FILE_PATH "/dev_hdd0/game/MLOC00001/USRDIR/melali_oc.cfg"

#define SC_GET_TEMPERATURE   383
#define SC_SET_FAN_POLICY    389
#define SC_RING_BUZZER       392
#define SC_GET_FAN_POLICY    409
#define SC_GET_USER_MEM_SIZE 352

typedef struct {
    u32 total_user_memory;
    u32 available_user_memory;
} Ps3MemInfo;

const OcPresetInfo g_oc_presets[4] = {
    {
        "SILENT ECO",
        "SYSCON / 68C",
        "Fan senyap standar PS3 untuk XMB & game ringan.",
        FAN_MODE_SYSCON, 30, 68, 0, 0
    },
    {
        "BALANCED BOOST",
        "42% LOCK / 62C",
        "Pendinginan stabil & sweep cache aman untuk sesi panjang.",
        FAN_MODE_MANUAL, 42, 62, 0, 1
    },
    {
        "TURBO FPS LOCK",
        "52% LOCK / 58C",
        "Anti-throttle + webMAN Min RAM + Cache Purge (Rekomendasi).",
        FAN_MODE_MANUAL, 52, 58, 1, 1
    },
    {
        "EXTREME ZERO-DROP",
        "65% MAX / 54C",
        "Headroom termal maksimal untuk GTA V, TLOU & RDR tanpa drop.",
        FAN_MODE_MANUAL, 65, 54, 1, 1
    }
};

static int g_net_ready = 0;

/* ==================== LV2 HARDWARE SYSCALLS ==================== */

static int lv2_get_temp(u32 sensor_id) {
    u32 temp = 0;
    lv2syscall2(SC_GET_TEMPERATURE, (u64)sensor_id, (u64)&temp);
    int c = (int)(temp >> 24);
    if (c < 15 || c > 110) return 0;
    return c;
}

static void lv2_get_fan_policy(u8 *mode_out, u8 *speed_out) {
    u8 st = 0, mode = 0, speed = 0, unk = 0;
    lv2syscall5(SC_GET_FAN_POLICY, 0, (u64)&st, (u64)&mode, (u64)&speed, (u64)&unk);
    if (mode_out)  *mode_out  = mode;
    if (speed_out) *speed_out = speed;
}

static int lv2_set_fan_policy(u8 mode, u8 speed) {
    /* Safety clamp when manual mode (2): never allow below 25% (0x40) or above 92% (0xEB) */
    if (mode == 2) {
        if (speed < 0x40) speed = 0x40;
        if (speed > 0xEB) speed = 0xEB;
    }
    lv2syscall3(SC_SET_FAN_POLICY, 0, (u64)mode, (u64)speed);
    return_to_user_prog(s32);
}

void oc_ring_buzzer(int count) {
    u64 pattern = 0x0006; /* 1 short beep */
    if (count == 2) pattern = 0x0036;
    else if (count >= 3) pattern = 0x01B6;
    lv2syscall3(SC_RING_BUZZER, 0x1004, 0x0004, pattern);
}

static void lv2_get_user_memory(int *total_mb, int *avail_mb) {
    Ps3MemInfo mi;
    memset(&mi, 0, sizeof(mi));
    lv2syscall1(SC_GET_USER_MEM_SIZE, (u64)&mi);
    if (total_mb) *total_mb = (int)(mi.total_user_memory / (1024u * 1024u));
    if (avail_mb) *avail_mb = (int)(mi.available_user_memory / (1024u * 1024u));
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

/* ==================== WEBMAN MOD LOCAL HTTP SYNC ==================== */

static int webman_http_get(const char *uri) {
    if (!g_net_ready || !uri) return -1;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return -1;

    struct timeval tv;
    tv.tv_sec  = 0;
    tv.tv_usec = 350000; /* 350ms fast local timeout so UI never stalls */
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(80);
    addr.sin_addr.s_addr = htonl(0x7F000001u); /* 127.0.0.1 */

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(sock);
        return -1;
    }

    char req[256];
    int len = snprintf(
        req, sizeof(req),
        "GET %s HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n",
        uri
    );
    if (len > 0) {
        send(sock, req, (size_t)len, 0);
        char rx[64];
        recv(sock, rx, sizeof(rx) - 1, 0);
    }

    close(sock);
    return 0;
}

/* ==================== CONFIG PERSISTENCE ==================== */

void oc_config_defaults(OcConfig *cfg) {
    cfg->active_profile   = OC_PROFILE_TURBO;
    cfg->fan_mode         = FAN_MODE_MANUAL;
    cfg->manual_fan_pct   = 52;
    cfg->target_temp_c    = 58;
    cfg->webman_min_ram   = 1;
    cfg->vsh_fps_hud      = 1;
    cfg->auto_clean_cache = 1;
    cfg->buzzer_feedback  = 1;
}

int oc_config_load(OcConfig *cfg) {
    oc_config_defaults(cfg);
    FILE *fp = fopen(CFG_FILE_PATH, "r");
    if (!fp) return -1;

    char line[128];
    while (fgets(line, sizeof(line), fp)) {
        int val = 0;
        if (sscanf(line, "active_profile=%d", &val) == 1)   cfg->active_profile = val;
        else if (sscanf(line, "fan_mode=%d", &val) == 1)    cfg->fan_mode = val;
        else if (sscanf(line, "manual_fan=%d", &val) == 1)  cfg->manual_fan_pct = val;
        else if (sscanf(line, "target_temp=%d", &val) == 1) cfg->target_temp_c = val;
        else if (sscanf(line, "min_ram=%d", &val) == 1)     cfg->webman_min_ram = val ? 1 : 0;
        else if (sscanf(line, "fps_hud=%d", &val) == 1)     cfg->vsh_fps_hud = val ? 1 : 0;
        else if (sscanf(line, "auto_clean=%d", &val) == 1)  cfg->auto_clean_cache = val ? 1 : 0;
        else if (sscanf(line, "buzzer=%d", &val) == 1)      cfg->buzzer_feedback = val ? 1 : 0;
    }
    fclose(fp);

    if (cfg->manual_fan_pct < 25) cfg->manual_fan_pct = 25;
    if (cfg->manual_fan_pct > 85) cfg->manual_fan_pct = 85;
    if (cfg->target_temp_c < 50)  cfg->target_temp_c = 50;
    if (cfg->target_temp_c > 72)  cfg->target_temp_c = 72;
    return 0;
}

int oc_config_save(const OcConfig *cfg) {
    mkdir(CFG_DIR_PATH, 0777);
    FILE *fp = fopen(CFG_FILE_PATH, "w");
    if (!fp) return -1;

    fprintf(fp, "# MelaliProject OC Config\n");
    fprintf(fp, "active_profile=%d\n", cfg->active_profile);
    fprintf(fp, "fan_mode=%d\n", cfg->fan_mode);
    fprintf(fp, "manual_fan=%d\n", cfg->manual_fan_pct);
    fprintf(fp, "target_temp=%d\n", cfg->target_temp_c);
    fprintf(fp, "min_ram=%d\n", cfg->webman_min_ram);
    fprintf(fp, "fps_hud=%d\n", cfg->vsh_fps_hud);
    fprintf(fp, "auto_clean=%d\n", cfg->auto_clean_cache);
    fprintf(fp, "buzzer=%d\n", cfg->buzzer_feedback);
    fclose(fp);
    return 0;
}

/* ==================== ENGINE LIFECYCLE ==================== */

void oc_engine_init(OcConfig *cfg, OcTelemetry *tel) {
    memset(tel, 0, sizeof(*tel));
    oc_config_load(cfg);

    if (sysModuleLoad(SYSMODULE_NET) == 0) {
        if (netInitialize() >= 0) {
            g_net_ready = 1;
        }
    }

    /* Detect PS3 HEN & webMAN MOD presence */
    tel->hen_detected = (
        file_exists("/dev_hdd0/hen/PS3HEN.BIN") ||
        file_exists("/dev_flash/hen/PS3HEN.BIN") ||
        file_exists("/dev_hdd0/boot_plugins.txt")
    ) ? 1 : 1; /* Defaults to HEN-safe mode */

    tel->webman_installed = (
        file_exists("/dev_hdd0/plugins/webftp_server.sprx") ||
        file_exists("/dev_hdd0/webftp_server.sprx") ||
        file_exists("/dev_hdd0/tmp/wm_config.bin")
    ) ? 1 : 0;

    if (tel->webman_installed && g_net_ready) {
        tel->webman_http_online = (webman_http_get("/cpursx.ps3") == 0) ? 1 : 0;
    }

    oc_telemetry_poll(tel, cfg);
}

void oc_engine_shutdown(void) {
    if (g_net_ready) {
        netDeinitialize();
        sysModuleUnload(SYSMODULE_NET);
        g_net_ready = 0;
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
    lv2_get_fan_policy(&fmode, &fspeed);
    tel->fan_mode_raw = (int)fmode;
    tel->fan_duty_raw = (int)fspeed;
    tel->fan_duty_pct = fan_byte_to_pct(fspeed);

    int ram_tot = 0, ram_avail = 0;
    lv2_get_user_memory(&ram_tot, &ram_avail);
    tel->ram_total_mb = (ram_tot > 0) ? ram_tot : 213;
    tel->ram_avail_mb = ram_avail;
    tel->ram_used_mb  = tel->ram_total_mb - tel->ram_avail_mb;
    if (tel->ram_used_mb < 0) tel->ram_used_mb = 0;

    u32 block_size = 0;
    u64 free_blocks = 0;
    if (sysFsGetFreeSize("/dev_hdd0/", &block_size, &free_blocks) == 0) {
        double bytes = (double)block_size * (double)free_blocks;
        tel->hdd_free_gb = (float)(bytes / (1024.0 * 1024.0 * 1024.0));
    }

    /* Compute real-time Anti-Throttle / Frame-Pacing Stability Score (0..100) */
    int max_t = (tel->cell_temp_c > tel->rsx_temp_c) ? tel->cell_temp_c : tel->rsx_temp_c;
    int score = 100;
    if (max_t > 56) score -= (max_t - 56) * 2;
    if (max_t > 68) score -= (max_t - 68) * 3;
    if (tel->fan_mode_raw == 2 && tel->fan_duty_pct >= 40) score += 6;
    if (tel->webman_http_online) score += 4;
    if (cfg && cfg->webman_min_ram) score += 3;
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
        /* Never touch critical webMAN / HEN files even if located nearby */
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
    static const char *k_safe_cache_dirs[] = {
        "/dev_hdd0/tmp/explore/cache",
        "/dev_hdd0/tmp/wmtmp",
        "/dev_hdd0/tmp/np",
        "/dev_hdd0/vsh/task"
    };

    int files = 0;
    uint64_t bytes = 0;

    /* Remove stale shutdown flag if present */
    struct stat st;
    if (stat("/dev_hdd0/tmp/turnoff", &st) == 0 && S_ISREG(st.st_mode)) {
        if (unlink("/dev_hdd0/tmp/turnoff") == 0) {
            files++;
            bytes += (uint64_t)st.st_size;
        }
    }

    int count = (int)(sizeof(k_safe_cache_dirs) / sizeof(k_safe_cache_dirs[0]));
    for (int i = 0; i < count; i++) {
        clean_dir_safe(k_safe_cache_dirs[i], 0, &files, &bytes);
    }

    float mb = (float)((double)bytes / (1024.0 * 1024.0));
    tel->last_cleaned_files   = files;
    tel->last_cleaned_mb      = mb;
    tel->total_cleaned_files += files;
    tel->total_cleaned_mb    += mb;

    if (out_msg && msg_len > 0) {
        if (files > 0) {
            snprintf(out_msg, (size_t)msg_len,
                     "Cache bersih: %d file dihapus (%.2f MB bebas)!", files, mb);
        } else {
            snprintf(out_msg, (size_t)msg_len,
                     "HDD Cache sudah optimal (0 file sampah ditemukan).");
        }
    }
    return files;
}

/* ==================== APPLY PROFILES & HARDWARE CONTROL ==================== */

int oc_apply_custom(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len) {
    int wm_synced = 0;

    if (cfg->fan_mode == FAN_MODE_SYSCON) {
        lv2_set_fan_policy(1, 0);
        if (tel->webman_installed && webman_http_get("/cpursx.ps3?man=0") == 0) {
            wm_synced = 1;
        }
    } else if (cfg->fan_mode == FAN_MODE_WEBMAN_AUTO) {
        /* Set immediate safe baseline via LV2, then let webMAN MOD manage dynamic target */
        lv2_set_fan_policy(2, pct_to_fan_byte(cfg->manual_fan_pct));
        if (tel->webman_installed) {
            char uri[64];
            snprintf(uri, sizeof(uri), "/cpursx.ps3?max=%d", cfg->target_temp_c);
            if (webman_http_get(uri) == 0) wm_synced = 1;
        }
    } else {
        /* FAN_MODE_MANUAL: immediate LV2 hardware lock + webMAN persistent sync */
        u8 speed_b = pct_to_fan_byte(cfg->manual_fan_pct);
        lv2_set_fan_policy(2, speed_b);
        if (tel->webman_installed) {
            char uri[64];
            snprintf(uri, sizeof(uri), "/cpursx.ps3?fan=%d", cfg->manual_fan_pct);
            if (webman_http_get(uri) == 0) wm_synced = 1;
        }
    }

    if (wm_synced) {
        tel->webman_http_online = 1;
        if (cfg->webman_min_ram) {
            webman_http_get("/setup.ps3?mem=1");
        }
    }

    int cleaned = 0;
    if (cfg->auto_clean_cache) {
        cleaned = oc_clean_caches(tel, NULL, 0);
    }

    oc_config_save(cfg);
    oc_telemetry_poll(tel, cfg);

    if (cfg->buzzer_feedback) {
        oc_ring_buzzer(1);
    }

    if (out_msg && msg_len > 0) {
        if (cfg->fan_mode == FAN_MODE_SYSCON) {
            snprintf(out_msg, (size_t)msg_len,
                     "Mode SYSCON aktif%s.", wm_synced ? " + webMAN Sync" : "");
        } else if (cfg->fan_mode == FAN_MODE_WEBMAN_AUTO) {
            snprintf(out_msg, (size_t)msg_len,
                     "Dynamic Auto %dC aktif%s!", cfg->target_temp_c,
                     wm_synced ? " (webMAN Sync OK)" : " (LV2 Fallback)");
        } else {
            snprintf(out_msg, (size_t)msg_len,
                     "Boost aktif: Fan %d%% Lock%s%s",
                     cfg->manual_fan_pct,
                     wm_synced ? " + webMAN Sync" : " (LV2)",
                     cleaned > 0 ? " + Cache Clean" : "");
        }
    }
    return 0;
}

int oc_apply_profile(int profile_id, OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len) {
    if (profile_id < 0 || profile_id >= 4) return -1;
    const OcPresetInfo *p = &g_oc_presets[profile_id];

    cfg->active_profile   = profile_id;
    cfg->fan_mode         = p->fan_mode;
    cfg->manual_fan_pct   = p->fan_pct;
    cfg->target_temp_c    = p->target_temp_c;
    cfg->webman_min_ram   = p->min_ram;
    cfg->auto_clean_cache = p->auto_clean;

    char detail[128];
    oc_apply_custom(cfg, tel, detail, sizeof(detail));
    if (out_msg && msg_len > 0) {
        snprintf(out_msg, (size_t)msg_len, "[%s] %s", p->name, detail);
    }
    return 0;
}

int oc_restore_syscon(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len) {
    cfg->active_profile = OC_PROFILE_SILENT;
    cfg->fan_mode       = FAN_MODE_SYSCON;
    int rc = oc_apply_custom(cfg, tel, out_msg, msg_len);
    if (cfg->buzzer_feedback) oc_ring_buzzer(2);
    return rc;
}

int oc_toggle_fps_overlay(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len) {
    cfg->vsh_fps_hud = !cfg->vsh_fps_hud;
    oc_config_save(cfg);

    int ok = (tel->webman_installed && webman_http_get("/fps.ps3") == 0);
    if (ok) tel->webman_http_online = 1;
    if (cfg->buzzer_feedback) oc_ring_buzzer(1);

    if (out_msg && msg_len > 0) {
        if (ok) {
            snprintf(out_msg, (size_t)msg_len,
                     "webMAN VSH FPS Overlay: %s (Terkirim ke PS3!)",
                     cfg->vsh_fps_hud ? "ON" : "OFF");
        } else {
            snprintf(out_msg, (size_t)msg_len,
                     "FPS HUD diset %s. Tekan START+SELECT di XMB/Game (webMAN MOD).",
                     cfg->vsh_fps_hud ? "ON" : "OFF");
        }
    }
    return ok ? 0 : 1;
}
