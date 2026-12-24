#include <string.h>
#include "lvgl.h"
#include "vars.h"
#include "screens.h"

static char s_cNavTime[16]     = "--:--";
static char s_cTempVal[16]     = "--.-";
static char s_cTempDesc[16]    = "--";
static char s_cHumiVal[16]     = "--";
static char s_cHumiDesc[16]    = "--";
static char s_cWeatherText[24] = "--";
static char s_cNetTime[24]     = "--:--:--";
static char s_cNetSync[16]     = "未同步";

/* ---- 天气应用 Native 变量存储缓冲区 ---- */
static char s_cWeatherCity[32]       = "北京 (朝阳)";
static char s_cWeatherTemp[16]       = "16.6";
static char s_cWeatherDesc[16]       = "阴天";
static char s_cWeatherDayTag[16]     = "白天";
static char s_cWeatherFeel[24]       = "体感 15.8°C";
static char s_cWeatherRange[24]      = "11° ~ 19°";
static char s_cWeatherTip[24]        = "宜穿外套";
static char s_cWeatherWindDir[24]    = "东北风 38°";
static char s_cWeatherWindVal[16]    = "4.4";
static char s_cWeatherIndoorTemp[16] = "25.5°";
static char s_cWeatherIndoorHumi[16] = "/ 45%";
static char s_cWeatherHumiVal[16]    = "68";
static char s_cWeatherBaroVal[16]    = "1016";

/* ---- 系统设置与 WiFi 配网 Native 变量存储缓冲区 ---- */
static char s_cSettingsNavTitle[32]       = "系统设置";
static char s_cSettingsBackLabel[16]      = "‹ 主页";
static char s_cSettingsTopSsid[32]        = "YF-Home";
static char s_cSettingsWifiBadge[16]      = "已连接";
static char s_cSettingsWifiSub[64]        = "YF-Home · 信号极佳";
static char s_cSettingsDispBrightness[16] = "75%";
static char s_cSettingsDispAutoOff[16]    = "30秒";
static char s_cSettingsTimeStr[32]        = "2026-10-19 15:30:00";
static char s_cSettingsTimeNtpStatus[32]  = "已对时 · 正常";

static void prv_vUpdateLabelIfChanged(char *p_buf, size_t x_max, const char *p_val, lv_obj_t *p_lbl)
{
    if ((p_val == NULL) || (strncmp(p_buf, p_val, x_max - 1U) == 0)) {
        return;
    }
    strncpy(p_buf, p_val, x_max - 1U);
    p_buf[x_max - 1U] = '\0';
    if (p_lbl != NULL) {
        lv_label_set_text(p_lbl, p_buf);
    }
}

const char *get_var_home_nav_time(void)     { return s_cNavTime; }
const char *get_var_home_temp_val(void)     { return s_cTempVal; }
const char *get_var_home_temp_desc(void)    { return s_cTempDesc; }
const char *get_var_home_humi_val(void)     { return s_cHumiVal; }
const char *get_var_home_humi_desc(void)    { return s_cHumiDesc; }
const char *get_var_home_weather_text(void) { return s_cWeatherText; }
const char *get_var_home_net_time(void)     { return s_cNetTime; }
const char *get_var_home_net_sync(void)     { return s_cNetSync; }

const char *get_var_weather_city_name(void)   { return s_cWeatherCity; }
const char *get_var_weather_temp_val(void)    { return s_cWeatherTemp; }
const char *get_var_weather_desc(void)        { return s_cWeatherDesc; }
const char *get_var_weather_day_tag(void)     { return s_cWeatherDayTag; }
const char *get_var_weather_feel_val(void)    { return s_cWeatherFeel; }
const char *get_var_weather_range_val(void)   { return s_cWeatherRange; }
const char *get_var_weather_tip_text(void)    { return s_cWeatherTip; }
const char *get_var_weather_wind_dir(void)    { return s_cWeatherWindDir; }
const char *get_var_weather_wind_val(void)    { return s_cWeatherWindVal; }
const char *get_var_weather_indoor_temp(void) { return s_cWeatherIndoorTemp; }
const char *get_var_weather_indoor_humi(void) { return s_cWeatherIndoorHumi; }
const char *get_var_weather_humi_val(void)    { return s_cWeatherHumiVal; }
const char *get_var_weather_baro_val(void)    { return s_cWeatherBaroVal; }

void set_var_home_nav_time(const char *value)     { prv_vUpdateLabelIfChanged(s_cNavTime, sizeof(s_cNavTime), value, objects.obj0__nav_time); }
void set_var_home_temp_val(const char *value)     { prv_vUpdateLabelIfChanged(s_cTempVal, sizeof(s_cTempVal), value, objects.temp_val); }
void set_var_home_temp_desc(const char *value)    { prv_vUpdateLabelIfChanged(s_cTempDesc, sizeof(s_cTempDesc), value, objects.temp_badge); }
void set_var_home_humi_val(const char *value)     { prv_vUpdateLabelIfChanged(s_cHumiVal, sizeof(s_cHumiVal), value, objects.humi_val); }
void set_var_home_humi_desc(const char *value)    { prv_vUpdateLabelIfChanged(s_cHumiDesc, sizeof(s_cHumiDesc), value, objects.humi_badge); }
void set_var_home_weather_text(const char *value) { prv_vUpdateLabelIfChanged(s_cWeatherText, sizeof(s_cWeatherText), value, objects.weather_text); }
void set_var_home_net_time(const char *value)     { prv_vUpdateLabelIfChanged(s_cNetTime, sizeof(s_cNetTime), value, objects.env_net_time); }
void set_var_home_net_sync(const char *value)     { prv_vUpdateLabelIfChanged(s_cNetSync, sizeof(s_cNetSync), value, objects.mian_sync_badge__weather_sync_text); }

