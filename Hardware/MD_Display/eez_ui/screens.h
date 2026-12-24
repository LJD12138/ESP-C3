#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Screens

enum ScreensEnum {
    _SCREEN_ID_FIRST = 1,
    SCREEN_ID_MAIN_WORK = 1,
    SCREEN_ID_MAIN_BOOTING = 2,
    SCREEN_ID_MAIN_CLOSING = 3,
    SCREEN_ID_MAIN_ENG = 4,
    SCREEN_ID_MAIN_UPDATE = 5,
    SCREEN_ID_MAIN_WEATHER = 6,
    SCREEN_ID_MAIN_SETTINGS = 7,
    _SCREEN_ID_LAST = 7
};

typedef struct _objects_t {
    lv_obj_t *main_work;
    lv_obj_t *main_booting;
    lv_obj_t *main_closing;
    lv_obj_t *main_eng;
    lv_obj_t *main_update;
    lv_obj_t *main_weather;
    lv_obj_t *main_settings;
    lv_obj_t *home_tileview;
    lv_obj_t *tile_env_1;
    lv_obj_t *card_temp;
    lv_obj_t *temp_accent;
    lv_obj_t *temp_icon;
    lv_obj_t *temp_title;
    lv_obj_t *temp_badge;
    lv_obj_t *temp_val;
    lv_obj_t *temp_unit;
    lv_obj_t *temp_range;
    lv_obj_t *card_humi;
    lv_obj_t *humi_accent;
    lv_obj_t *humi_icon;
    lv_obj_t *humi_title;
    lv_obj_t *humi_badge;
    lv_obj_t *humi_val;
    lv_obj_t *humi_unit;
    lv_obj_t *humi_range;
    lv_obj_t *card_weather;
    lv_obj_t *weather_anim_img;
    lv_obj_t *weather_text;
    lv_obj_t *env_net_time;
    lv_obj_t *mian_sync_badge;
    lv_obj_t *mian_sync_badge__weather_sync_badge;
    lv_obj_t *mian_sync_badge__weather_sync_dot;
    lv_obj_t *mian_sync_badge__weather_sync_text;
    lv_obj_t *tile_grid_1;
    lv_obj_t *app_cell_0;
    lv_obj_t *app_box_0;
    lv_obj_t *app_ic_0;
    lv_obj_t *app_name_0;
    lv_obj_t *app_cell_1;
    lv_obj_t *app_box_1;
    lv_obj_t *app_ic_1;
    lv_obj_t *app_name_1;
    lv_obj_t *app_cell_2;
    lv_obj_t *app_box_2;
    lv_obj_t *app_ic_2;
    lv_obj_t *app_name_2;
    lv_obj_t *app_cell_3;
    lv_obj_t *app_box_3;
    lv_obj_t *app_ic_3;
    lv_obj_t *app_name_3;
    lv_obj_t *app_cell_4;
    lv_obj_t *app_box_4;
    lv_obj_t *app_ic_4;
    lv_obj_t *app_name_4;
    lv_obj_t *app_cell_5;
    lv_obj_t *app_box_5;
    lv_obj_t *app_ic_5;
    lv_obj_t *app_name_5;
    lv_obj_t *obj0;
    lv_obj_t *obj0__nav_bar_1;
    lv_obj_t *obj0__nav_time;
    lv_obj_t *obj0__nav_date;
    lv_obj_t *obj0__wifi_icom;
    lv_obj_t *obj0__wifi_icom__sig_bar_0;
    lv_obj_t *obj0__wifi_icom__sig_bar_1;
    lv_obj_t *obj0__wifi_icom__sig_bar_2;
    lv_obj_t *obj0__wifi_icom__sig_bar_3;
    lv_obj_t *obj0__wifi_icom__sig_bar_4;
    lv_obj_t *obj1;
    lv_obj_t *obj1__page_dot_0;
    lv_obj_t *obj1__page_dot_1;
    lv_obj_t *uc_booting_bar;
    lv_obj_t *weather_nav_bar;
    lv_obj_t *weather_nav_bar__nav_bar_3;
    lv_obj_t *weather_nav_bar__wifi_icom;
    lv_obj_t *weather_nav_bar__wifi_icom__sig_bar_0;
    lv_obj_t *weather_nav_bar__wifi_icom__sig_bar_1;
    lv_obj_t *weather_nav_bar__wifi_icom__sig_bar_2;
    lv_obj_t *weather_nav_bar__wifi_icom__sig_bar_3;
    lv_obj_t *weather_nav_bar__wifi_icom__sig_bar_4;
    lv_obj_t *weather_nav_bar__btn_back;
    lv_obj_t *weather_nav_bar__lbl_back_icon;
    lv_obj_t *weather_nav_bar__lbl_back_text;
    lv_obj_t *weather_nav_title;
    lv_obj_t *weather_sync_badge;
    lv_obj_t *weather_sync_badge__weather_sync_badge;
    lv_obj_t *weather_sync_badge__weather_sync_dot;
    lv_obj_t *weather_sync_badge__weather_sync_text;
    lv_obj_t *weather_tileview;
    lv_obj_t *tile_weather_today;
    lv_obj_t *card_weather_hero;
    lv_obj_t *weather_hero_anim_img;
    lv_obj_t *hero_temp_val;
    lv_obj_t *hero_temp_unit;
    lv_obj_t *hero_weather_desc;
    lv_obj_t *hero_day_tag;
    lv_obj_t *hero_feel_val;
    lv_obj_t *hero_range_val;
    lv_obj_t *hero_tip_pill;
    lv_obj_t *sub_card_wind;
    lv_obj_t *obj2;
    lv_obj_t *obj3;
    lv_obj_t *obj4;
    lv_obj_t *obj5;
    lv_obj_t *obj6;
    lv_obj_t *sub_card_indoor;
    lv_obj_t *obj7;
    lv_obj_t *obj8;
    lv_obj_t *obj9;
    lv_obj_t *indoor_temp_val;
    lv_obj_t *indoor_humi_val;
    lv_obj_t *sub_card_humi;
    lv_obj_t *obj10;
    lv_obj_t *obj11;
    lv_obj_t *lbl_humi_tag;
    lv_obj_t *obj12;
    lv_obj_t *obj13;
    lv_obj_t *sub_card_baro;
    lv_obj_t *obj14;
    lv_obj_t *obj15;
    lv_obj_t *lbl_baro_tag;
    lv_obj_t *obj16;
    lv_obj_t *obj17;
    lv_obj_t *tile_weather_forecast;
    lv_obj_t *obj18;
    lv_obj_t *obj19;
    lv_obj_t *card_hourly_trend;
    lv_obj_t *hourly_col_0;
    lv_obj_t *hourly_time_0;
    lv_obj_t *hourly_ic_0;
    lv_obj_t *hourly_temp_0;
    lv_obj_t *hourly_bar_bg_0;
    lv_obj_t *hourly_bar_fill_0;
    lv_obj_t *hourly_col_1;
    lv_obj_t *hourly_time_1;
    lv_obj_t *hourly_ic_1;
    lv_obj_t *hourly_temp_1;
    lv_obj_t *hourly_bar_bg_1;
    lv_obj_t *hourly_bar_fill_1;
    lv_obj_t *hourly_col_2;
    lv_obj_t *hourly_time_2;
    lv_obj_t *hourly_ic_2;
    lv_obj_t *hourly_temp_2;
    lv_obj_t *hourly_bar_bg_2;
    lv_obj_t *hourly_bar_fill_2;
    lv_obj_t *hourly_col_3;
    lv_obj_t *hourly_time_3;
    lv_obj_t *hourly_ic_3;
    lv_obj_t *hourly_temp_3;
    lv_obj_t *hourly_bar_bg_3;
    lv_obj_t *hourly_bar_fill_3;
    lv_obj_t *hourly_col_4;
    lv_obj_t *hourly_time_4;
    lv_obj_t *hourly_ic_4;
    lv_obj_t *hourly_temp_4;
    lv_obj_t *hourly_bar_bg_4;
    lv_obj_t *hourly_bar_fill_4;
    lv_obj_t *obj20;
    lv_obj_t *obj21;
    lv_obj_t *daily_row_0;
    lv_obj_t *obj22;
    lv_obj_t *daily_ic_0;
    lv_obj_t *daily_desc_0;
    lv_obj_t *daily_max_0;
    lv_obj_t *daily_min_0;
    lv_obj_t *daily_row_1;
    lv_obj_t *obj23;
    lv_obj_t *daily_ic_1;
    lv_obj_t *daily_desc_1;
    lv_obj_t *daily_max_1;
    lv_obj_t *daily_min_1;
    lv_obj_t *daily_row_2;
    lv_obj_t *obj24;
    lv_obj_t *daily_ic_2;
    lv_obj_t *daily_desc_2;
    lv_obj_t *daily_max_2;
    lv_obj_t *daily_min_2;
    lv_obj_t *weather_page_state;
    lv_obj_t *weather_page_state__page_dot_0;
    lv_obj_t *weather_page_state__page_dot_1;
    lv_obj_t *settings_nav_bar;
    lv_obj_t *btn_settings_back;
    lv_obj_t *img_settings_back;
    lv_obj_t *lbl_set_back_txt;
    lv_obj_t *lbl_settings_title;
    lv_obj_t *pill_wifi_status;
    lv_obj_t *lbl_top_wifi_ssid;
    lv_obj_t *settings_wifi_icon;
    lv_obj_t *settings_wifi_icon__sig_bar_0;
    lv_obj_t *settings_wifi_icon__sig_bar_1;
    lv_obj_t *settings_wifi_icon__sig_bar_2;
    lv_obj_t *settings_wifi_icon__sig_bar_3;
    lv_obj_t *settings_wifi_icon__sig_bar_4;
    lv_obj_t *panel_set_home;
    lv_obj_t *card_set_wifi;
    lv_obj_t *obj25;
    lv_obj_t *obj26;
    lv_obj_t *badge_set_wifi;
    lv_obj_t *obj27;
    lv_obj_t *lbl_set_wifi_sub;
    lv_obj_t *card_set_display;
    lv_obj_t *obj28;
    lv_obj_t *obj29;
    lv_obj_t *badge_set_display;
    lv_obj_t *obj30;
    lv_obj_t *obj31;
    lv_obj_t *card_set_time;
    lv_obj_t *obj32;
    lv_obj_t *obj33;
    lv_obj_t *badge_set_time;
    lv_obj_t *obj34;
    lv_obj_t *obj35;
    lv_obj_t *card_set_about;
    lv_obj_t *obj36;
    lv_obj_t *obj37;
    lv_obj_t *badge_set_about;
    lv_obj_t *obj38;
    lv_obj_t *obj39;
    lv_obj_t *panel_wifi_list;
    lv_obj_t *bar_wifi_ctrl;
    lv_obj_t *btn_wifi_sw;
    lv_obj_t *obj40;
    lv_obj_t *lbl_wifi_sw_state;
    lv_obj_t *btn_wifi_scan;
    lv_obj_t *img_wifi_scan;
    lv_obj_t *lbl_wifi_scan_txt;
    lv_obj_t *list_wifi_aps;
    lv_obj_t *wifi_item_0;
    lv_obj_t *wifi_item_ic_0;
    lv_obj_t *wifi_item_ssid_0;
    lv_obj_t *wifi_item_sub_0;
    lv_obj_t *wifi_item_rssi_0;
    lv_obj_t *wifi_item_lock_0;
    lv_obj_t *wifi_item_1;
    lv_obj_t *wifi_item_ic_1;
    lv_obj_t *wifi_item_ssid_1;
    lv_obj_t *wifi_item_sub_1;
    lv_obj_t *wifi_item_rssi_1;
    lv_obj_t *wifi_item_lock_1;
    lv_obj_t *wifi_item_2;
    lv_obj_t *wifi_item_ic_2;
    lv_obj_t *wifi_item_ssid_2;
    lv_obj_t *wifi_item_sub_2;
    lv_obj_t *wifi_item_rssi_2;
    lv_obj_t *wifi_item_lock_2;
    lv_obj_t *wifi_item_3;
    lv_obj_t *wifi_item_ic_3;
    lv_obj_t *wifi_item_ssid_3;
    lv_obj_t *wifi_item_sub_3;
    lv_obj_t *wifi_item_rssi_3;
    lv_obj_t *wifi_item_lock_3;
    lv_obj_t *wifi_item_4;
    lv_obj_t *wifi_item_ic_4;
    lv_obj_t *wifi_item_ssid_4;
    lv_obj_t *wifi_item_sub_4;
    lv_obj_t *wifi_item_rssi_4;
    lv_obj_t *wifi_item_lock_4;
    lv_obj_t *wifi_item_5;
    lv_obj_t *wifi_item_ic_5;
    lv_obj_t *wifi_item_ssid_5;
    lv_obj_t *wifi_item_sub_5;
    lv_obj_t *wifi_item_rssi_5;
    lv_obj_t *wifi_item_lock_5;
    lv_obj_t *panel_wifi_pwd;
    lv_obj_t *box_pwd_header;
    lv_obj_t *lbl_pwd_target;
    lv_obj_t *lbl_pwd_hint;
    lv_obj_t *box_pwd_input;
    lv_obj_t *lbl_pwd_display;
    lv_obj_t *btn_pwd_eye;
    lv_obj_t *img_pwd_eye;
    lv_obj_t *btn_pwd_connect;
    lv_obj_t *lbl_pwd_conn_txt;
    lv_obj_t *box_pwd_keyboard;
    lv_obj_t *panel_set_display;
    lv_obj_t *card_disp_body;
    lv_obj_t *lbl_disp_head;
    lv_obj_t *lbl_disp_bright_title;
    lv_obj_t *lbl_disp_bright_val;
    lv_obj_t *btn_bright_25;
    lv_obj_t *obj41;
    lv_obj_t *btn_bright_50;
    lv_obj_t *obj42;
    lv_obj_t *btn_bright_75;
    lv_obj_t *obj43;
    lv_obj_t *btn_bright_100;
    lv_obj_t *obj44;
    lv_obj_t *lbl_disp_off_title;
    lv_obj_t *lbl_disp_off_val;
    lv_obj_t *btn_off_none;
    lv_obj_t *obj45;
    lv_obj_t *btn_off_15s;
    lv_obj_t *obj46;
    lv_obj_t *btn_off_30s;
    lv_obj_t *obj47;
    lv_obj_t *btn_off_1m;
    lv_obj_t *obj48;
    lv_obj_t *lbl_disp_hint;
    lv_obj_t *panel_set_time;
    lv_obj_t *card_time_body;
    lv_obj_t *lbl_time_head;
    lv_obj_t *obj49;
    lv_obj_t *lbl_time_ntp_title;
    lv_obj_t *lbl_time_ntp_state;
    lv_obj_t *btn_time_ntp_sw;
    lv_obj_t *obj50;
    lv_obj_t *obj51;
    lv_obj_t *obj52;
    lv_obj_t *lbl_time_cur_val;
    lv_obj_t *obj53;
    lv_obj_t *obj54;
    lv_obj_t *btn_time_sync;
    lv_obj_t *lbl_time_sync_txt;
    lv_obj_t *panel_set_about;
    lv_obj_t *card_about_body;
    lv_obj_t *lbl_about_head;
    lv_obj_t *ext_row_0;
    lv_obj_t *obj55;
    lv_obj_t *obj56;
    lv_obj_t *ext_row_1;
    lv_obj_t *obj57;
    lv_obj_t *obj58;
    lv_obj_t *ext_row_2;
    lv_obj_t *obj59;
    lv_obj_t *obj60;
} objects_t;

