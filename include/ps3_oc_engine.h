#ifndef PS3_OC_ENGINE_H
#define PS3_OC_ENGINE_H

#include <stdint.h>

#define TELEM_HISTORY_LEN 60

typedef enum {
    OC_PROFILE_SILENT = 0,
    OC_PROFILE_BALANCED,
    OC_PROFILE_TURBO,
    OC_PROFILE_EXTREME,
    OC_PROFILE_CUSTOM,
    OC_PROFILE_COUNT
} OcProfileId;

typedef enum {
    FAN_MODE_SYSCON = 0,
    FAN_MODE_MANUAL,
    FAN_MODE_WEBMAN_AUTO
} FanControlMode;

typedef struct {
    int            active_profile;
    int            fan_mode;         /* FanControlMode */
    int            manual_fan_pct;   /* 25..85 % */
    int            target_temp_c;    /* 50..72 C */
    int            webman_min_ram;   /* 0/1 */
    int            vsh_fps_hud;      /* 0/1 */
    int            auto_clean_cache; /* 0/1 */
    int            buzzer_feedback;  /* 0/1 */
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

    int   webman_installed;
    int   webman_http_online;
    int   hen_detected;

    int   stability_score;    /* 0..100 */
    int   uptime_sec;

    /* Cache cleaner stats */
    int   last_cleaned_files;
    float last_cleaned_mb;
    int   total_cleaned_files;
    float total_cleaned_mb;

    /* Live scrolling waveform ring buffer */
    float hist_cell[TELEM_HISTORY_LEN];
    float hist_rsx[TELEM_HISTORY_LEN];
    float hist_fan[TELEM_HISTORY_LEN];
    int   hist_count;
} OcTelemetry;

typedef struct {
    const char *name;
    const char *tag;
    const char *desc;
    int         fan_mode;
    int         fan_pct;
    int         target_temp_c;
    int         min_ram;
    int         auto_clean;
} OcPresetInfo;

extern const OcPresetInfo g_oc_presets[4];

void oc_engine_init(OcConfig *cfg, OcTelemetry *tel);
void oc_engine_deferred_probe(OcConfig *cfg, OcTelemetry *tel);
void oc_engine_shutdown(void);

void oc_config_defaults(OcConfig *cfg);
int  oc_config_load(OcConfig *cfg);
int  oc_config_save(const OcConfig *cfg);

void oc_telemetry_poll(OcTelemetry *tel, const OcConfig *cfg);

/* Hardware actions */
void oc_ring_buzzer(int count);
int  oc_apply_profile(int profile_id, OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_apply_custom(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_restore_syscon(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_toggle_fps_overlay(OcConfig *cfg, OcTelemetry *tel, char *out_msg, int msg_len);
int  oc_clean_caches(OcTelemetry *tel, char *out_msg, int msg_len);

#endif
