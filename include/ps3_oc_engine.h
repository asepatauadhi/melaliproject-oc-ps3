#ifndef PS3_OC_ENGINE_H
#define PS3_OC_ENGINE_H

#include <stdint.h>

#define TELEM_HISTORY_LEN 60

typedef enum {
    PRESET_DEFAULT = 0,
    PRESET_PERFORMANCE,
    PRESET_EXTREME,
    PRESET_CUSTOM,
    PRESET_COUNT
} OcPresetId;

typedef enum {
    RSX_TIER_STOCK = 0, /* 500 / 650 MHz */
    RSX_TIER_550,       /* 550 / 700 MHz */
    RSX_TIER_600,       /* 600 / 750 MHz */
    RSX_TIER_650,       /* 650 / 800 MHz */
    RSX_TIER_700,       /* 700 / 850 MHz */
    RSX_TIER_COUNT
} RsxTierId;

typedef enum {
    FAN_OPT_SYSCON = 0,
    FAN_OPT_AUTO_62,
    FAN_OPT_AUTO_58,
    FAN_OPT_MAN_45,
    FAN_OPT_MAN_55,
    FAN_OPT_MAN_65,
    FAN_OPT_MAN_75,
    FAN_OPT_COUNT
} FanOptId;

typedef enum {
    RAM_OPT_STANDARD = 0, /* 896 KB */
    RAM_OPT_LITE,         /* 512 KB */
    RAM_OPT_MIN_320,      /* 320 KB Max Free Game RAM */
    RAM_OPT_COUNT
} RamOptId;

typedef enum {
    FPS_HUD_OFF = 0,
    FPS_HUD_TOP_LEFT,
    FPS_HUD_TOP_RIGHT,
    FPS_HUD_BOT_LEFT,
    FPS_HUD_COUNT
} FpsHudMode;

typedef struct {
    int preset_id;        /* OcPresetId */
    int rsx_tier;         /* RsxTierId (0..4) */
    int fan_opt;          /* FanOptId (0..6) */
    int ram_opt;          /* RamOptId (0..2) */
    int fps_hud_mode;     /* FpsHudMode (0..3) */
    int ingame_fan_boost; /* 0, 5, or 10 (%) */
    int xmb_debloat;      /* 0/1 */
    int auto_clean_cache; /* 0/1 */
    int buzzer_led;       /* 0/1 */
} OcConfig;

typedef struct {
    int   cell_temp_c;
    int   rsx_temp_c;
    int   peak_cell_c;
    int   peak_rsx_c;

    int   fan_mode_raw;       /* 1 = SYSCON, 2 = Manual */
    int   fan_duty_pct;       /* 0..100 % */
    int   fan_duty_raw;       /* 0x00..0xFF */

    int   ram_total_mb;
    int   ram_avail_mb;
    int   ram_used_mb;
    float hdd_free_gb;

    int   is_hen;             /* 1 = PS3 HEN, 0 = CFW */
    int   webman_installed;   /* /dev_hdd0/plugins/webftp_server.sprx exists */
    int   wm_config_synced;   /* /dev_hdd0/tmp/wm_config.bin synced */
    int   fps_plugin_active;  /* VshFpsCounter.sprx installed & in boot_plugins.txt */

    int   stability_score;    /* 0..100 */
    int   uptime_sec;

    int   last_cleaned_files;
    float last_cleaned_mb;
    int   total_cleaned_files;
    float total_cleaned_mb;

    float hist_cell[TELEM_HISTORY_LEN];
    float hist_rsx[TELEM_HISTORY_LEN];
    float hist_fan[TELEM_HISTORY_LEN];
    int   hist_count;
} OcTelemetry;

extern const int         g_rsx_core_mhz[RSX_TIER_COUNT];
extern const int         g_rsx_vram_mhz[RSX_TIER_COUNT];
extern const char       *g_rsx_tier_labels[RSX_TIER_COUNT];
extern const char       *g_fan_opt_labels[FAN_OPT_COUNT];
extern const char       *g_ram_opt_labels[RAM_OPT_COUNT];
extern const char       *g_fps_hud_labels[FPS_HUD_COUNT];
extern const char       *g_preset_names[PRESET_COUNT];

void oc_engine_init(OcConfig *cfg, OcTelemetry *tel);
void oc_engine_deferred_probe(OcConfig *cfg, OcTelemetry *tel);
void oc_engine_shutdown(void);

void oc_config_defaults(OcConfig *cfg);
void oc_select_preset(int preset_id, OcConfig *cfg);
int  oc_config_load(OcConfig *cfg);
int  oc_config_save(const OcConfig *cfg);

void oc_telemetry_poll(OcTelemetry *tel, const OcConfig *cfg);

/* Hardware & Plugin Actions */
void oc_ring_buzzer(int count);
void oc_set_boost_led(int boost_on);
int  oc_apply_all(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_restore_stock(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_clean_caches(OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_install_fps_plugin(int fps_mode, OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_install_fan_daemon(const OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len);

#endif