extern objects_t objects;

void create_screen_main_work();
void tick_screen_main_work();

void create_screen_main_booting();
void tick_screen_main_booting();

void create_screen_main_closing();
void tick_screen_main_closing();

void create_screen_main_eng();
void tick_screen_main_eng();

void create_screen_main_update();
void tick_screen_main_update();

void create_screen_main_weather();
void tick_screen_main_weather();

void create_screen_main_settings();
void tick_screen_main_settings();

void create_user_widget_main_top_info_bar(lv_obj_t *parent_obj, int startWidgetIndex);
void tick_user_widget_main_top_info_bar(int startWidgetIndex);

void create_user_widget_wifi_icom(lv_obj_t *parent_obj, int startWidgetIndex);
void tick_user_widget_wifi_icom(int startWidgetIndex);

void create_user_widget_page_state(lv_obj_t *parent_obj, int startWidgetIndex);
void tick_user_widget_page_state(int startWidgetIndex);

void create_user_widget_main_dome(lv_obj_t *parent_obj, int startWidgetIndex);
void tick_user_widget_main_dome(int startWidgetIndex);

void create_user_widget_sync_badge(lv_obj_t *parent_obj, int startWidgetIndex);
void tick_user_widget_sync_badge(int startWidgetIndex);

void create_user_widget_app_top_info_bar(lv_obj_t *parent_obj, int startWidgetIndex);
void tick_user_widget_app_top_info_bar(int startWidgetIndex);

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();

#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/