void set_var_weather_city_name(const char *value)   { prv_vUpdateLabelIfChanged(s_cWeatherCity, sizeof(s_cWeatherCity), value, objects.weather_nav_title); }
void set_var_weather_temp_val(const char *value)    { prv_vUpdateLabelIfChanged(s_cWeatherTemp, sizeof(s_cWeatherTemp), value, objects.hero_temp_val); }
void set_var_weather_desc(const char *value)        { prv_vUpdateLabelIfChanged(s_cWeatherDesc, sizeof(s_cWeatherDesc), value, objects.hero_weather_desc); }
void set_var_weather_day_tag(const char *value)     { prv_vUpdateLabelIfChanged(s_cWeatherDayTag, sizeof(s_cWeatherDayTag), value, objects.hero_day_tag); }
void set_var_weather_feel_val(const char *value)    { prv_vUpdateLabelIfChanged(s_cWeatherFeel, sizeof(s_cWeatherFeel), value, objects.hero_feel_val); }
void set_var_weather_range_val(const char *value)   { prv_vUpdateLabelIfChanged(s_cWeatherRange, sizeof(s_cWeatherRange), value, objects.hero_range_val); }
void set_var_weather_tip_text(const char *value)    { prv_vUpdateLabelIfChanged(s_cWeatherTip, sizeof(s_cWeatherTip), value, objects.hero_tip_pill); }
void set_var_weather_wind_dir(const char *value)    { prv_vUpdateLabelIfChanged(s_cWeatherWindDir, sizeof(s_cWeatherWindDir), value, objects.obj4); }
void set_var_weather_wind_val(const char *value)    { prv_vUpdateLabelIfChanged(s_cWeatherWindVal, sizeof(s_cWeatherWindVal), value, objects.obj5); }
void set_var_weather_indoor_temp(const char *value) { prv_vUpdateLabelIfChanged(s_cWeatherIndoorTemp, sizeof(s_cWeatherIndoorTemp), value, objects.indoor_temp_val); }
void set_var_weather_indoor_humi(const char *value) { prv_vUpdateLabelIfChanged(s_cWeatherIndoorHumi, sizeof(s_cWeatherIndoorHumi), value, objects.indoor_humi_val); }
void set_var_weather_humi_val(const char *value)    { prv_vUpdateLabelIfChanged(s_cWeatherHumiVal, sizeof(s_cWeatherHumiVal), value, objects.obj12); }
void set_var_weather_baro_val(const char *value)    { prv_vUpdateLabelIfChanged(s_cWeatherBaroVal, sizeof(s_cWeatherBaroVal), value, objects.obj16); }

const char *get_var_settings_nav_title(void)  { return s_cSettingsNavTitle; }
const char *get_var_settings_back_label(void) { return s_cSettingsBackLabel; }
const char *get_var_settings_top_ssid(void)   { return s_cSettingsTopSsid; }
const char *get_var_settings_wifi_badge(void) { return s_cSettingsWifiBadge; }
const char *get_var_settings_wifi_sub(void)   { return s_cSettingsWifiSub; }

void set_var_settings_nav_title(const char *value)       { prv_vUpdateLabelIfChanged(s_cSettingsNavTitle, sizeof(s_cSettingsNavTitle), value, NULL); }
void set_var_settings_back_label(const char *value)      { prv_vUpdateLabelIfChanged(s_cSettingsBackLabel, sizeof(s_cSettingsBackLabel), value, NULL); }
void set_var_settings_top_ssid(const char *value)        { prv_vUpdateLabelIfChanged(s_cSettingsTopSsid, sizeof(s_cSettingsTopSsid), value, NULL); }
void set_var_settings_wifi_badge(const char *value)      { prv_vUpdateLabelIfChanged(s_cSettingsWifiBadge, sizeof(s_cSettingsWifiBadge), value, NULL); }
void set_var_settings_wifi_sub(const char *value)        { prv_vUpdateLabelIfChanged(s_cSettingsWifiSub, sizeof(s_cSettingsWifiSub), value, NULL); }

const char *get_var_settings_disp_brightness(void)      { return s_cSettingsDispBrightness; }
const char *get_var_settings_disp_auto_off(void)         { return s_cSettingsDispAutoOff; }
const char *get_var_settings_time_str(void)              { return s_cSettingsTimeStr; }
const char *get_var_settings_time_ntp_status(void)       { return s_cSettingsTimeNtpStatus; }

void set_var_settings_disp_brightness(const char *value) { prv_vUpdateLabelIfChanged(s_cSettingsDispBrightness, sizeof(s_cSettingsDispBrightness), value, NULL); }
void set_var_settings_disp_auto_off(const char *value)   { prv_vUpdateLabelIfChanged(s_cSettingsDispAutoOff, sizeof(s_cSettingsDispAutoOff), value, NULL); }
void set_var_settings_time_str(const char *value)        { prv_vUpdateLabelIfChanged(s_cSettingsTimeStr, sizeof(s_cSettingsTimeStr), value, NULL); }
void set_var_settings_time_ntp_status(const char *value) { prv_vUpdateLabelIfChanged(s_cSettingsTimeNtpStatus, sizeof(s_cSettingsTimeNtpStatus), value, NULL); }