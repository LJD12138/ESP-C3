#ifndef EEZ_LVGL_UI_VARS_H
#define EEZ_LVGL_UI_VARS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// enum declarations

// Flow global variables

enum FlowGlobalVariables {
    FLOW_GLOBAL_VARIABLE_NONE
};

// Native global variables

extern const char *get_var_home_nav_time();
extern void set_var_home_nav_time(const char *value);
extern const char *get_var_home_temp_val();
extern void set_var_home_temp_val(const char *value);
extern const char *get_var_home_temp_desc();
extern void set_var_home_temp_desc(const char *value);
extern const char *get_var_home_humi_val();
extern void set_var_home_humi_val(const char *value);
extern const char *get_var_home_humi_desc();
extern void set_var_home_humi_desc(const char *value);
extern const char *get_var_home_weather_text();
extern void set_var_home_weather_text(const char *value);
extern const char *get_var_home_net_time();
extern void set_var_home_net_time(const char *value);
extern const char *get_var_home_net_sync();
extern void set_var_home_net_sync(const char *value);
extern const char *get_var_weather_city_name();
extern void set_var_weather_city_name(const char *value);
extern const char *get_var_weather_temp_val();
extern void set_var_weather_temp_val(const char *value);
extern const char *get_var_weather_desc();
extern void set_var_weather_desc(const char *value);
extern const char *get_var_weather_day_tag();
extern void set_var_weather_day_tag(const char *value);
extern const char *get_var_weather_feel_val();
extern void set_var_weather_feel_val(const char *value);
extern const char *get_var_weather_range_val();
extern void set_var_weather_range_val(const char *value);
extern const char *get_var_weather_tip_text();
extern void set_var_weather_tip_text(const char *value);
extern const char *get_var_weather_wind_dir();
extern void set_var_weather_wind_dir(const char *value);
extern const char *get_var_weather_wind_val();
extern void set_var_weather_wind_val(const char *value);
extern const char *get_var_weather_indoor_temp();
extern void set_var_weather_indoor_temp(const char *value);
extern const char *get_var_weather_indoor_humi();
extern void set_var_weather_indoor_humi(const char *value);
extern const char *get_var_weather_humi_val();
extern void set_var_weather_humi_val(const char *value);
extern const char *get_var_weather_baro_val();
extern void set_var_weather_baro_val(const char *value);
extern const char *get_var_settings_nav_title();
extern void set_var_settings_nav_title(const char *value);
extern const char *get_var_settings_back_label();
extern void set_var_settings_back_label(const char *value);
extern const char *get_var_settings_top_ssid();
extern void set_var_settings_top_ssid(const char *value);
extern const char *get_var_settings_wifi_badge();
extern void set_var_settings_wifi_badge(const char *value);
extern const char *get_var_settings_wifi_sub();
extern void set_var_settings_wifi_sub(const char *value);
extern const char *get_var_settings_disp_brightness();
extern void set_var_settings_disp_brightness(const char *value);
extern const char *get_var_settings_disp_auto_off();
extern void set_var_settings_disp_auto_off(const char *value);
extern const char *get_var_settings_time_str();
extern void set_var_settings_time_str(const char *value);
extern const char *get_var_settings_time_ntp_status();
extern void set_var_settings_time_ntp_status(const char *value);

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_VARS_H*/