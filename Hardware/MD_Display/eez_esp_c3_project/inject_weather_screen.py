#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
根据《ESP-C3 天气应用 UI 设计方案（v1.1 · EEZ 主导 + 双Tile全景预报版）》
自动化向 esp_c3.eez-project 注入:
1. Main_Weather 屏幕完整控件树 (顶部导航栏 + 双 Tile 视口 + 底部悬浮指示点)
2. 增量中文字符集扩展 (home_cn_16 / home_cn_12 去重补齐)
3. 13 个天气 Native 变量 (用于 vars.c 数据桥绑定)

运行方式: 在 eez_esp_c3_project 目录下执行:
    python inject_weather_screen.py
"""

import os
import json
import uuid
import shutil

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
PROJ_PATH = os.path.join(BASE_DIR, "esp_c3.eez-project")
BACKUP_PATH = os.path.join(BASE_DIR, "esp_c3.eez-project.weather_backup")


def new_id():
    return str(uuid.uuid4())


def make_base_widget(w_type, identifier, left, top, width, height,
                     local_def=None, use_style="default", flags="", clickable=False):
    w = {
        "objID": new_id(),
        "type": w_type,
        "left": left,
        "top": top,
        "width": width,
        "height": height,
        "customInputs": [],
        "customOutputs": [],
        "style": {
            "objID": new_id(),
            "useStyle": use_style,
            "conditionalStyles": [],
            "childStyles": []
        },
        "timeline": [],
        "eventHandlers": [],
        "leftUnit": "px",
        "topUnit": "px",
        "widthUnit": "px",
        "heightUnit": "px",
        "children": [],
        "widgetFlags": flags,
        "hiddenFlagType": "literal",
        "clickableFlagType": "literal",
        "flagScrollbarMode": "OFF",
        "flagScrollDirection": "",
        "scrollSnapX": "",
        "scrollSnapY": "",
        "checkedStateType": "literal",
        "disabledStateType": "literal",
        "states": "",
        "localStyles": {
            "objID": new_id()
        },
        "group": "",
        "groupIndex": 0
    }
    if identifier:
        w["identifier"] = identifier
    if clickable:
        w["clickableFlag"] = True
    if local_def:
        w["localStyles"]["definition"] = local_def
    return w


def make_panel(identifier, left, top, width, height, local_def=None, use_style="default", clickable=False, flags=None):
    if flags is None:
        flags = "CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SNAPPABLE"
        if clickable:
            flags = "CLICKABLE|" + flags
    return make_base_widget("LVGLPanelWidget", identifier, left, top, width, height, local_def, use_style, flags, clickable)


def make_label(identifier, left, top, width, height, text, is_var=False, preview=None, local_def=None, use_style="default"):
    w = make_base_widget(
        "LVGLLabelWidget",
        identifier,
        left,
        top,
        width,
        height,
        local_def,
        use_style,
        "CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SNAPPABLE",
        False
    )
    w["text"] = text
    w["textType"] = "expression" if is_var else "literal"
    w["longMode"] = "CLIP"
    w["recolor"] = False
    w["useStaticText"] = not is_var
    if preview is not None:
        w["previewValue"] = preview
    elif not is_var:
        w["previewValue"] = text
    return w


def make_image(identifier, left, top, width, height, bmp_name):
    w = make_base_widget(
        "LVGLImageWidget",
        identifier,
        left,
        top,
        width,
        height,
        None,
        "default",
        "GESTURE_BUBBLE|SNAPPABLE",
        False
    )
    w["image"] = bmp_name
    w["imageType"] = "literal"
    w["setPivot"] = True
    w["pivotX"] = 0
    w["pivotY"] = 0
    w["zoom"] = 256
    w["angle"] = 0
    w["innerAlign"] = "CENTER"
    w["sizeMode"] = "VIRTUAL"
    return w


def make_user_widget(identifier, widget_page_name, left, top, width, height):
    w = make_base_widget(
        "LVGLUserWidgetWidget",
        identifier,
        left,
        top,
        width,
        height,
        local_def=None,
        use_style="default",
        flags="CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SCROLLABLE|SCROLL_CHAIN_HOR|SCROLL_CHAIN_VER|SCROLL_ELASTIC|SCROLL_MOMENTUM|SCROLL_WITH_ARROW|SNAPPABLE",
        clickable=True
    )
    w["userWidgetPageName"] = widget_page_name
    w["userPropertyValues"] = {
        "objID": new_id(),
        "values": {}
    }
    return w


def update_fonts(proj):
    """更新字符集: home_cn_16 与 home_cn_12 全量去重补齐"""
    print(">>> 正在补齐增量字体字符集...")
    
    # 1. home_cn_16: 原有字符 + "北京朝阳天朗空夜 ()C·°" + 国内主流城市汉字
    c16_add = "北京朝阳天朗空夜·°晴多云阴小大雨雪雾深圳上海广州成都杭州武汉南京西安重庆天津苏州长沙郑州青岛厦门东莞佛山合肥济南福州昆明贵阳南宁海口兰州沈阳哈尔滨长春呼和浩特乌鲁木齐拉萨香港澳门台北无锡宁波温州珠海三亚"
    
    # 2. home_cn_12: 原有基础 + 天气应用全集 + 常用天气状态词
    c12_add = (
        "主页已同步白天夜间体感宜穿外套防晒补水舒适人携带雨具夜凉加被微注意保暖路滑"
        "风速东南西北室内温湿相对润泽空气干燥潮湿雾大气压强海平面平稳低压偏闷高清爽"
        "小时趋势模型未来日预报均差现在明天后大转晴朗升温紫外线中等降水概率适宜户外出行"
        "晴多云阴小大雨雪雾雷冰雹"
        "·‹°设置时钟天气网络关于主题室内温度湿度体感舒适适宜偏热冷炎润潮干已未同步更新周日一二三四五六区间"
    )

    for font in proj.get("fonts", []):
        name = font.get("name")
        if name == "home_cn_16":
            curr_sym = font.get("lvglSymbols", "")
            seen = set()
            merged = []
            for c in curr_sym + c16_add:
                if ord(c) > 126 or ord(c) < 32:
                    if c not in seen:
                        seen.add(c)
                        merged.append(c)
            new_sym = "".join(merged)
            font["lvglSymbols"] = new_sym
            if "lvglGlyphs" in font and isinstance(font["lvglGlyphs"], dict):
                font["lvglGlyphs"]["symbols"] = new_sym
            print(f"    [home_cn_16] 符号增至 {len(new_sym)} 个")

        elif name == "home_cn_12":
            curr_sym = font.get("lvglSymbols", "")
            seen = set()
            merged = []
            for c in curr_sym + c12_add:
                if ord(c) > 126 or ord(c) < 32:
                    if c not in seen:
                        seen.add(c)
                        merged.append(c)
            new_sym = "".join(merged)
            font["lvglSymbols"] = new_sym
            if "lvglGlyphs" in font and isinstance(font["lvglGlyphs"], dict):
                font["lvglGlyphs"]["symbols"] = new_sym
            print(f"    [home_cn_12] 符号增至 {len(new_sym)} 个 (含'趋'与'·'等全部气象字集)")


def update_variables(proj):
    """注入 13 个天气 Native 变量"""
    print(">>> 正在注入 Native 全局变量...")
    vars_list = proj.setdefault("variables", {}).setdefault("globalVariables", [])
    existing_map = {v["name"]: v for v in vars_list}

    target_vars = [
        ("weather_city_name", "\"北京 (朝阳)\""),
        ("weather_temp_val", "\"16.6\""),
        ("weather_desc", "\"阴天\""),
        ("weather_day_tag", "\"白天\""),
        ("weather_feel_val", "\"体感 15.8°C\""),
        ("weather_range_val", "\"11° ~ 19°\""),
        ("weather_tip_text", "\"宜穿外套\""),
        ("weather_wind_dir", "\"东北风 38°\""),
        ("weather_wind_val", "\"4.4\""),
        ("weather_indoor_temp", "\"25.5°\""),
        ("weather_indoor_humi", "\"/ 45%\""),
        ("weather_humi_val", "\"68\""),
        ("weather_baro_val", "\"1016\""),
    ]

    added_count = 0
    updated_count = 0

    for name, default_val in target_vars:
        if name in existing_map:
            existing_map[name]["defaultValue"] = default_val
            existing_map[name]["native"] = True
            existing_map[name]["type"] = "string"
            updated_count += 1
        else:
            vars_list.append({
                "objID": new_id(),
                "name": name,
                "description": "",
                "type": "string",
                "defaultValue": default_val,
                "native": True
            })
            added_count += 1

    print(f"    新增变量: {added_count} 个, 更新变量: {updated_count} 个")


def build_weather_screen():
    """构建 Main_Weather 屏幕完整结构"""
    print(">>> 正在构建 Main_Weather 屏幕控件树...")

    # =========================================================================
    # 1. 顶部导航栏 (0, 0, 320x32)
    # =========================================================================
    nav_bar = make_panel(
        "weather_nav_bar", 0, 0, 320, 32,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#262B33",
                    "bg_opa": 235,
                    "border_color": "#343A44",
                    "border_width": 1,
                    "border_side": "BOTTOM",
                    "radius": 0,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                }
            }
        }
    )

    # 1.1 返回主页按钮 (6, 3, 48x26)
    btn_back = make_panel(
        "btn_weather_back", 6, 3, 48, 26,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#FFFFFF",
                    "bg_opa": 15,
                    "border_width": 0,
                    "radius": 6,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                },
                "PRESSED": {
                    "bg_color": "#FFFFFF",
                    "bg_opa": 41
                }
            }
        },
        clickable=True
    )
    lbl_back_icon = make_label(
        "lbl_back_icon", 4, 4, 10, 18,
        text="‹", is_var=False, preview="‹",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#E2E8F0",
                    "text_font": "home_cn_12"
                }
            }
        }
    )
    lbl_back_text = make_label(
        "lbl_back_text", 14, 4, 30, 18,
        text="主页", is_var=False, preview="主页",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#E2E8F0",
                    "text_font": "home_cn_12"
                }
            }
        }
    )
    btn_back["children"].extend([lbl_back_icon, lbl_back_text])

    # 1.2 居中城市标题 (96, 6, 128x20)
    nav_title = make_label(
        "weather_nav_title", 96, 6, 128, 20,
        text="weather_city_name", is_var=True, preview="北京 (朝阳)",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#FFFFFF",
                    "text_font": "home_cn_16",
                    "text_align": "CENTER"
                }
            }
        }
    )

    # 1.3 对时状态胶囊徽章 (220, 7, 50x18)
    sync_badge = make_panel(
        "weather_sync_badge", 220, 7, 50, 18,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#4ADE80",
                    "bg_opa": 31,
                    "border_color": "#4ADE80",
                    "border_opa": 76,
                    "border_width": 1,
                    "radius": 9,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                }
            }
        }
    )
    sync_dot = make_panel(
        "weather_sync_dot", 5, 6, 5, 5,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#4ADE80",
                    "bg_opa": 255,
                    "border_width": 0,
                    "radius": 3
                }
            }
        }
    )
    sync_text = make_label(
        "weather_sync_text", 12, 1, 36, 16,
        text="已同步", is_var=False, preview="已同步",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#4ADE80",
                    "text_font": "home_cn_12",
                    "text_align": "LEFT"
                }
            }
        }
    )
    sync_badge["children"].extend([sync_dot, sync_text])

    # 1.4 WiFi 信号柱条 (复用 wifi_icom User Widget, 276, 5, 36x22)
    nav_wifi = make_user_widget("weather_wifi_icom", "wifi_icom", 276, 5, 36, 22)

    nav_bar["children"].extend([btn_back, nav_title, sync_badge, nav_wifi])

    # =========================================================================
    # 2. 双 Tile 视口容器 weather_tileview (0, 32, 320x208)
    # =========================================================================
    tileview = make_panel(
        "weather_tileview", 0, 32, 320, 208,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#1B1E23",
                    "bg_opa": 255,
                    "border_width": 0,
                    "radius": 0,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                }
            }
        },
        clickable=True,
        flags="CLICKABLE|CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SCROLLABLE|SCROLL_ELASTIC|SCROLL_MOMENTUM|SCROLL_ONE|SNAPPABLE"
    )
    tileview["flagScrollbarMode"] = "OFF"
    tileview["flagScrollDirection"] = "HOR"
    tileview["scrollSnapX"] = "CENTER"

    # =========================================================================
    # 2.1 Tile 0: 今日核心与环境微矩阵 tile_weather_today (0, 0, 320x208)
    # =========================================================================
    tile_today = make_panel(
        "tile_weather_today", 0, 0, 320, 208,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#1B1E23",
                    "bg_opa": 255,
                    "border_width": 0,
                    "radius": 0,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                }
            }
        },
        flags="CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SCROLL_CHAIN_HOR|SNAPPABLE"
    )

    # 2.1.1 核心气象 Hero 卡片 (12, 6, 296x86)
    hero_card = make_panel(
        "card_weather_hero", 12, 6, 296, 86,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#242831",
                    "bg_opa": 255,
                    "border_color": "#363D4A",
                    "border_width": 1,
                    "radius": 12,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0,
                    "shadow_width": 0
                },
                "PRESSED": {
                    "bg_color": "#2B303B",
                    "border_color": "#4C5669"
                }
            }
        },
        use_style="st_home_card",
        clickable=True
    )
    hero_img = make_image("weather_hero_anim_img", 12, 19, 48, 48, "anim_overcast_00")
    hero_temp = make_label(
        "hero_temp_val", 68, 14, 78, 36,
        text="weather_temp_val", is_var=True, preview="16.6",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#FFFFFF",
                    "text_font": "home_num_32",
                    "text_align": "LEFT"
                }
            }
        }
    )
    hero_unit = make_label(
        "hero_temp_unit", 148, 26, 20, 18,
        text="°C", is_var=False, preview="°C",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#94A3B8",
                    "text_font": "home_cn_16"
                }
            }
        }
    )
    hero_desc = make_label(
        "hero_weather_desc", 68, 52, 52, 18,
        text="weather_desc", is_var=True, preview="阴天",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#F8FAFC",
                    "text_font": "home_cn_16"
                }
            }
        }
    )
    hero_day_tag = make_label(
        "hero_day_tag", 124, 53, 34, 16,
        text="weather_day_tag", is_var=True, preview="白天",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#FFD60A",
                    "text_font": "home_cn_12",
                    "text_align": "CENTER",
                    "bg_color": "#FFD60A",
                    "bg_opa": 41,
                    "border_color": "#FFD60A",
                    "border_opa": 71,
                    "border_width": 1,
                    "radius": 4,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                }
            }
        }
    )
    hero_feel = make_label(
        "hero_feel_val", 186, 14, 98, 16,
        text="weather_feel_val", is_var=True, preview="体感 15.8°C",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#CBD5E1",
                    "text_font": "home_cn_12",
                    "text_align": "RIGHT"
                }
            }
        }
    )
    hero_range = make_label(
        "hero_range_val", 186, 34, 98, 16,
        text="weather_range_val", is_var=True, preview="11° ~ 19°",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#94A3B8",
                    "text_font": "home_cn_12",
                    "text_align": "RIGHT"
                }
            }
        }
    )
    hero_tip = make_label(
        "hero_tip_pill", 220, 54, 64, 18,
        text="weather_tip_text", is_var=True, preview="宜穿外套",
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "text_color": "#38BDF8",
                    "text_font": "home_cn_12",
                    "text_align": "CENTER",
                    "bg_color": "#38BDF8",
                    "bg_opa": 25,
                    "border_color": "#38BDF8",
                    "border_opa": 51,
                    "border_width": 1,
                    "radius": 9,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                }
            }
        }
    )
    hero_card["children"].extend([
        hero_img, hero_temp, hero_unit, hero_desc, hero_day_tag, hero_feel, hero_range, hero_tip
    ])

    # 2.1.2 2x2 微矩阵 (144x45 卡片，水平间距 8px，垂直间距 4px)
    # (A) 风速卡片 (12, 100)
    card_wind = make_panel(
        "sub_card_wind", 12, 100, 144, 45,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#242831",
                    "bg_opa": 255,
                    "border_color": "#363D4A",
                    "border_width": 1,
                    "radius": 8,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                }
            }
        }
    )
    wind_badge = make_panel(
        None, 6, 11, 22, 22,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#38BDF8", "bg_opa": 36, "radius": 6, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    wind_icon = make_image(None, 1, 1, 20, 20, "ic_wind")
    wind_badge["children"].append(wind_icon)
    wind_title = make_label(None, 32, 6, 28, 14, text="风速", is_var=False, preview="风速",
                            local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    wind_dir = make_label(None, 32, 24, 58, 16, text="weather_wind_dir", is_var=True, preview="东北风 38°",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#CBD5E1", "text_font": "home_cn_12"}}})
    wind_val = make_label(None, 88, 7, 26, 18, text="weather_wind_val", is_var=True, preview="4.4",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#F8FAFC", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
    wind_unit = make_label(None, 115, 9, 26, 16, text="km/h", is_var=False, preview="km/h",
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    card_wind["children"].extend([wind_badge, wind_title, wind_dir, wind_val, wind_unit])

    # (B) 室内温湿卡片 (164, 100)
    card_indoor = make_panel(
        "sub_card_indoor", 164, 100, 144, 45,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#242831",
                    "bg_opa": 255,
                    "border_color": "#363D4A",
                    "border_width": 1,
                    "radius": 8,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                }
            }
        }
    )
    indoor_badge = make_panel(
        None, 6, 11, 22, 22,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#FFCC4D", "bg_opa": 36, "radius": 6, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    indoor_icon = make_image(None, 1, 1, 20, 20, "ic_temp")
    indoor_badge["children"].append(indoor_icon)
    indoor_title = make_label(None, 32, 6, 50, 14, text="室内温湿", is_var=False, preview="室内温湿",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    indoor_model = make_label(None, 32, 25, 44, 14, text="Gxhtc3", is_var=False, preview="Gxhtc3",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#64748B", "text_font": "MONTSERRAT_10"}}})
    indoor_temp = make_label("indoor_temp_val", 78, 13, 34, 18, text="weather_indoor_temp", is_var=True, preview="25.5°",
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#FFCC4D", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
    indoor_humi = make_label("indoor_humi_val", 112, 13, 28, 18, text="weather_indoor_humi", is_var=True, preview="/ 45%",
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    card_indoor["children"].extend([indoor_badge, indoor_title, indoor_model, indoor_temp, indoor_humi])

    # (C) 相对湿度卡片 (12, 149)
    card_humi = make_panel(
        "sub_card_humi", 12, 149, 144, 45,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#242831",
                    "bg_opa": 255,
                    "border_color": "#363D4A",
                    "border_width": 1,
                    "radius": 8,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                }
            }
        }
    )
    humi_badge = make_panel(
        None, 6, 11, 22, 22,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#5CE1FF", "bg_opa": 36, "radius": 6, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    humi_icon = make_image(None, 1, 1, 20, 20, "ic_humi")
    humi_badge["children"].append(humi_icon)
    humi_title = make_label(None, 32, 6, 50, 14, text="相对湿度", is_var=False, preview="相对湿度",
                            local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    humi_tag = make_label("lbl_humi_tag", 32, 24, 58, 16, text="润泽舒适", is_var=False, preview="润泽舒适",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#4ADE80", "text_font": "home_cn_12"}}})
    humi_val = make_label(None, 92, 12, 24, 18, text="weather_humi_val", is_var=True, preview="68",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#F8FAFC", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
    humi_unit = make_label(None, 117, 14, 24, 16, text="%RH", is_var=False, preview="%RH",
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    card_humi["children"].extend([humi_badge, humi_title, humi_tag, humi_val, humi_unit])

    # (D) 大气压强卡片 (164, 149)
    card_baro = make_panel(
        "sub_card_baro", 164, 149, 144, 45,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#242831",
                    "bg_opa": 255,
                    "border_color": "#363D4A",
                    "border_width": 1,
                    "radius": 8,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                }
            }
        }
    )
    baro_badge = make_panel(
        None, 6, 11, 22, 22,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#C4B5FD", "bg_opa": 36, "radius": 6, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    baro_icon = make_image(None, 1, 1, 20, 20, "ic_baro")
    baro_badge["children"].append(baro_icon)
    baro_title = make_label(None, 32, 6, 50, 14, text="大气压强", is_var=False, preview="大气压强",
                            local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    baro_tag = make_label("lbl_baro_tag", 32, 24, 58, 16, text="海平面平稳", is_var=False, preview="海平面平稳",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#C4B5FD", "text_font": "home_cn_12"}}})
    baro_val = make_label(None, 88, 12, 30, 18, text="weather_baro_val", is_var=True, preview="1016",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#F8FAFC", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
    baro_unit = make_label(None, 119, 14, 22, 16, text="hPa", is_var=False, preview="hPa",
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    card_baro["children"].extend([baro_badge, baro_title, baro_tag, baro_val, baro_unit])

    tile_today["children"].extend([hero_card, card_wind, card_indoor, card_humi, card_baro])

    # =========================================================================
    # 2.2 Tile 1: 逐时趋势与多日预报 tile_weather_forecast (320, 0, 320x208)
    # =========================================================================
    tile_forecast = make_panel(
        "tile_weather_forecast", 320, 0, 320, 208,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#1B1E23",
                    "bg_opa": 255,
                    "border_width": 0,
                    "radius": 0,
                    "pad_top": 0,
                    "pad_bottom": 0,
                    "pad_left": 0,
                    "pad_right": 0
                }
            }
        },
        flags="CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SCROLL_CHAIN_HOR|SNAPPABLE"
    )

    # 2.2.1 24 小时气温趋势卡片 (12, 18, 296x76)
    hourly_title = make_label(None, 12, 2, 130, 14, text="24 小时气温趋势", is_var=False, preview="24 小时气温趋势",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    hourly_source = make_label(None, 180, 2, 128, 14, text="Open-Meteo 模型", is_var=False, preview="Open-Meteo 模型",
                               local_def={"MAIN": {"DEFAULT": {"text_color": "#64748B", "text_font": "home_cn_12", "text_align": "RIGHT"}}})

    card_hourly = make_panel(
        "card_hourly_trend", 12, 18, 296, 76,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#242831",
                    "bg_opa": 255,
                    "border_color": "#363D4A",
                    "border_width": 1,
                    "radius": 10,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                }
            }
        }
    )

    hourly_times = ["现在", "12:00", "15:00", "18:00", "21:00"]
    hourly_icons = ["ic_mini_overcast", "ic_mini_cloudy", "ic_mini_cloudy", "ic_mini_rain", "ic_mini_night_rain"]
    hourly_temps = ["16.6°", "18.2°", "19.0°", "15.5°", "13.2°"]

    for i in range(5):
        col = make_panel(
            f"hourly_col_{i}", 5 + i * 58, 3, 54, 70,
            local_def={"MAIN": {"DEFAULT": {"bg_opa": 0, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
        )
        time_font = "home_cn_12" if i == 0 else "MONTSERRAT_10"
        col_time = make_label(f"hourly_time_{i}", 0, 2, 54, 14, text=hourly_times[i], is_var=False, preview=hourly_times[i],
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": time_font, "text_align": "CENTER"}}})
        col_ic = make_image(f"hourly_ic_{i}", 19, 17, 16, 16, hourly_icons[i])
        col_temp = make_label(f"hourly_temp_{i}", 0, 34, 54, 14, text=hourly_temps[i], is_var=False, preview=hourly_temps[i],
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12", "text_align": "CENTER"}}})
        col_bar_bg = make_panel(
            f"hourly_bar_bg_{i}", 25, 50, 4, 16,
            local_def={"MAIN": {"DEFAULT": {"bg_color": "#FFFFFF", "bg_opa": 20, "border_width": 0, "radius": 2, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
        )
        col_bar_fill = make_panel(
            f"hourly_bar_fill_{i}", 0, 6, 4, 10,
            local_def={"MAIN": {"DEFAULT": {"bg_color": "#38BDF8", "bg_opa": 255, "border_width": 0, "radius": 2, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
        )
        col_bar_bg["children"].append(col_bar_fill)
        col["children"].extend([col_time, col_ic, col_temp, col_bar_bg])
        card_hourly["children"].append(col)

    # 2.2.2 未来 3 日预报条目卡片 (12, 112..195, 每行 296x26)
    daily_title = make_label(None, 12, 96, 130, 14, text="未来 3 日预报", is_var=False, preview="未来 3 日预报",
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
    daily_diff = make_label(None, 180, 96, 128, 14, text="日均温差", is_var=False, preview="日均温差",
                            local_def={"MAIN": {"DEFAULT": {"text_color": "#64748B", "text_font": "home_cn_12", "text_align": "RIGHT"}}})

    daily_data = [
        ("明天", "ic_mini_sunny", "晴朗升温 · 紫外线中等", "21°", "12°", 112),
        ("后天", "ic_mini_rain", "小雨转阴 · 降水概率 70%", "17°", "10°", 141),
        ("大后天", "ic_mini_cloudy", "多云转晴 · 适宜户外出行", "19°", "11°", 170),
    ]

    daily_rows = []
    for idx, (day_str, ic_name, desc_str, max_t, min_t, y_pos) in enumerate(daily_data):
        row = make_panel(
            f"daily_row_{idx}", 12, y_pos, 296, 26,
            local_def={
                "MAIN": {
                    "DEFAULT": {
                        "bg_color": "#242831",
                        "bg_opa": 255,
                        "border_color": "#363D4A",
                        "border_width": 1,
                        "radius": 8,
                        "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                    }
                }
            }
        )
        row_day = make_label(None, 8, 5, 28, 16, text=day_str, is_var=False, preview=day_str,
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12"}}})
        row_ic = make_image(f"daily_ic_{idx}", 40, 5, 16, 16, ic_name)
        row_desc = make_label(f"daily_desc_{idx}", 62, 5, 154, 16, text=desc_str, is_var=False, preview=desc_str,
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#94A3B8", "text_font": "home_cn_12"}}})
        row_max = make_label(f"daily_max_{idx}", 220, 5, 32, 16, text=max_t, is_var=False, preview=max_t,
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#F8FAFC", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
        row_min = make_label(f"daily_min_{idx}", 256, 5, 32, 16, text=min_t, is_var=False, preview=min_t,
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#64748B", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
        row["children"].extend([row_day, row_ic, row_desc, row_max, row_min])
        daily_rows.append(row)

    tile_forecast["children"].extend([hourly_title, hourly_source, card_hourly, daily_title, daily_diff] + daily_rows)

    tileview["children"].extend([tile_today, tile_forecast])

    # =========================================================================
    # 3. 底部悬浮指示点 (复用 page_state User Widget, 149, 230, 22x6)
    # 挂载在 Screen 根层最前侧 (Z-order 在 tileview 之上)
    # =========================================================================
    bottom_page_state = make_user_widget("weather_page_state", "page_state", 149, 230, 22, 6)

    # =========================================================================
    # 4. 组装 LVGLScreenWidget
    # =========================================================================
    screen_widget = make_base_widget(
        "LVGLScreenWidget", None, 0, 0, 320, 240,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#1B1E23",
                    "bg_opa": 255
                }
            }
        },
        use_style="default",
        flags="CLICKABLE|PRESS_LOCK|CLICK_FOCUSABLE|GESTURE_BUBBLE|SNAPPABLE|SCROLLABLE|SCROLL_ELASTIC|SCROLL_MOMENTUM|SCROLL_CHAIN_HOR|SCROLL_CHAIN_VER",
        clickable=True
    )
    screen_widget["children"].extend([nav_bar, tileview, bottom_page_state])

    page_obj = {
        "objID": new_id(),
        "components": [screen_widget],
        "connectionLines": [],
        "localVariables": [],
        "componentGroups": [],
        "userProperties": [],
        "name": "Main_Weather",
        "left": 0,
        "top": 0,
        "width": 320,
        "height": 240,
        "isUsedAsUserWidget": False,
        "createAtStart": True,
        "deleteOnScreenUnload": False
    }

    return page_obj


def main():
    if not os.path.exists(PROJ_PATH):
        print(f"[错误] 未找到 EEZ 工程文件: {PROJ_PATH}")
        return

    # 1. 备份原工程
    shutil.copy2(PROJ_PATH, BACKUP_PATH)
    print(f"[备份] 已将当前工程备份至: {BACKUP_PATH}")

    # 2. 读取工程 JSON
    with open(PROJ_PATH, "r", encoding="utf-8") as f:
        proj = json.load(f)

    # 3. 字体字符集扩展
    update_fonts(proj)

    # 4. Native 变量注入
    update_variables(proj)

    # 5. 构建 Main_Weather 屏幕并注入 userPages
    user_pages = proj.setdefault("userPages", [])
    weather_page = build_weather_screen()

    # 替换或追加
    existing_idx = None
    for i, p in enumerate(user_pages):
        if p.get("name") == "Main_Weather":
            existing_idx = i
            break

    if existing_idx is not None:
        user_pages[existing_idx] = weather_page
        print("    [Main_Weather] 已成功更新已有页面")
    else:
        user_pages.append(weather_page)
        print("    [Main_Weather] 已成功追加新页面至 userPages")

    # 6. 保存写回工程
    with open(PROJ_PATH, "w", encoding="utf-8") as f:
        json.dump(proj, f, ensure_ascii=False, indent=2)

    print(f"\n[成功] esp_c3.eez-project 注入完成!")
    print(f"       - 页面总数: {len(user_pages)} ({', '.join([p.get('name') for p in user_pages])})")
    print(f"       - 全局变量总数: {len(proj.get('variables', {}).get('globalVariables', []))}")


if __name__ == "__main__":
    main()
