#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
根据《ESP-C3 系统设置与 WiFi 配网 UI 设计方案 v1.0》自动化向 esp_c3.eez-project 注入:
1. Main_Settings 屏幕完整控件树:
   - 顶部导航栏 settings_nav_bar (返回按钮 + 动态标题 + 状态胶囊 + wifi_icom)
   - 视图 0: panel_set_home (2x2 网格卡片: WiFi、显示与亮度、时间与地区、关于本机)
   - 视图 1: panel_wifi_list (开关控制栏 + 6 槽位热点列表)
   - 视图 2: panel_wifi_pwd (密码输入框 + 眼睛切换 + 键盘占位)
   - 视图 3: panel_set_display (显示与亮度: 背光档位调节 + 自动息屏时长选择 + 触控唤醒提示)
   - 视图 4: panel_set_time (时间与地区: NTP 自动对时开关 + 当前时间实时显示 + 时区与立即对时)
   - 视图 5: panel_set_about (关于本机: 硬件规格 + 架构版本 + 实时空闲内存)
2. 增量中文字符集扩展 (home_cn_16 / home_cn_12 去重补齐)
3. Native 变量集注入 (用于 vars.c 数据桥绑定)

运行方式: 在 eez_esp_c3_project 目录下执行:
    python inject_settings_screen.py
"""

import os
import json
import uuid
import shutil

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
PROJ_PATH = os.path.join(BASE_DIR, "esp_c3.eez-project")
BACKUP_PATH = os.path.join(BASE_DIR, "esp_c3.eez-project.settings_backup")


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
    """更新字符集: home_cn_16 与 home_cn_12 补齐设置与配网字集"""
    print(">>> 正在补齐设置页增量字体字符集...")

    c16_add = "系统设置无线网络显示与亮度时间地区关于本机输入密钥列表"
    c12_add = (
        "系统设置无线网络显示与亮度时间地区关于本机输入密钥列表"
        "开启关闭扫描中发现个可用已保存密码点击连接开放需满位长度合规背光调节息屏自动本机硬件主控版本"
        "剩余堆内存安全请先打上开关正请求配网成功失败重试已连接未连接信号极佳运行正常北京详情模块架构实时空闲"
        "亮度档位调节秒分钟触碰唤醒网络对时立即当前系统时区常亮"
        "‹›✓·-0123456789%:"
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
            print(f"    [home_cn_12] 符号增至 {len(new_sym)} 个")


def update_variables(proj):
    """注入设置 Native 全局变量"""
    print(">>> 正在注入 Settings Native 全局变量...")
    vars_list = proj.setdefault("variables", {}).setdefault("globalVariables", [])
    existing_map = {v["name"]: v for v in vars_list}

    target_vars = [
        ("settings_nav_title", "\"系统设置\""),
        ("settings_back_label", "\"‹ 主页\""),
        ("settings_top_ssid", "\"YF-Home\""),
        ("settings_wifi_badge", "\"已连接\""),
        ("settings_wifi_sub", "\"YF-Home · 信号极佳\""),
        ("settings_disp_brightness", "\"75%\""),
        ("settings_disp_auto_off", "\"30秒\""),
        ("settings_time_str", "\"2026-10-19 15:30:00\""),
        ("settings_time_ntp_status", "\"已对时 · 正常\""),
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


def build_settings_screen():
    """构建 Main_Settings 屏幕完整结构 (符合 EEZ 主导设计标准)"""
    print(">>> 正在构建 Main_Settings 屏幕控件树...")

    # =========================================================================
    # 1. 顶部导航栏 settings_nav_bar (0, 0, 320x32)
    # =========================================================================
    nav_bar = make_panel(
        "settings_nav_bar", 0, 0, 320, 32,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#262B33",
                    "bg_opa": 235,
                    "border_color": "#343A44",
                    "border_width": 1,
                    "border_side": "BOTTOM",
                    "radius": 0,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                }
            }
        }
    )

    # 1.1 返回按钮 (6, 4, 54x24)
    btn_back = make_panel(
        "btn_settings_back", 6, 4, 54, 24,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#FFFFFF",
                    "bg_opa": 15,
                    "radius": 6,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                },
                "PRESSED": {
                    "bg_color": "#FFFFFF",
                    "bg_opa": 41
                }
            }
        },
        clickable=True
    )
    img_back = make_image("img_settings_back", 4, 4, 16, 16, "ic_back")
    lbl_back_txt = make_label("lbl_set_back_txt", 20, 4, 32, 16,
                              text="settings_back_label", is_var=True, preview="‹ 主页",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#E2E8F0", "text_font": "home_cn_12"}}})
    btn_back["children"].extend([img_back, lbl_back_txt])

    # 1.2 居中标题 (68, 6, 136x20)
    lbl_title = make_label(
        "lbl_settings_title", 68, 6, 136, 20,
        text="settings_nav_title", is_var=True, preview="系统设置",
        local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_16", "text_align": "CENTER"}}}
    )

    # 1.3 右侧 WiFi 状态胶囊 (208, 7, 64x18)
    pill_wifi = make_panel(
        "pill_wifi_status", 208, 7, 64, 18,
        local_def={
            "MAIN": {
                "DEFAULT": {
                    "bg_color": "#4ADE80",
                    "bg_opa": 31,
                    "border_color": "#4ADE80",
                    "border_width": 1,
                    "border_opa": 64,
                    "radius": 9,
                    "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                }
            }
        }
    )
    lbl_top_ssid = make_label("lbl_top_wifi_ssid", 4, 1, 56, 16,
                              text="settings_top_ssid", is_var=True, preview="YF-Home",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#4ADE80", "text_font": "home_cn_12", "text_align": "CENTER"}}})
    lbl_top_ssid["longMode"] = "DOT"
    pill_wifi["children"].append(lbl_top_ssid)

    # 1.4 右侧信号柱 (复用 wifi_icom)
    wifi_sig = make_user_widget("settings_wifi_icon", "wifi_icom", 278, 5, 36, 22)

    nav_bar["children"].extend([btn_back, lbl_title, pill_wifi, wifi_sig])

    # =========================================================================
    # 2. 视图 0: panel_set_home (0, 32, 320x208) - 2x2 网格
    # =========================================================================
    panel_home = make_panel(
        "panel_set_home", 0, 32, 320, 208,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )

    # 4 张卡片公共样式生成器
    def make_set_card(c_id, left, top, ic_name, ic_bg, badge_id, badge_txt, is_badge_var, badge_color, badge_bg, title, sub_id, sub_txt, is_sub_var, badge_preview=None, sub_preview=None):
        card = make_panel(
            c_id, left, top, 144, 88,
            local_def={
                "MAIN": {
                    "DEFAULT": {
                        "bg_color": "#262B33",
                        "bg_opa": 255,
                        "border_color": "#3A414C",
                        "border_width": 1,
                        "radius": 12,
                        "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                    },
                    "PRESSED": {
                        "bg_color": "#303742",
                        "border_color": "#4C5669"
                    }
                }
            },
            clickable=True
        )

        # 图标底座 (10, 10, 32x32)
        ic_box = make_panel(
            None, 10, 10, 32, 32,
            local_def={"MAIN": {"DEFAULT": {"bg_color": ic_bg, "bg_opa": 41, "radius": 8, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
        )
        img_ic = make_image(None, 6, 6, 20, 20, ic_name)
        ic_box["children"].append(img_ic)

        # 徽章 (88, 10, 46x16)
        badge_box = make_panel(
            None, 88, 10, 46, 16,
            local_def={"MAIN": {"DEFAULT": {"bg_color": badge_bg, "bg_opa": 41, "radius": 4, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
        )
        b_prev = badge_preview if (badge_preview is not None) else badge_txt
        lbl_b = make_label(badge_id, 2, 1, 42, 14, text=badge_txt, is_var=is_badge_var, preview=b_prev,
                           local_def={"MAIN": {"DEFAULT": {"text_color": badge_color, "text_font": "home_cn_12", "text_align": "CENTER"}}})
        badge_box["children"].append(lbl_b)

        # 主标题 (10, 46, 124x18)
        lbl_t = make_label(None, 10, 46, 124, 18, text=title, is_var=False, preview=title,
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12"}}})

        # 副标题 (10, 66, 124, 14)
        s_prev = sub_preview if (sub_preview is not None) else sub_txt
        lbl_s = make_label(sub_id, 10, 66, 124, 14, text=sub_txt, is_var=is_sub_var, preview=s_prev,
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#9CA3AF", "text_font": "home_cn_12"}}})
        lbl_s["longMode"] = "DOT"

        card["children"].extend([ic_box, badge_box, lbl_t, lbl_s])
        return card

    card_wifi = make_set_card("card_set_wifi", 12, 10, "ic_set_wifi", "#38BDF8", "badge_set_wifi", "settings_wifi_badge", True, "#4ADE80", "#4ADE80", "无线网络 (Wi-Fi)", "lbl_set_wifi_sub", "settings_wifi_sub", True, badge_preview="已连接", sub_preview="YF-Home · 信号极佳")
    card_disp = make_set_card("card_set_display", 164, 10, "ic_set_display", "#FFB74D", "badge_set_display", "settings_disp_brightness", True, "#FFB74D", "#FFB74D", "显示与亮度", None, "背光调节 · 息屏时间", False, badge_preview="75%")
    card_time = make_set_card("card_set_time", 12, 106, "ic_set_time", "#C4B5FD", "badge_set_time", "NTP", False, "#C4B5FD", "#C4B5FD", "时间与地区", None, "北京 · 自动对时", False)
    card_about = make_set_card("card_set_about", 164, 106, "ic_set_about", "#CBD5E1", "badge_set_about", "v2.0", False, "#CBD5E1", "#CBD5E1", "关于本机", None, "ESP32-C3 · 运行正常", False)

    panel_home["children"].extend([card_wifi, card_disp, card_time, card_about])

    # =========================================================================
    # 3. 视图 1: panel_wifi_list (0, 32, 320x208) - 默认隐藏
    # =========================================================================
    panel_wifi = make_panel(
        "panel_wifi_list", 0, 32, 320, 208,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    panel_wifi["hiddenFlag"] = True

    # 3.1 控制栏 (12, 8, 296x34)
    ctrl_bar = make_panel(
        "bar_wifi_ctrl", 12, 8, 296, 34,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 255, "border_color": "#3A414C", "border_width": 1, "radius": 10, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    btn_sw = make_panel(
        "btn_wifi_sw", 10, 7, 34, 20,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#38BDF8", "bg_opa": 255, "radius": 10, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}},
        clickable=True
    )
    knob = make_panel(None, 16, 2, 16, 16, local_def={"MAIN": {"DEFAULT": {"bg_color": "#FFFFFF", "bg_opa": 255, "radius": 8, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}})
    btn_sw["children"].append(knob)

    lbl_sw_txt = make_label("lbl_wifi_sw_state", 52, 9, 96, 16, text="Wi-Fi 已开启", is_var=False, preview="Wi-Fi 已开启",
                            local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12"}}})

    btn_scan = make_panel(
        "btn_wifi_scan", 212, 6, 76, 22,
        local_def={
            "MAIN": {
                "DEFAULT": {"bg_color": "#38BDF8", "bg_opa": 36, "border_color": "#38BDF8", "border_width": 1, "radius": 6, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0},
                "PRESSED": {"bg_color": "#38BDF8", "bg_opa": 72}
            }
        },
        clickable=True
    )
    img_scan = make_image("img_wifi_scan", 4, 3, 16, 16, "ic_scan")
    lbl_scan = make_label("lbl_wifi_scan_txt", 22, 3, 50, 16, text="扫描网络", is_var=False, preview="扫描网络",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#38BDF8", "text_font": "home_cn_12"}}})
    btn_scan["children"].extend([img_scan, lbl_scan])
    ctrl_bar["children"].extend([btn_sw, lbl_sw_txt, btn_scan])

    # 3.2 列表容器 (12, 46, 296x154)
    list_aps = make_panel(
        "list_wifi_aps", 12, 46, 296, 154,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 0, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}},
        flags="CLICKABLE|CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SCROLLABLE|SCROLL_CHAIN_VER|SCROLL_ELASTIC|SCROLL_MOMENTUM"
    )

    for i in range(6):
        y_pos = i * 40
        item = make_panel(
            f"wifi_item_{i}", 0, y_pos, 296, 36,
            local_def={
                "MAIN": {
                    "DEFAULT": {"bg_color": "#262B33", "bg_opa": 255, "border_color": "#3A414C", "border_width": 1, "radius": 8, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0},
                    "PRESSED": {"bg_color": "#303742", "border_color": "#4C5669"}
                }
            },
            clickable=True
        )
        ic_item = make_image(f"wifi_item_ic_{i}", 8, 8, 20, 20, "ic_set_wifi")
        lbl_ssid = make_label(f"wifi_item_ssid_{i}", 34, 3, 160, 16, text=f"WiFi-AP-{i+1}", is_var=False, preview=f"WiFi-AP-{i+1}",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#F8FAFC", "text_font": "home_cn_12"}}})
        lbl_ssid["longMode"] = "DOT"

        sub_desc = "✓ 已连接 · 192.168.1.108" if i == 0 else "点击输入密码连接"
        sub_color = "#4ADE80" if i == 0 else "#6B7280"
        lbl_sub = make_label(f"wifi_item_sub_{i}", 34, 19, 160, 14, text=sub_desc, is_var=False, preview=sub_desc,
                             local_def={"MAIN": {"DEFAULT": {"text_color": sub_color, "text_font": "home_cn_12"}}})

        lbl_rssi = make_label(f"wifi_item_rssi_{i}", 212, 11, 48, 14, text=f"-{52 + i * 8}dBm", is_var=False, preview=f"-{52 + i * 8}dBm",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#9CA3AF", "text_font": "home_cn_12", "text_align": "RIGHT"}}})

        img_lock = make_image(f"wifi_item_lock_{i}", 272, 12, 12, 12, "ic_lock")
        item["children"].extend([ic_item, lbl_ssid, lbl_sub, lbl_rssi, img_lock])
        list_aps["children"].append(item)

    panel_wifi["children"].extend([ctrl_bar, list_aps])

    # =========================================================================
    # 4. 视图 2: panel_wifi_pwd (0, 32, 320x208) - 密钥与键盘页
    # =========================================================================
    panel_pwd = make_panel(
        "panel_wifi_pwd", 0, 32, 320, 208,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    panel_pwd["hiddenFlag"] = True

    pwd_header = make_panel(
        "box_pwd_header", 8, 4, 304, 62,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 255, "border_color": "#3A414C", "border_width": 1, "radius": 8, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_target = make_label("lbl_pwd_target", 8, 4, 180, 16, text="连接至: YF-Home", is_var=False, preview="连接至: YF-Home",
                            local_def={"MAIN": {"DEFAULT": {"text_color": "#38BDF8", "text_font": "home_cn_12"}}})
    lbl_hint = make_label("lbl_pwd_hint", 190, 4, 106, 16, text="需满8位", is_var=False, preview="需满8位",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#FFB74D", "text_font": "home_cn_12", "text_align": "RIGHT"}}})

    pwd_input_box = make_panel(
        "box_pwd_input", 8, 24, 230, 32,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255, "border_color": "#4C5669", "border_width": 1, "radius": 6, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_display = make_label("lbl_pwd_display", 8, 8, 190, 16, text="••••••••", is_var=False, preview="••••••••",
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12"}}})

    btn_eye = make_panel(
        "btn_pwd_eye", 202, 4, 24, 24,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#FFFFFF", "bg_opa": 0, "border_width": 0, "radius": 4, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}},
        clickable=True
    )
    img_eye = make_image("img_pwd_eye", 5, 5, 14, 14, "ic_eye_open")
    btn_eye["children"].append(img_eye)
    pwd_input_box["children"].extend([lbl_display, btn_eye])

    btn_connect = make_panel(
        "btn_pwd_connect", 244, 24, 52, 32,
        local_def={
            "MAIN": {
                "DEFAULT": {"bg_color": "#38BDF8", "bg_opa": 255, "radius": 6, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0},
                "PRESSED": {"bg_color": "#0284C7", "bg_opa": 255}
            }
        },
        clickable=True
    )
    lbl_conn_txt = make_label("lbl_pwd_conn_txt", 6, 8, 40, 16, text="连接", is_var=False, preview="连接",
                              local_def={"MAIN": {"DEFAULT": {"text_color": "#0B0D10", "text_font": "home_cn_12", "text_align": "CENTER"}}})
    btn_connect["children"].append(lbl_conn_txt)
    pwd_header["children"].extend([lbl_target, lbl_hint, pwd_input_box, btn_connect])

    pwd_kb_box = make_panel(
        "box_pwd_keyboard", 8, 70, 304, 132,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#181B20", "bg_opa": 255, "border_color": "#343A44", "border_width": 1, "radius": 8, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    panel_pwd["children"].extend([pwd_header, pwd_kb_box])

    # =========================================================================
    # 5. 视图 3: panel_set_display (0, 32, 320x208) - 显示与亮度
    # =========================================================================
    panel_disp = make_panel(
        "panel_set_display", 0, 32, 320, 208,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    panel_disp["hiddenFlag"] = True

    card_disp_body = make_panel(
        "card_disp_body", 12, 10, 296, 184,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 255, "border_color": "#3A414C", "border_width": 1, "radius": 12, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_disp_head = make_label("lbl_disp_head", 12, 10, 272, 18, text="背光与息屏设置", is_var=False, preview="背光与息屏设置",
                               local_def={"MAIN": {"DEFAULT": {"text_color": "#FFB74D", "text_font": "home_cn_12"}}})

    lbl_b_title = make_label("lbl_disp_bright_title", 12, 34, 120, 16, text="背光亮度调节", is_var=False, preview="背光亮度调节",
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12"}}})
    lbl_b_val = make_label("lbl_disp_bright_val", 212, 34, 72, 16, text="settings_disp_brightness", is_var=True, preview="75%",
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#FFB74D", "text_font": "home_cn_12", "text_align": "RIGHT"}}})

    def make_btn_pill(b_id, left, top, w, h, txt, is_active=False, active_color="#FFB74D"):
        btn = make_panel(
            b_id, left, top, w, h,
            local_def={
                "MAIN": {
                    "DEFAULT": {
                        "bg_color": active_color if is_active else "#1B1E23",
                        "bg_opa": 64 if is_active else 255,
                        "border_color": active_color if is_active else "#4C5669",
                        "border_width": 1,
                        "radius": 6,
                        "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0
                    },
                    "PRESSED": {
                        "bg_color": active_color,
                        "bg_opa": 128
                    }
                }
            },
            clickable=True
        )
        lbl = make_label(None, 0, 5, w, 16, text=txt, is_var=False, preview=txt,
                         local_def={"MAIN": {"DEFAULT": {"text_color": active_color if is_active else "#CBD5E1", "text_font": "home_cn_12", "text_align": "CENTER"}}})
        btn["children"].append(lbl)
        return btn

    btn_b25 = make_btn_pill("btn_bright_25", 12, 56, 64, 26, "25%")
    btn_b50 = make_btn_pill("btn_bright_50", 84, 56, 64, 26, "50%")
    btn_b75 = make_btn_pill("btn_bright_75", 156, 56, 64, 26, "75%", is_active=True)
    btn_b100 = make_btn_pill("btn_bright_100", 228, 56, 56, 26, "100%")

    lbl_off_title = make_label("lbl_disp_off_title", 12, 92, 120, 16, text="自动息屏时间", is_var=False, preview="自动息屏时间",
                               local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12"}}})
    lbl_off_val = make_label("lbl_disp_off_val", 212, 92, 72, 16, text="settings_disp_auto_off", is_var=True, preview="30秒",
                             local_def={"MAIN": {"DEFAULT": {"text_color": "#38BDF8", "text_font": "home_cn_12", "text_align": "RIGHT"}}})

    btn_off_none = make_btn_pill("btn_off_none", 12, 114, 64, 26, "常亮", active_color="#38BDF8")
    btn_off_15s  = make_btn_pill("btn_off_15s",  84, 114, 64, 26, "15秒", active_color="#38BDF8")
    btn_off_30s  = make_btn_pill("btn_off_30s",  156, 114, 64, 26, "30秒", is_active=True, active_color="#38BDF8")
    btn_off_1m   = make_btn_pill("btn_off_1m",   228, 114, 56, 26, "1分钟", active_color="#38BDF8")

    lbl_disp_hint = make_label("lbl_disp_hint", 12, 152, 272, 16, text="息屏后轻触屏幕任意位置即可唤醒", is_var=False, preview="息屏后轻触屏幕任意位置即可唤醒",
                               local_def={"MAIN": {"DEFAULT": {"text_color": "#9CA3AF", "text_font": "home_cn_12"}}})

    card_disp_body["children"].extend([
        lbl_disp_head,
        lbl_b_title, lbl_b_val, btn_b25, btn_b50, btn_b75, btn_b100,
        lbl_off_title, lbl_off_val, btn_off_none, btn_off_15s, btn_off_30s, btn_off_1m,
        lbl_disp_hint
    ])
    panel_disp["children"].append(card_disp_body)

    # =========================================================================
    # 6. 视图 4: panel_set_time (0, 32, 320x208) - 时间与地区
    # =========================================================================
    panel_time = make_panel(
        "panel_set_time", 0, 32, 320, 208,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    panel_time["hiddenFlag"] = True

    card_time_body = make_panel(
        "card_time_body", 12, 10, 296, 184,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 255, "border_color": "#3A414C", "border_width": 1, "radius": 12, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_time_head = make_label("lbl_time_head", 12, 10, 272, 18, text="网络时间与对时", is_var=False, preview="网络时间与对时",
                               local_def={"MAIN": {"DEFAULT": {"text_color": "#C4B5FD", "text_font": "home_cn_12"}}})

    # Row 1: NTP 自动对时 (12, 34, 272, 36)
    row_ntp = make_panel(
        None, 12, 34, 272, 36,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 0, "border_color": "#343A44", "border_width": 1, "border_side": "BOTTOM", "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_ntp_t = make_label("lbl_time_ntp_title", 4, 10, 130, 16, text="NTP 自动网络对时", is_var=False, preview="NTP 自动网络对时",
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#FFFFFF", "text_font": "home_cn_12"}}})
    lbl_ntp_st = make_label("lbl_time_ntp_state", 136, 10, 90, 16, text="settings_time_ntp_status", is_var=True, preview="已对时",
                            local_def={"MAIN": {"DEFAULT": {"text_color": "#4ADE80", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
    btn_ntp_sw = make_panel(
        "btn_time_ntp_sw", 232, 8, 36, 20,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#C4B5FD", "bg_opa": 255, "radius": 10, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}},
        clickable=True
    )
    btn_ntp_knob = make_panel(None, 18, 2, 16, 16, local_def={"MAIN": {"DEFAULT": {"bg_color": "#FFFFFF", "bg_opa": 255, "radius": 8, "border_width": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}})
    btn_ntp_sw["children"].append(btn_ntp_knob)
    row_ntp["children"].extend([lbl_ntp_t, lbl_ntp_st, btn_ntp_sw])

    # Row 2: 当前时间 (12, 74, 272, 44)
    row_cur = make_panel(
        None, 12, 74, 272, 44,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 0, "border_color": "#343A44", "border_width": 1, "border_side": "BOTTOM", "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_cur_t = make_label(None, 4, 14, 70, 16, text="系统时间", is_var=False, preview="系统时间",
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#9CA3AF", "text_font": "home_cn_12"}}})
    lbl_cur_v = make_label("lbl_time_cur_val", 76, 14, 192, 16, text="settings_time_str", is_var=True, preview="2026-10-19 15:30:00",
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#4ADE80", "text_font": "home_cn_12", "text_align": "RIGHT"}}})
    row_cur["children"].extend([lbl_cur_t, lbl_cur_v])

    # Row 3: 时区与对时按钮 (12, 122, 272, 48)
    row_zone = make_panel(
        None, 12, 122, 272, 48,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 0, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_zone = make_label(None, 4, 16, 170, 16, text="时区: 北京时间 (GMT+8)", is_var=False, preview="时区: 北京时间 (GMT+8)",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#CBD5E1", "text_font": "home_cn_12"}}})
    btn_sync = make_panel(
        "btn_time_sync", 186, 10, 82, 28,
        local_def={
            "MAIN": {
                "DEFAULT": {"bg_color": "#C4B5FD", "bg_opa": 36, "border_color": "#C4B5FD", "border_width": 1, "radius": 6, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0},
                "PRESSED": {"bg_color": "#C4B5FD", "bg_opa": 80}
            }
        },
        clickable=True
    )
    lbl_sync = make_label("lbl_time_sync_txt", 0, 6, 82, 16, text="立即对时", is_var=False, preview="立即对时",
                          local_def={"MAIN": {"DEFAULT": {"text_color": "#C4B5FD", "text_font": "home_cn_12", "text_align": "CENTER"}}})
    btn_sync["children"].append(lbl_sync)
    row_zone["children"].extend([lbl_zone, btn_sync])

    card_time_body["children"].extend([lbl_time_head, row_ntp, row_cur, row_zone])
    panel_time["children"].append(card_time_body)

    # =========================================================================
    # 7. 视图 5: panel_set_about (0, 32, 320x208) - 关于本机
    # =========================================================================
    panel_about = make_panel(
        "panel_set_about", 0, 32, 320, 208,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255, "border_width": 0, "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    panel_about["hiddenFlag"] = True

    card_about_body = make_panel(
        "card_about_body", 12, 10, 296, 184,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 255, "border_color": "#3A414C", "border_width": 1, "radius": 12, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
    )
    lbl_about_head = make_label("lbl_about_head", 12, 8, 272, 18, text="关于本机", is_var=False, preview="关于本机",
                                local_def={"MAIN": {"DEFAULT": {"text_color": "#CBD5E1", "text_font": "home_cn_12"}}})

    def make_ext_row(r_id, top, k_txt, v_txt, v_color):
        row = make_panel(
            r_id, 12, top, 272, 44,
            local_def={"MAIN": {"DEFAULT": {"bg_color": "#262B33", "bg_opa": 0, "border_color": "#343A44", "border_width": 1, "border_side": "BOTTOM", "radius": 0, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0}}}
        )
        lbl_k = make_label(None, 4, 14, 140, 16, text=k_txt, is_var=False, preview=k_txt,
                           local_def={"MAIN": {"DEFAULT": {"text_color": "#CBD5E1", "text_font": "home_cn_12"}}})
        lbl_v = make_label(None, 150, 14, 118, 16, text=v_txt, is_var=False, preview=v_txt,
                           local_def={"MAIN": {"DEFAULT": {"text_color": v_color, "text_font": "home_cn_12", "text_align": "RIGHT"}}})
        row["children"].extend([lbl_k, lbl_v])
        return row

    ext_r0 = make_ext_row("ext_row_0", 32, "硬件主控与屏幕", "ESP32-C3 · ST7789", "#9CA3AF")
    ext_r1 = make_ext_row("ext_row_1", 80, "UI 架构与版本", "LVGL 9.4 · EEZ v2.0", "#38BDF8")
    ext_r2 = make_ext_row("ext_row_2", 128, "实时空闲堆内存", "> 20 KB (安全)", "#4ADE80")

    card_about_body["children"].extend([lbl_about_head, ext_r0, ext_r1, ext_r2])
    panel_about["children"].append(card_about_body)

    # =========================================================================
    # 8. 组装 LVGLScreenWidget
    # =========================================================================
    screen_widget = make_base_widget(
        "LVGLScreenWidget", None, 0, 0, 320, 240,
        local_def={"MAIN": {"DEFAULT": {"bg_color": "#1B1E23", "bg_opa": 255}}},
        use_style="default",
        flags="CLICKABLE|PRESS_LOCK|CLICK_FOCUSABLE|GESTURE_BUBBLE|SNAPPABLE",
        clickable=True
    )
    screen_widget["children"].extend([nav_bar, panel_home, panel_wifi, panel_pwd, panel_disp, panel_time, panel_about])

    page_obj = {
        "objID": new_id(),
        "components": [screen_widget],
        "connectionLines": [],
        "localVariables": [],
        "componentGroups": [],
        "userProperties": [],
        "name": "Main_Settings",
        "left": 0,
        "top": 0,
        "width": 320,
        "height": 240,
        "isUsedAsUserWidget": False,
        "createAtStart": False,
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

    # 5. 构建 Main_Settings 屏幕并注入 userPages
    user_pages = proj.setdefault("userPages", [])
    settings_page = build_settings_screen()

    # 替换或追加
    existing_idx = None
    for i, p in enumerate(user_pages):
        if p.get("name") == "Main_Settings":
            existing_idx = i
            break

    if existing_idx is not None:
        user_pages[existing_idx] = settings_page
        print("    [Main_Settings] 已成功更新已有页面")
    else:
        user_pages.append(settings_page)
        print("    [Main_Settings] 已成功追加新页面至 userPages")

    # 6. 保存写回工程
    with open(PROJ_PATH, "w", encoding="utf-8") as f:
        json.dump(proj, f, ensure_ascii=False, indent=2)

    print(f"\n[成功] esp_c3.eez-project 注入完成!")
    print(f"       - 页面总数: {len(user_pages)} ({', '.join([p.get('name') for p in user_pages])})")
    print(f"       - 全局变量总数: {len(proj.get('variables', {}).get('globalVariables', []))}")


if __name__ == "__main__":
    main()
